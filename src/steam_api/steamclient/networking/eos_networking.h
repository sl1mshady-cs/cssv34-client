#pragma once

#include <eos_sdk.h>
#include <eos_p2p.h>
#include <eos_connect.h>
#include <eos_common.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "steam/steamclientpublic.h"

enum EReceiveResult
{
    NoPackets = 0,
    RecvNotInitialized,
    RecvNotLoggedIn,
    RecvOffline,
    Success
};

enum ESendResult
{
    Sent = 0,
    SendNotInitialized,
    SendNotLoggedIn,
    SendOffline,
    TooLarge
};

struct CEOSNetConfig
{
    std::string ProductId;
    std::string SandboxId;
    std::string DeploymentId;
    std::string ClientId;
    std::string ClientSecret;

    std::string EncryptionKey =
        "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";

    std::string DefaultSocketName = "GameSocket";
    std::string DisplayName = "Player";
};

class CEOSNet
{
public:
    bool Initialize(const CEOSNetConfig& config);
    void Shutdown();
    void Tick();

    bool IsLoggedIn() const { return m_bLoggedIn; }
    std::string GetLocalPUID() const;
    void LogStatus() const;

    ESendResult SendP2PPacket(const char* dest_puid, const char* data, int size, int channel = 0, bool bReliable = false);
    EReceiveResult ReceiveP2PPacket(char* data, int* size, char* from_puid, int fromLen, int channel = 0);

private:
    bool m_bInitialized = false;
    bool m_bLoggedIn = false;

    EOS_HPlatform m_Platform = nullptr;
    EOS_HP2P m_HP2P = nullptr;
    EOS_HConnect m_HConnect = nullptr;
    EOS_ProductUserId m_LocalUserId = nullptr;
    EOS_NotificationId m_ConnNotifyId = EOS_INVALID_NOTIFICATIONID;

    CEOSNetConfig m_Config;

    static constexpr uint32_t MAX_PACKET_SIZE = 1170;
    static constexpr uint32_t FRAGMENT_MAGIC_SIZE = 4;
    static constexpr uint32_t FRAGMENT_HEADER_SIZE = 10;
    static constexpr uint32_t MAX_FRAGMENT_PAYLOAD = MAX_PACKET_SIZE - FRAGMENT_HEADER_SIZE;
    static constexpr uint16_t MAX_FRAGMENT_PARTS = 16384;
    static constexpr uint32_t MAX_MESSAGE_SIZE = 16 * 1024 * 1024;

    struct FragmentAssembly
    {
        uint16_t expectedParts = 0;
        uint16_t receivedParts = 0;
        std::vector<std::vector<char>> parts;
        std::vector<bool> partReceived;
    };

    std::map<std::string, std::map<uint8_t, std::map<uint16_t, FragmentAssembly>>> m_Assemblies;
    uint16_t m_NextMessageId = 0;

    void OnLoginComplete(EOS_ProductUserId localUserId);
    void StartConnectLogin();
    EOS_P2P_SocketId MakeSocketId(const char* name) const;

    void ProcessIncomingFragment(const char* senderPuid, uint8_t channel, const char* data, uint32_t size);
    bool TryGetAssembledMessage(uint8_t channel, std::string& outSender, std::vector<char>& outMessage);

    static void EOS_CALL OnCreateDeviceId(const EOS_Connect_CreateDeviceIdCallbackInfo* Data);
    static void EOS_CALL OnConnectLogin(const EOS_Connect_LoginCallbackInfo* Data);
    static void EOS_CALL OnCreateUser(const EOS_Connect_CreateUserCallbackInfo* Data);
    static void EOS_CALL OnIncomingConnectionRequest(const EOS_P2P_OnIncomingConnectionRequestInfo* Data);

    static constexpr double CONNECTIVITY_CHECK_INTERVAL = 5.0;
    static constexpr double LOCAL_STATUS_CHECK_INTERVAL = 1.0;

    double m_NextLocalCheckTime = 0.0;
    double m_NextConnectivityTime = 0.0;
    bool   m_bPendingConnectivityCheck = false;
    bool   m_bWasConnectedOnce = false;
    bool   m_bProbeFailed = false;

    void UpdateConnectionState();
    void CheckConnectivity();

    static void EOS_CALL OnConnectivityCheck(
        const EOS_Connect_QueryProductUserIdMappingsCallbackInfo* Data);
};

extern CEOSNet eosnet;
