#include "eos_puid_mapper.h"
#include <cstring>

PUIDMapper g_PUIDMapper;

static constexpr double QUERY_COOLDOWN_SEC = 3.0;

bool PUIDMapper::Initialize(const char* serverIp, uint16 serverPort)
{
	if (m_bInitialized)
		return true;

	WSADATA wsaData;
	if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0)
		return false;

	m_Socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if (m_Socket == INVALID_SOCKET)
		return false;

	u_long nonBlocking = 1;
	if (ioctlsocket(m_Socket, FIONBIO, &nonBlocking) != 0)
	{
		closesocket(m_Socket);
		m_Socket = INVALID_SOCKET;
		return false;
	}

	memset(&m_ServerAddr, 0, sizeof(m_ServerAddr));
	m_ServerAddr.sin_family = AF_INET;
	m_ServerAddr.sin_port = htons(serverPort);
	if (inet_pton(AF_INET, serverIp, &m_ServerAddr.sin_addr) != 1)
	{
		closesocket(m_Socket);
		m_Socket = INVALID_SOCKET;
		return false;
	}

	m_bInitialized = true;
	return true;
}

void PUIDMapper::Shutdown()
{
	if (m_Socket != INVALID_SOCKET)
	{
		closesocket(m_Socket);
		m_Socket = INVALID_SOCKET;
	}

	if (m_bInitialized)
	{
		WSACleanup();
		m_bInitialized = false;
	}

	m_SteamToPuid.clear();
	m_PuidToSteam.clear();
	m_SteamQueryCooldown.clear();
	m_PuidQueryCooldown.clear();
}

void PUIDMapper::SendPacket(const MapperPacket& pkt)
{
	if (!m_bInitialized || m_Socket == INVALID_SOCKET)
		return;

	sendto(m_Socket, (const char*)&pkt, sizeof(pkt), 0, (const sockaddr*)&m_ServerAddr, sizeof(m_ServerAddr));
}

void PUIDMapper::Update()
{
	if (!m_bInitialized || m_Socket == INVALID_SOCKET)
		return;

	char buf[512];
	sockaddr_in fromAddr{};
	int fromLen = sizeof(fromAddr);

	while (true)
	{
		int received = recvfrom(m_Socket, buf, sizeof(buf), 0, (sockaddr*)&fromAddr, &fromLen);
		if (received <= 0)
			break;

		if (received < (int)sizeof(MapperPacket))
			continue;

		const MapperPacket* pkt = (const MapperPacket*)buf;
		if (pkt->type != (uint8)EMapperPacketType::Response)
			continue;

		if (pkt->steamId != 0 && pkt->puid[0] != '\0')
		{
			char safePuid[PUID_MAX_LEN];
			memcpy(safePuid, pkt->puid, PUID_MAX_LEN - 1);
			safePuid[PUID_MAX_LEN - 1] = '\0';

			RegisterMapping(pkt->steamId, safePuid, false);
		}
	}
}

void PUIDMapper::RegisterMapping(uint64 steamId, const char* puid, bool sendToServer)
{
	if (steamId == 0 || !puid || !puid[0])
		return;

	std::string puidStr(puid);
	m_SteamToPuid[steamId] = puidStr;
	m_PuidToSteam[puidStr] = steamId;

	if (sendToServer)
	{
		MapperPacket pkt{};
		pkt.type = (uint8)EMapperPacketType::Register;
		pkt.steamId = steamId;
		strncpy_s(pkt.puid, puid, PUID_MAX_LEN - 1);
		SendPacket(pkt);
	}
}

const char* PUIDMapper::GetPUID(uint64 steamId)
{
	if (steamId == 0)
		return "";

	auto it = m_SteamToPuid.find(steamId);
	if (it != m_SteamToPuid.end())
		return it->second.c_str();

	double now = Plat_FloatTime();
	double& lastQuery = m_SteamQueryCooldown[steamId];
	if (now - lastQuery >= QUERY_COOLDOWN_SEC)
	{
		lastQuery = now;

		MapperPacket pkt{};
		pkt.type = (uint8)EMapperPacketType::QueryBySteamID;
		pkt.steamId = steamId;
		SendPacket(pkt);
	}

	return "";
}

uint64 PUIDMapper::GetSteamID(const char* puid)
{
	if (!puid || !puid[0])
		return 0;

	std::string puidStr(puid);
	auto it = m_PuidToSteam.find(puidStr);
	if (it != m_PuidToSteam.end())
		return it->second;

	double now = Plat_FloatTime();
	double& lastQuery = m_PuidQueryCooldown[puidStr];
	if (now - lastQuery >= QUERY_COOLDOWN_SEC)
	{
		lastQuery = now;

		MapperPacket pkt{};
		pkt.type = (uint8)EMapperPacketType::QueryByPUID;
		strncpy_s(pkt.puid, puid, PUID_MAX_LEN - 1);
		SendPacket(pkt);
	}

	return 0;
}
