#include "eos_puid_mapper.h"
#include <cstring>
#include "tier0/logging.h"
#include "steam/steamclientpublic.h"

PUIDMapper g_PUIDMapper;

static constexpr double QUERY_COOLDOWN_SEC = 3.0;
static constexpr double RESYNC_INTERVAL_SEC = 15.0 * 60.0;

DEFINE_LOGGING_CHANNEL_NO_TAGS(LOG_MAPPER, "mapper", 0, LS_MESSAGE, Color(250, 161, 92, 255));

static void CloseSocketHandle(SocketHandle sock)
{
#ifdef _WIN32
	closesocket(sock);
#else
	close(sock);
#endif
}

static bool SetNonBlocking(SocketHandle sock)
{
#ifdef _WIN32
	u_long nonBlocking = 1;
	return ioctlsocket(sock, FIONBIO, &nonBlocking) == 0;
#else
	int flags = fcntl(sock, F_GETFL, 0);
	if (flags == -1)
		return false;
	return fcntl(sock, F_SETFL, flags | O_NONBLOCK) == 0;
#endif
}

static void CopyPuidSafe(char(&dst)[PUID_MAX_LEN], const char* src)
{
	std::strncpy(dst, src, PUID_MAX_LEN - 1);
	dst[PUID_MAX_LEN - 1] = '\0';
}

bool PUIDMapper::Initialize(const char* serverIp, uint16 serverPort)
{
	if (m_bInitialized)
		return true;

	if (!serverIp || !serverIp[0])
		return false;

#ifdef _WIN32
	WSADATA wsaData;
	if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0)
		return false;
#endif

	m_Socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if (m_Socket == INVALID_SOCKET_HANDLE)
	{
#ifdef _WIN32
		WSACleanup();
#endif
		return false;
	}

	if (!SetNonBlocking(m_Socket))
	{
		CloseSocketHandle(m_Socket);
		m_Socket = INVALID_SOCKET_HANDLE;
#ifdef _WIN32
		WSACleanup();
#endif
		return false;
	}

	std::memset(&m_ServerAddr, 0, sizeof(m_ServerAddr));
	m_ServerAddr.sin_family = AF_INET;
	m_ServerAddr.sin_port = htons(serverPort);
	if (inet_pton(AF_INET, serverIp, &m_ServerAddr.sin_addr) != 1)
	{
		CloseSocketHandle(m_Socket);
		m_Socket = INVALID_SOCKET_HANDLE;
#ifdef _WIN32
		WSACleanup();
#endif
		return false;
	}

	m_bInitialized = true;
	return true;
}

void PUIDMapper::Shutdown()
{
	if (m_Socket != INVALID_SOCKET_HANDLE)
	{
		CloseSocketHandle(m_Socket);
		m_Socket = INVALID_SOCKET_HANDLE;
	}

	if (m_bInitialized)
	{
#ifdef _WIN32
		WSACleanup();
#endif
		m_bInitialized = false;
	}

	m_SteamToPuid.clear();
	m_PuidToSteam.clear();
	m_SteamQueryCooldown.clear();
	m_PuidQueryCooldown.clear();
}

void PUIDMapper::SendPacket(const MapperPacket& pkt)
{
	if (!m_bInitialized || m_Socket == INVALID_SOCKET_HANDLE)
		return;

	sendto(m_Socket, reinterpret_cast<const char*>(&pkt), sizeof(pkt), 0,
		reinterpret_cast<const sockaddr*>(&m_ServerAddr), sizeof(m_ServerAddr));
}

void PUIDMapper::Update()
{
	if (!m_bInitialized || m_Socket == INVALID_SOCKET_HANDLE)
		return;

	char buf[512];

	while (true)
	{
		sockaddr_in fromAddr{};
#ifdef _WIN32
		int fromLen = sizeof(fromAddr);
#else
		socklen_t fromLen = sizeof(fromAddr);
#endif

		int received = static_cast<int>(recvfrom(
			m_Socket, buf, sizeof(buf), 0,
			reinterpret_cast<sockaddr*>(&fromAddr), &fromLen));

		if (received <= 0)
			break;

		if (received < static_cast<int>(sizeof(MapperPacket)))
			continue;

		const auto* pkt = reinterpret_cast<const MapperPacket*>(buf);
		if (pkt->type != static_cast<uint8>(EMapperPacketType::Response))
			continue;

		if (pkt->steamId != 0 && pkt->puid[0] != '\0')
		{
			char safePuid[PUID_MAX_LEN];
			std::memcpy(safePuid, pkt->puid, PUID_MAX_LEN - 1);
			safePuid[PUID_MAX_LEN - 1] = '\0';

			RegisterMapping(pkt->steamId, safePuid, false);
		}
	}

	const double now = Plat_FloatTime();

	if (m_NextResyncTime == 0.0)
	{
		m_NextResyncTime = now + RESYNC_INTERVAL_SEC;
	}
	else if (now >= m_NextResyncTime)
	{
		ResyncAllMappings();
		m_NextResyncTime = now + RESYNC_INTERVAL_SEC;
	}
}

void PUIDMapper::RegisterMapping(uint64 steamId, const char* puid, bool sendToServer)
{
	if (steamId == 0 || !puid || !puid[0])
		return;

	std::string puidStr(puid);
	m_SteamToPuid[steamId] = puidStr;

	CSteamID sid(steamId);
	if (m_PuidToSteam.find(puidStr) == m_PuidToSteam.end() || sid.BIndividualAccount())
	{
		m_PuidToSteam[puidStr] = steamId;
	}

	if (sendToServer)
	{
		MapperPacket pkt{};
		pkt.type = static_cast<uint8>(EMapperPacketType::Register);
		pkt.steamId = steamId;
		CopyPuidSafe(pkt.puid, puid);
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
		pkt.type = static_cast<uint8>(EMapperPacketType::QueryBySteamID);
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
		pkt.type = static_cast<uint8>(EMapperPacketType::QueryByPUID);
		CopyPuidSafe(pkt.puid, puid);
		SendPacket(pkt);
	}

	return 0;
}

void PUIDMapper::ResyncAllMappings()
{
	if (m_SteamToPuid.empty())
		return;

	for (const auto& entry : m_SteamToPuid)
	{
		MapperPacket pkt{};
		pkt.type = static_cast<uint8>(EMapperPacketType::Register);
		pkt.steamId = entry.first;
		CopyPuidSafe(pkt.puid, entry.second.c_str());
		SendPacket(pkt);
	}

	Log_Msg(LOG_MAPPER, "Resynced %i mappings", m_SteamToPuid.size());
}