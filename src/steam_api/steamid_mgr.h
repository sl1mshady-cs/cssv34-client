#pragma once
#include <cstdint>
#include <string>
#include "steam/steamclientpublic.h"
#ifdef REVEMU_ENABLE_EOS
#include "steamclient/networking/eos_networking.h"
#include "steamclient/networking/eos_puid_mapper.h"
#endif

enum class ESteamIDMode : uint8_t
{
    Online,
    Offline
};

class CSteamIDMgr
{
public:
    void Initialize();
    void Shutdown();
    void Tick();

    CSteamID GetIndividualID() const { return m_Individual; }
    CSteamID GetGameServerID() const { return m_gameServer; }

    CSteamID GetOnlineUserID() const { return m_onlineIndividual; }
    CSteamID GetOnlineGameServerID() const { return m_onlineGameServer; }
    CSteamID GetOfflineUserID() const { return m_offlineIndividual; }
    CSteamID GetOfflineGameServerID() const { return m_offlineGameServer; }

    CSteamID generateSteamIDClan()
    {
        return CSteamID(getHostID() * 2, k_EChatInstanceFlagClan, k_EUniversePublic, k_EAccountTypeChat);
    }

    ESteamIDMode GetMode() const { return m_mode; }
    bool IsOffline() const { return m_mode == ESteamIDMode::Offline; }

    void ForceOffline(bool state);
    void RefreshMode();

    void UpdateMappings(bool bAsServer);
    void LogCurrentIDs(bool all = false) const;

    std::string GetHWID() const;
    uint32 GetHWIDHash() const;

private:
    void SetMode(ESteamIDMode mode);
    void ApplyActiveIDs();
    void ComputeHostHashes();
    void ComputeOnlineIDs(const char* puid);

    static unsigned int getHostID();

    CSteamID m_onlineIndividual;
    CSteamID m_onlineGameServer;
    CSteamID m_offlineIndividual;
    CSteamID m_offlineGameServer;

    CSteamID m_Individual;
    CSteamID m_gameServer;

    ESteamIDMode m_mode = ESteamIDMode::Offline;
    bool m_bAsServer = false;
};

extern CSteamIDMgr steamidmgr;