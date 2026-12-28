#pragma once
#include <tier0/platform.h>
#include <string>
#include <unordered_map>

#ifdef _WIN32
#ifndef _WINSOCKAPI_
#include <winsock2.h>
#include <ws2tcpip.h>
#endif
#pragma comment(lib, "ws2_32.lib")
using SocketHandle = SOCKET;
constexpr SocketHandle INVALID_SOCKET_HANDLE = INVALID_SOCKET;
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
using SocketHandle = int;
constexpr SocketHandle INVALID_SOCKET_HANDLE = -1;
#endif

constexpr int PUID_MAX_LEN = 33;

enum class EMapperPacketType : uint8
{
	Register = 1,
	QueryBySteamID = 2,
	QueryByPUID = 3,
	Response = 4
};

#pragma pack(push, 1)
struct MapperPacket
{
	uint8 type;
	uint64 steamId;
	char puid[PUID_MAX_LEN];
};
#pragma pack(pop)

class PUIDMapper
{
public:
	bool Initialize(const char* serverIp, uint16 serverPort = 10232);
	void Shutdown();

	void Update();

	void RegisterMapping(uint64 steamId, const char* puid, bool sendToServer = true);

	const char* GetPUID(uint64 steamId);

	uint64 GetSteamID(const char* puid);

private:
	void SendPacket(const MapperPacket& pkt);

	SocketHandle m_Socket = INVALID_SOCKET_HANDLE;
	sockaddr_in m_ServerAddr{};
	bool m_bInitialized = false;

	std::unordered_map<uint64, std::string> m_SteamToPuid;
	std::unordered_map<std::string, uint64> m_PuidToSteam;

	std::unordered_map<uint64, double> m_SteamQueryCooldown;
	std::unordered_map<std::string, double> m_PuidQueryCooldown;

	double m_NextResyncTime = 0.0;
	void ResyncAllMappings();
};

extern PUIDMapper g_PUIDMapper;
