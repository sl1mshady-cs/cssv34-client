#pragma once
#include <tier0/platform.h>
#include <string>
#include <unordered_map>

#ifndef _WINSOCKAPI_
#include <winsock2.h>
#include <ws2tcpip.h>
#endif

#pragma comment(lib, "ws2_32.lib")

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

	SOCKET m_Socket = INVALID_SOCKET;
	sockaddr_in m_ServerAddr{};
	bool m_bInitialized = false;

	std::unordered_map<uint64, std::string> m_SteamToPuid;
	std::unordered_map<std::string, uint64> m_PuidToSteam;

	std::unordered_map<uint64, double> m_SteamQueryCooldown;
	std::unordered_map<std::string, double> m_PuidQueryCooldown;
};

extern PUIDMapper g_PUIDMapper;
