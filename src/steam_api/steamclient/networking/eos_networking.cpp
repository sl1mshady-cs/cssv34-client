#include "eos_networking.h"

#ifdef __ANDROID__
#include <Android/eos_android.h>
#include <jni.h>
#include <SDL.h>
#include <sys/stat.h>
#endif

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <tier0/dbg.h>

CEOSNet eosnet;

static constexpr char FRAGMENT_MAGIC[4] = { 'F', 'R', 'A', 'G' };

static void EOS_LOG(const char* fmt, ...)
{
    char buf[1024];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    Msg("[EOS] %s\n", buf);
}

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

// ---------------------------------------------------------------------------
// Lifecycle & Auth
// ---------------------------------------------------------------------------

bool CEOSNet::Initialize(const CEOSNetConfig& config)
{
    if (m_bInitialized)
        return true;

#ifdef __ANDROID__
    JNIEnv* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    jobject activity = static_cast<jobject>(SDL_AndroidGetActivity());
    JavaVM* vm = nullptr;
    if (env && env->GetJavaVM(&vm) == JNI_OK && vm && activity)
    {
        EOS_Android_InitializeOptions AndroidInitOpts = {};
        AndroidInitOpts.ApiVersion = EOS_ANDROID_INITIALIZEOPTIONS_API_LATEST;
        AndroidInitOpts.VM = vm;
        AndroidInitOpts.OptionalInternalDirectory = SDL_AndroidGetInternalStoragePath();
        AndroidInitOpts.OptionalExternalDirectory = SDL_AndroidGetExternalStoragePath();

        EOS_EResult ares = EOS_Android_Initialize(&AndroidInitOpts);
        if (ares != EOS_EResult::EOS_Success && ares != EOS_EResult::EOS_AlreadyConfigured)
        {
            EOS_LOG("Initialize: EOS_Android_Initialize failed (%s)", ResultToString(ares));
        }
    }
    if (activity && env)
        env->DeleteLocalRef(activity);
#endif

    if (config.ProductId.empty() || config.SandboxId.empty() ||
        config.DeploymentId.empty() || config.ClientId.empty() ||
        config.ClientSecret.empty())
    {
        EOS_LOG("Initialize: FAILED — missing credentials");
        return false;
    }

    m_Config = config;

    EOS_InitializeOptions InitOpts = {};
    InitOpts.ApiVersion = EOS_INITIALIZE_API_LATEST;
    InitOpts.ProductName = "Game";
    InitOpts.ProductVersion = "1.0";

    EOS_EResult res = EOS_Initialize(&InitOpts);
    if (res != EOS_EResult::EOS_Success && res != EOS_EResult::EOS_AlreadyConfigured)
    {
        EOS_LOG("Initialize: EOS_Initialize failed (%s)", ResultToString(res));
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
        EOS_LOG("Initialize: EOS_Platform_Create failed");
        EOS_Shutdown();
        return false;
    }

    m_HP2P = EOS_Platform_GetP2PInterface(m_Platform);
    m_HConnect = EOS_Platform_GetConnectInterface(m_Platform);
    if (!m_HP2P || !m_HConnect)
    {
        EOS_LOG("Initialize: failed to get P2P or Connect interface");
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
    EOS_LOG("Shutdown complete");
}

void CEOSNet::Tick()
{
    if (m_Platform)
        EOS_Platform_Tick(m_Platform);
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

    // Регистрируем автопринятие P2P-соединений ТОЛЬКО после получения m_LocalUserId
    EOS_P2P_SocketId sockId = MakeSocketId(m_Config.DefaultSocketName.c_str());
    EOS_P2P_AddNotifyPeerConnectionRequestOptions ReqOpts = {};
    ReqOpts.ApiVersion = EOS_P2P_ADDNOTIFYPEERCONNECTIONREQUEST_API_LATEST;
    ReqOpts.LocalUserId = m_LocalUserId;
    ReqOpts.SocketId = &sockId;

    m_ConnNotifyId = EOS_P2P_AddNotifyPeerConnectionRequest(
        m_HP2P, &ReqOpts, this, OnIncomingConnectionRequest);

    EOS_LOG("Login OK, PUID=%s", GetLocalPUID().c_str());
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
        EOS_LOG("CreateDeviceId failed: %s", ResultToString(Data->ResultCode));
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
        EOS_LOG("ConnectLogin failed: %s", ResultToString(Data->ResultCode));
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
        EOS_LOG("CreateUser failed: %s", ResultToString(Data->ResultCode));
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
    EOS_LOG("Accepted P2P connection from %s (%s)", remoteBuf, ResultToString(res));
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
    EOS_LOG("Status: init=%d loggedIn=%d PUID=%s",
        (int)m_bInitialized, (int)m_bLoggedIn, puid.empty() ? "<none>" : puid.c_str());
}

EOS_P2P_SocketId CEOSNet::MakeSocketId(const char* name) const
{
    EOS_P2P_SocketId socketId = {};
    socketId.ApiVersion = EOS_P2P_SOCKETID_API_LATEST;
    std::strncpy(socketId.SocketName, name, EOS_P2P_SOCKETID_SOCKETNAME_SIZE - 1);
    return socketId;
}

// ---------------------------------------------------------------------------
// P2P Send & Receive
// ---------------------------------------------------------------------------

ESendResult CEOSNet::SendP2PPacket(const char* dest_puid, const char* data, int size, int channel)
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
            EOS_LOG("SendFragment %u/%u (ch %u) failed: %s", i, partCount, ch, ResultToString(r));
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
            EOS_LOG("ReceivePacket (ch %u) error: %s", targetCh, ResultToString(res));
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
