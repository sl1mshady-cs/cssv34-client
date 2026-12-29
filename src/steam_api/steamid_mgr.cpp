#include "steamid_mgr.h"
#include "convar.h"
#include "revCommon.h"
#include "logging.h"
#include <cstdarg>
#include <cstdio>
#include <string>

CSteamIDMgr steamidmgr;
extern CLoggingFile* Logger;

DEFINE_LOGGING_CHANNEL_NO_TAGS(LOG_STEAMIDMGR, "steamidmgr", 0, LS_MESSAGE, Color(250, 161, 92, 255));

static void SIDMgrLog(const char* fmt, ...)
{
    char buf[1024];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    Log_Msg(LOG_STEAMIDMGR, "%s", buf);
    if (Logger)
        Logger->Write("%s", buf);
}

#ifdef REVEMU_ENABLE_EOS
#define REV_FORCE_OFFLINE "0"
#else
#define REV_FORCE_OFFLINE "1"
#endif

CON_COMMAND(rev_print_steamid, "")
{
    steamidmgr.LogCurrentIDs(true);
}

static void OnForceOfflineChanged(IConVar* var, const char* pOldValue, float flOldValue)
{
    steamidmgr.RefreshMode();
}

ConVar rev_force_offline("rev_force_offline", REV_FORCE_OFFLINE, FCVAR_ARCHIVE,
    "Force offline SteamIDs", OnForceOfflineChanged);

unsigned int CSteamIDMgr::getHostID()
{
#ifdef _WIN32
    DWORD serialNumber = 0;
    GetVolumeInformationA("C:\\", nullptr, 0, &serialNumber, nullptr, nullptr, nullptr, 0);
    return serialNumber;
#else
    char hostname[256] = { 0 };
    if (gethostname(hostname, sizeof(hostname)) == 0)
        return JSHash(hostname, strlen(hostname));
    return 0;
#endif
}

std::string CSteamIDMgr::GetHWID() const
{
    if (m_mode == ESteamIDMode::Online)
    {
#ifdef REVEMU_ENABLE_EOS
        return eosnet.GetLocalPUID();
#else
        return {};
#endif
    }

    char buf[32];
    snprintf(buf, sizeof(buf), "%u", getHostID());
    return std::string(buf);
}

uint32 CSteamIDMgr::GetHWIDHash() const
{
    const std::string hwid = GetHWID();
    if (hwid.empty())
        return 1;

    uint32 h = JSHash(hwid.c_str(), hwid.length());
    return h ? h : 1;
}

void CSteamIDMgr::ComputeHostHashes()
{
    const unsigned int hostID = getHostID();

    char hostStr[32];
    snprintf(hostStr, sizeof(hostStr), "%u", hostID);

    uint32_t hash = JSHash(hostStr, strlen(hostStr));
    if (hash == 0) hash = 1;

    constexpr uint8_t kInst = k_unSteamUserDesktopInstance;
    constexpr EUniverse kUni = k_EUniversePublic;

    m_offlineIndividual.InstancedSet(hash * 2, kInst, kUni, k_EAccountTypeIndividual);
    m_offlineGameServer.InstancedSet(hash * 2, kInst, kUni, k_EAccountTypeGameServer);
}

void CSteamIDMgr::ComputeOnlineIDs(const char* puid)
{
    uint32_t hash = JSHash(puid, strlen(puid));
    if (hash == 0) hash = 1;

    constexpr uint8_t kInst = k_unSteamUserDesktopInstance;
    constexpr EUniverse kUni = k_EUniversePublic;

    m_onlineIndividual.InstancedSet(hash * 2, kInst, kUni, k_EAccountTypeIndividual);
    m_onlineGameServer.InstancedSet(hash * 2, kInst, kUni, k_EAccountTypeGameServer);
}

void CSteamIDMgr::Initialize()
{
    SIDMgrLog("Initializing\n");

    ComputeHostHashes();

#ifdef REVEMU_ENABLE_EOS
    if (eosnet.IsLoggedIn())
    {
        const std::string& puid = eosnet.GetLocalPUID();
        if (!puid.empty())
            ComputeOnlineIDs(puid.c_str());
    }
#endif

    RefreshMode();
    LogCurrentIDs();
}

void CSteamIDMgr::Shutdown()
{
    SIDMgrLog("Shutting down\n");
}

void CSteamIDMgr::ForceOffline(bool state)
{
    rev_force_offline.SetValue(state ? 1 : 0);
}

void CSteamIDMgr::RefreshMode()
{
    ESteamIDMode newMode;

#ifdef REVEMU_ENABLE_EOS
    const std::string& puid = eosnet.GetLocalPUID();
    const bool bOnline = eosnet.IsLoggedIn() && !puid.empty();
    if (!bOnline || rev_force_offline.GetBool())
        newMode = ESteamIDMode::Offline;
    else
        newMode = ESteamIDMode::Online;
#else
    newMode = ESteamIDMode::Offline;
#endif

    SetMode(newMode);
}

void CSteamIDMgr::SetMode(ESteamIDMode mode)
{
    static const char* kModeNames[] = { "ONLINE", "OFFLINE" };

    const bool changed = (m_mode != mode);
    if (changed)
        SIDMgrLog("Mode: %s -> %s\n", kModeNames[(int)m_mode], kModeNames[(int)mode]);

    m_mode = mode;
    ApplyActiveIDs();

    if (changed)
        UpdateMappings(m_bAsServer);
}

void CSteamIDMgr::ApplyActiveIDs()
{
    if (m_mode == ESteamIDMode::Online)
    {
        m_Individual = m_onlineIndividual;
        m_gameServer = m_onlineGameServer;
    }
    else
    {
        m_Individual = m_offlineIndividual;
        m_gameServer = m_offlineGameServer;
    }
}

void CSteamIDMgr::Tick()
{
#ifdef REVEMU_ENABLE_EOS
    static int s_LastEOSLoggedIn = -1;

    const int cur = eosnet.IsLoggedIn() ? 1 : 0;
    if (cur == s_LastEOSLoggedIn)
        return;

    const bool bFirstCall = (s_LastEOSLoggedIn == -1);
    s_LastEOSLoggedIn = cur;

    if (cur == 1)
    {
        const std::string& puid = eosnet.GetLocalPUID();
        if (puid.empty())
        {
            SIDMgrLog("[WARN] EOS connected but PUID is empty\n");
            return;
        }

        SIDMgrLog("EOS connected (PUID=%s)\n", puid.c_str());
        ComputeOnlineIDs(puid.c_str());
        RefreshMode();
        LogCurrentIDs();
    }
    else if (!bFirstCall)
    {
        SIDMgrLog("EOS disconnected\n");
        RefreshMode();
        LogCurrentIDs();
    }
#endif
}

void CSteamIDMgr::LogCurrentIDs(bool all) const
{
    static const char* kModeNames[] = { "ONLINE", "OFFLINE" };

    SIDMgrLog("Current IDs (%s mode):\n", kModeNames[(int)m_mode]);

    if (all)
    {
        SIDMgrLog("  Online User       : %s\n", m_onlineIndividual.Render());
        SIDMgrLog("  Online GameServer : %s\n", m_onlineGameServer.Render());
        SIDMgrLog("  Offline User      : %s\n", m_offlineIndividual.Render());
        SIDMgrLog("  Offline GameServer: %s\n", m_offlineGameServer.Render());
    }

    SIDMgrLog("  Active User       : %s (%s)\n",
        m_Individual.Render(), m_Individual.RenderAsSteam2String());
    SIDMgrLog("  Active GameServer : %s\n", m_gameServer.Render());
}

void CSteamIDMgr::UpdateMappings(bool bAsServer)
{
#ifdef REVEMU_ENABLE_EOS
    const std::string& puid = eosnet.GetLocalPUID();
    m_bAsServer = bAsServer;

    if (puid.empty())
        return;

    const uint64 userId = m_Individual.ConvertToUint64();
    g_PUIDMapper.RegisterMapping(userId, puid.c_str());
    SIDMgrLog("Registered mapping: user = %llu <-> %s\n", userId, puid.c_str());

    if (bAsServer)
    {
        const uint64 gsId = m_gameServer.ConvertToUint64();
        g_PUIDMapper.RegisterMapping(gsId, puid.c_str());
        SIDMgrLog("Registered mapping: gameserver = %llu <-> %s\n", gsId, puid.c_str());
    }
#endif
}
