#include "eos_networking.h"

#ifdef __ANDROID__
#include <Android/eos_Android.h>
#include <jni.h>
#include <SDL.h>
#include <sys/stat.h>
#endif

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <array>
#include <tier0/dbg.h>

CEOSNet eosnet;

static constexpr char FRAGMENT_MAGIC[4] = { 'F', 'R', 'A', 'G' };

DEFINE_LOGGING_CHANNEL_NO_TAGS(LOG_EPICONLINESERVICES, "online-services", 0, LS_MESSAGE, Color(250, 161, 92, 255));

static const char* ResultToString(EOS_EResult r)
{
    const char* s = EOS_EResult_ToString(r);
    return s ? s : "Unknown";
}

static uint16_t ReadU16(const char* p)
{
    return static_cast<uint16_t>(static_cast<uint8_t>(p[0])) |
        (static_cast<uint16_t>(static_cast<uint8_t>(p[1])) << 8);
}

static void WriteU16(char* p, uint16_t v)
{
    p[0] = static_cast<char>(v & 0xFF);
    p[1] = static_cast<char>((v >> 8) & 0xFF);
}

bool CEOSNet::Initialize(const CEOSNetConfig& config)
{
    if (m_bInitialized)
        return true;

    if (config.ProductId.empty() || config.SandboxId.empty() ||
        config.DeploymentId.empty() || config.ClientId.empty() ||
        config.ClientSecret.empty())
    {
        Log_Msg(LOG_EPICONLINESERVICES, "Initialize: FAILED — missing credentials\n");
        return false;
    }

    m_Config = config;

    EOS_InitializeOptions InitOpts = {};
    InitOpts.ApiVersion = EOS_INITIALIZE_API_LATEST;
    InitOpts.ProductName = "Game";
    InitOpts.ProductVersion = "1.0";

#ifdef __ANDROID__
    EOS_Android_InitializeOptions AndroidInitOpts = {};
    AndroidInitOpts.ApiVersion = EOS_ANDROID_INITIALIZEOPTIONS_API_LATEST;
    AndroidInitOpts.OptionalInternalDirectory = SDL_AndroidGetInternalStoragePath();
    AndroidInitOpts.OptionalExternalDirectory = SDL_AndroidGetExternalStoragePath();
    InitOpts.SystemInitializeOptions = &AndroidInitOpts;
#endif

    EOS_EResult res = EOS_Initialize(&InitOpts);
    if (res != EOS_EResult::EOS_Success && res != EOS_EResult::EOS_AlreadyConfigured)
    {
        Log_Msg(LOG_EPICONLINESERVICES, "Initialize: EOS_Initialize failed (%s)\n", ResultToString(res));
        return false;
    }

    EOS_Platform_Options PlatformOpts = {};
    PlatformOpts.ApiVersion = EOS_PLATFORM_OPTIONS_API_LATEST;
    PlatformOpts.ProductId = m_Config.ProductId.c_str();
    PlatformOpts.SandboxId = m_Config.SandboxId.c_str();
    PlatformOpts.DeploymentId = m_Config.DeploymentId.c_str();
    PlatformOpts.ClientCredentials.ClientId = m_Config.ClientId.c_str();
    PlatformOpts.ClientCredentials.ClientSecret = m_Config.ClientSecret.c_str();
    PlatformOpts.bIsServer = false;
    PlatformOpts.EncryptionKey = m_Config.EncryptionKey.c_str();

#ifdef __ANDROID__
    std::string cacheDir;
    if (const char* internalPath = SDL_AndroidGetInternalStoragePath())
    {
        cacheDir = std::string(internalPath) + "/eos_cache";
        mkdir(cacheDir.c_str(), 0755);
        PlatformOpts.CacheDirectory = cacheDir.c_str();
    }
#endif

    m_Platform = EOS_Platform_Create(&PlatformOpts);
    if (!m_Platform)
    {
        Log_Msg(LOG_EPICONLINESERVICES, "Initialize: EOS_Platform_Create failed\n");
        EOS_Shutdown();
        return false;
    }

    m_HP2P = EOS_Platform_GetP2PInterface(m_Platform);
    m_HConnect = EOS_Platform_GetConnectInterface(m_Platform);
    if (!m_HP2P || !m_HConnect)
    {
        Log_Msg(LOG_EPICONLINESERVICES, "Initialize: failed to get P2P or Connect interface\n");
        Shutdown();
        return false;
    }

    m_bInitialized = true;

    EOS_Connect_CreateDeviceIdOptions DevOpts = {};
    DevOpts.ApiVersion = EOS_CONNECT_CREATEDEVICEID_API_LATEST;
#ifdef __ANDROID__
    DevOpts.DeviceModel = "Android";
#else
    DevOpts.DeviceModel = "PC";
#endif

    EOS_Connect_CreateDeviceId(m_HConnect, &DevOpts, this, OnCreateDeviceId);

    return true;
}

void CEOSNet::Shutdown()
{
    if (!m_Platform && !m_bInitialized)
        return;

    if (m_HP2P && m_ConnNotifyId != EOS_INVALID_NOTIFICATIONID)
    {
        EOS_P2P_RemoveNotifyPeerConnectionRequest(m_HP2P, m_ConnNotifyId);
        m_ConnNotifyId = EOS_INVALID_NOTIFICATIONID;
    }

    m_bPendingConnectivityCheck = false;
    m_NextLocalCheckTime = 0.0;
    m_NextConnectivityTime = 0.0;
    m_bWasConnectedOnce = false;

    m_Assemblies.clear();
    m_LocalUserId = nullptr;
    m_HP2P = nullptr;
    m_HConnect = nullptr;
    m_bLoggedIn = false;
    m_bInitialized = false;

    if (m_Platform)
    {
        EOS_Platform_Release(m_Platform);
        m_Platform = nullptr;
    }

    EOS_Shutdown();
    Log_Msg(LOG_EPICONLINESERVICES, "Shutdown complete\n");
}

void CEOSNet::Tick()
{
    if (m_Platform)
        EOS_Platform_Tick(m_Platform);

    UpdateConnectionState();
}

void CEOSNet::StartConnectLogin()
{
    EOS_Connect_Credentials Credentials = {};
    Credentials.ApiVersion = EOS_CONNECT_CREDENTIALS_API_LATEST;
    Credentials.Type = EOS_EExternalCredentialType::EOS_ECT_DEVICEID_ACCESS_TOKEN;

    EOS_Connect_UserLoginInfo UserInfo = {};
    UserInfo.ApiVersion = EOS_CONNECT_USERLOGININFO_API_LATEST;
    UserInfo.DisplayName = m_Config.DisplayName.empty() ? "Player" : m_Config.DisplayName.c_str();

    EOS_Connect_LoginOptions LoginOpts = {};
    LoginOpts.ApiVersion = EOS_CONNECT_LOGIN_API_LATEST;
    LoginOpts.Credentials = &Credentials;
    LoginOpts.UserLoginInfo = &UserInfo;

    EOS_Connect_Login(m_HConnect, &LoginOpts, this, OnConnectLogin);
}

void CEOSNet::OnLoginComplete(EOS_ProductUserId localUserId)
{
    m_LocalUserId = localUserId;
    m_bLoggedIn = true;

    const double now = Plat_FloatTime();
    m_NextLocalCheckTime = now + LOCAL_STATUS_CHECK_INTERVAL;
    m_NextConnectivityTime = now + CONNECTIVITY_CHECK_INTERVAL;
    m_bPendingConnectivityCheck = false;

    EOS_P2P_SocketId sockId = MakeSocketId(m_Config.DefaultSocketName.c_str());
    EOS_P2P_AddNotifyPeerConnectionRequestOptions ReqOpts = {};
    ReqOpts.ApiVersion = EOS_P2P_ADDNOTIFYPEERCONNECTIONREQUEST_API_LATEST;
    ReqOpts.LocalUserId = m_LocalUserId;
    ReqOpts.SocketId = &sockId;

    m_ConnNotifyId = EOS_P2P_AddNotifyPeerConnectionRequest(
        m_HP2P, &ReqOpts, this, OnIncomingConnectionRequest);

    Log_Msg(LOG_EPICONLINESERVICES, "Login OK, PUID=%s\n", GetLocalPUID().c_str());
}

void EOS_CALL CEOSNet::OnCreateDeviceId(const EOS_Connect_CreateDeviceIdCallbackInfo* Data)
{
    if (!Data || !Data->ClientData)
        return;

    auto* self = static_cast<CEOSNet*>(Data->ClientData);
    if (Data->ResultCode == EOS_EResult::EOS_Success ||
        Data->ResultCode == EOS_EResult::EOS_DuplicateNotAllowed)
    {
        self->StartConnectLogin();
    }
    else
    {
        Log_Msg(LOG_EPICONLINESERVICES, "CreateDeviceId failed: %s\n", ResultToString(Data->ResultCode));
    }
}

void EOS_CALL CEOSNet::OnConnectLogin(const EOS_Connect_LoginCallbackInfo* Data)
{
    if (!Data || !Data->ClientData)
        return;

    auto* self = static_cast<CEOSNet*>(Data->ClientData);
    if (Data->ResultCode == EOS_EResult::EOS_Success)
    {
        self->OnLoginComplete(Data->LocalUserId);
    }
    else if (Data->ResultCode == EOS_EResult::EOS_InvalidUser)
    {
        EOS_Connect_CreateUserOptions Opts = {};
        Opts.ApiVersion = EOS_CONNECT_CREATEUSER_API_LATEST;
        Opts.ContinuanceToken = Data->ContinuanceToken;
        EOS_Connect_CreateUser(self->m_HConnect, &Opts, self, OnCreateUser);
    }
    else
    {
        Log_Msg(LOG_EPICONLINESERVICES, "ConnectLogin failed: %s\n", ResultToString(Data->ResultCode));
    }
}

void EOS_CALL CEOSNet::OnCreateUser(const EOS_Connect_CreateUserCallbackInfo* Data)
{
    if (!Data || !Data->ClientData)
        return;

    auto* self = static_cast<CEOSNet*>(Data->ClientData);
    if (Data->ResultCode == EOS_EResult::EOS_Success)
        self->OnLoginComplete(Data->LocalUserId);
    else
        Log_Msg(LOG_EPICONLINESERVICES, "CreateUser failed: %s\n", ResultToString(Data->ResultCode));
}

void EOS_CALL CEOSNet::OnIncomingConnectionRequest(const EOS_P2P_OnIncomingConnectionRequestInfo* Data)
{
    if (!Data || !Data->ClientData || !Data->SocketId)
        return;

    auto* self = static_cast<CEOSNet*>(Data->ClientData);

    EOS_P2P_AcceptConnectionOptions Opts = {};
    Opts.ApiVersion = EOS_P2P_ACCEPTCONNECTION_API_LATEST;
    Opts.LocalUserId = Data->LocalUserId;
    Opts.RemoteUserId = Data->RemoteUserId;
    Opts.SocketId = Data->SocketId;

    EOS_EResult res = EOS_P2P_AcceptConnection(self->m_HP2P, &Opts);

    char remoteBuf[EOS_PRODUCTUSERID_MAX_LENGTH + 1] = {};
    int32_t len = sizeof(remoteBuf);
    EOS_ProductUserId_ToString(Data->RemoteUserId, remoteBuf, &len);
    Log_Msg(LOG_EPICONLINESERVICES, "Accepted P2P connection from %s (%s)\n", remoteBuf, ResultToString(res));
}

std::string CEOSNet::GetLocalPUID() const
{
    if (!m_LocalUserId)
        return {};

    char buf[EOS_PRODUCTUSERID_MAX_LENGTH + 1] = {};
    int32_t len = sizeof(buf);
    if (EOS_ProductUserId_ToString(m_LocalUserId, buf, &len) != EOS_EResult::EOS_Success)
        return {};

    return buf;
}

void CEOSNet::LogStatus() const
{
    const std::string puid = GetLocalPUID();
    Log_Msg(LOG_EPICONLINESERVICES, "Status: init=%d loggedIn=%d PUID=%s\n",
        (int)m_bInitialized, (int)m_bLoggedIn, puid.empty() ? "<none>" : puid.c_str());
}

EOS_P2P_SocketId CEOSNet::MakeSocketId(const char* name) const
{
    EOS_P2P_SocketId socketId = {};
    socketId.ApiVersion = EOS_P2P_SOCKETID_API_LATEST;
    std::strncpy(socketId.SocketName, name, EOS_P2P_SOCKETID_SOCKETNAME_SIZE - 1);
    return socketId;
}

ESendResult CEOSNet::SendP2PPacket(const char* dest_puid, const char* data, int size, int channel, bool bReliable)
{
    if (!m_bInitialized) return SendNotInitialized;
    if (!m_bLoggedIn)    return SendNotLoggedIn;
    if (!dest_puid || !data || size <= 0) return SendOffline;
    if (static_cast<uint32_t>(size) > MAX_MESSAGE_SIZE) return TooLarge;

    EOS_ProductUserId dest = EOS_ProductUserId_FromString(dest_puid);
    if (!dest)
        return SendOffline;

    const EOS_P2P_SocketId socketId = MakeSocketId(m_Config.DefaultSocketName.c_str());
    const uint8_t ch = static_cast<uint8_t>(channel);

    EOS_P2P_SendPacketOptions Opts = {};
    Opts.ApiVersion = EOS_P2P_SENDPACKET_API_LATEST;
    Opts.LocalUserId = m_LocalUserId;
    Opts.RemoteUserId = dest;
    Opts.SocketId = &socketId;
    Opts.Channel = ch;
    Opts.Reliability = EOS_EPacketReliability::EOS_PR_ReliableUnordered;
    Opts.bAllowDelayedDelivery = EOS_TRUE;

    if (static_cast<uint32_t>(size) <= MAX_PACKET_SIZE)
    {
        Opts.Data = data;
        Opts.DataLengthBytes = static_cast<uint32_t>(size);
        return (EOS_P2P_SendPacket(m_HP2P, &Opts) == EOS_EResult::EOS_Success) ? Sent : SendOffline;
    }

    const uint32_t totalSize = static_cast<uint32_t>(size);
    const uint32_t partCount = (totalSize + MAX_FRAGMENT_PAYLOAD - 1) / MAX_FRAGMENT_PAYLOAD;
    if (partCount == 0 || partCount > MAX_FRAGMENT_PARTS)
        return TooLarge;

    const uint16_t msgId = m_NextMessageId++;
    std::vector<char> packet(MAX_PACKET_SIZE);
    std::memcpy(packet.data(), FRAGMENT_MAGIC, FRAGMENT_MAGIC_SIZE);
    WriteU16(packet.data() + 4, msgId);
    WriteU16(packet.data() + 8, static_cast<uint16_t>(partCount));

    for (uint32_t i = 0; i < partCount; ++i)
    {
        const uint32_t offset = i * MAX_FRAGMENT_PAYLOAD;
        const uint32_t partSize = std::min<uint32_t>(MAX_FRAGMENT_PAYLOAD, totalSize - offset);

        WriteU16(packet.data() + 6, static_cast<uint16_t>(i));
        std::memcpy(packet.data() + FRAGMENT_HEADER_SIZE, data + offset, partSize);

        Opts.Data = packet.data();
        Opts.DataLengthBytes = FRAGMENT_HEADER_SIZE + partSize;

        EOS_EResult r = EOS_P2P_SendPacket(m_HP2P, &Opts);
        if (r != EOS_EResult::EOS_Success)
        {
            Log_Msg(LOG_EPICONLINESERVICES, "SendFragment %u/%u (ch %u) failed: %s\n", i, partCount, ch, ResultToString(r));
            return SendOffline;
        }
    }

    return Sent;
}

void CEOSNet::ProcessIncomingFragment(const char* senderPuid, uint8_t channel, const char* data, uint32_t size)
{
    if (size < FRAGMENT_HEADER_SIZE)
        return;

    const uint16_t msgId = ReadU16(data + 4);
    const uint16_t partIndex = ReadU16(data + 6);
    const uint16_t partCount = ReadU16(data + 8);

    if (partCount == 0 || partCount > MAX_FRAGMENT_PARTS || partIndex >= partCount)
        return;

    auto& assembly = m_Assemblies[senderPuid][channel][msgId];
    if (assembly.expectedParts == 0)
    {
        assembly.expectedParts = partCount;
        assembly.parts.resize(partCount);
        assembly.partReceived.assign(partCount, false);
    }

    if (assembly.expectedParts != partCount || assembly.partReceived[partIndex])
        return;

    const uint32_t payloadSize = size - FRAGMENT_HEADER_SIZE;
    assembly.parts[partIndex].assign(data + FRAGMENT_HEADER_SIZE, data + FRAGMENT_HEADER_SIZE + payloadSize);
    assembly.partReceived[partIndex] = true;
    assembly.receivedParts++;
}

bool CEOSNet::TryGetAssembledMessage(uint8_t channel, std::string& outSender, std::vector<char>& outMessage)
{
    for (auto senderIt = m_Assemblies.begin(); senderIt != m_Assemblies.end(); ++senderIt)
    {
        auto chIt = senderIt->second.find(channel);
        if (chIt == senderIt->second.end())
            continue;

        auto& msgMap = chIt->second;
        for (auto msgIt = msgMap.begin(); msgIt != msgMap.end(); ++msgIt)
        {
            auto& asmObj = msgIt->second;
            if (asmObj.expectedParts > 0 && asmObj.receivedParts == asmObj.expectedParts)
            {
                size_t total = 0;
                for (const auto& p : asmObj.parts)
                    total += p.size();

                outMessage.clear();
                outMessage.reserve(total);
                for (const auto& p : asmObj.parts)
                    outMessage.insert(outMessage.end(), p.begin(), p.end());

                outSender = senderIt->first;
                msgMap.erase(msgIt);
                return true;
            }
        }
    }
    return false;
}

EReceiveResult CEOSNet::ReceiveP2PPacket(char* data, int* size, char* from_puid, int fromLen, int channel)
{
    if (!m_bInitialized) return RecvNotInitialized;
    if (!m_bLoggedIn)    return RecvNotLoggedIn;
    if (!data || !size || *size <= 0 || !from_puid || fromLen <= 0) return RecvOffline;

    const uint8_t targetCh = static_cast<uint8_t>(channel);
    char rawBuf[MAX_PACKET_SIZE];

    while (true)
    {
        EOS_ProductUserId remoteUserId = nullptr;
        EOS_P2P_SocketId outSocketId = {};
        uint8_t outChannel = 0;
        uint32_t bytesWritten = 0;
        uint8_t reqChannel = targetCh;

        EOS_P2P_ReceivePacketOptions Opts = {};
        Opts.ApiVersion = EOS_P2P_RECEIVEPACKET_API_LATEST;
        Opts.LocalUserId = m_LocalUserId;
        Opts.MaxDataSizeBytes = MAX_PACKET_SIZE;
        Opts.RequestedChannel = &reqChannel;

        EOS_EResult res = EOS_P2P_ReceivePacket(
            m_HP2P, &Opts, &remoteUserId, &outSocketId, &outChannel, rawBuf, &bytesWritten);

        if (res == EOS_EResult::EOS_NotFound)
            break;

        if (res != EOS_EResult::EOS_Success)
        {
            Log_Msg(LOG_EPICONLINESERVICES, "ReceivePacket (ch %u) error: %s\n", targetCh, ResultToString(res));
            break;
        }

        if (bytesWritten == 0)
            continue;

        char senderPuid[EOS_PRODUCTUSERID_MAX_LENGTH + 1] = {};
        int32_t senderPuidLen = sizeof(senderPuid);
        if (EOS_ProductUserId_ToString(remoteUserId, senderPuid, &senderPuidLen) != EOS_EResult::EOS_Success)
            continue;

        if (bytesWritten >= FRAGMENT_HEADER_SIZE &&
            std::memcmp(rawBuf, FRAGMENT_MAGIC, FRAGMENT_MAGIC_SIZE) == 0)
        {
            ProcessIncomingFragment(senderPuid, outChannel, rawBuf, bytesWritten);
            continue;
        }

        const int copySize = std::min<int>(*size, static_cast<int>(bytesWritten));
        std::memcpy(data, rawBuf, copySize);
        *size = copySize;

        std::strncpy(from_puid, senderPuid, fromLen - 1);
        from_puid[fromLen - 1] = '\0';
        return Success;
    }

    std::string sender;
    std::vector<char> assembled;
    if (TryGetAssembledMessage(targetCh, sender, assembled))
    {
        const int copySize = std::min<int>(*size, static_cast<int>(assembled.size()));
        std::memcpy(data, assembled.data(), copySize);
        *size = copySize;

        std::strncpy(from_puid, sender.c_str(), fromLen - 1);
        from_puid[fromLen - 1] = '\0';
        return Success;
    }

    return NoPackets;
}

void CEOSNet::UpdateConnectionState()
{
    if (!m_HConnect || !m_LocalUserId)
        return;

    const double now = Plat_FloatTime();

    if (now >= m_NextLocalCheckTime)
    {
        m_NextLocalCheckTime = now + LOCAL_STATUS_CHECK_INTERVAL;

        const EOS_ELoginStatus status = EOS_Connect_GetLoginStatus(m_HConnect, m_LocalUserId);
        const bool bLocallyLoggedIn = (status == EOS_ELoginStatus::EOS_LS_LoggedIn);

        if (!bLocallyLoggedIn)
        {
            if (m_bLoggedIn)
            {
                Log_Msg(LOG_EPICONLINESERVICES, "Local status: NOT logged in\n");
                m_bLoggedIn = false;
            }
            m_bProbeFailed = false;
        }
        else if (!m_bProbeFailed)
        {
            if (!m_bLoggedIn)
            {
                Log_Msg(LOG_EPICONLINESERVICES, "Local status: logged in\n");
                m_bLoggedIn = true;
            }
        }
    }

    if (!m_bPendingConnectivityCheck && now >= m_NextConnectivityTime)
    {
        m_NextConnectivityTime = now + CONNECTIVITY_CHECK_INTERVAL;
        if (m_bLoggedIn || m_bProbeFailed)
            CheckConnectivity();
    }
}

void CEOSNet::CheckConnectivity()
{
    EOS_Connect_QueryProductUserIdMappingsOptions Opts = {};
    Opts.ApiVersion = EOS_CONNECT_QUERYPRODUCTUSERIDMAPPINGS_API_LATEST;
    Opts.LocalUserId = m_LocalUserId;

    EOS_ProductUserId target = m_LocalUserId;
    Opts.ProductUserIds = &target;
    Opts.ProductUserIdCount = 1;

    EOS_Connect_QueryProductUserIdMappings(
        m_HConnect, &Opts, this, OnConnectivityCheck);

    m_bPendingConnectivityCheck = true;
}

void EOS_CALL CEOSNet::OnConnectivityCheck(
    const EOS_Connect_QueryProductUserIdMappingsCallbackInfo* Data)
{
    if (!Data || !Data->ClientData)
        return;

    auto* self = static_cast<CEOSNet*>(Data->ClientData);
    self->m_bPendingConnectivityCheck = false;

    if (Data->ResultCode == EOS_EResult::EOS_Success)
    {
        if (self->m_bProbeFailed)
        {
            Log_Msg(LOG_EPICONLINESERVICES, "Connectivity restored\n");
            self->m_bProbeFailed = false;
        }
        if (!self->m_bLoggedIn)
            self->m_bLoggedIn = true;
        return;
    }

    Log_Msg(LOG_EPICONLINESERVICES,
        "Connectivity check failed: %s\n", ResultToString(Data->ResultCode));
    self->m_bProbeFailed = true;
    self->m_bLoggedIn = false;
}