#include "gameserver.h"
#include "tier1/bitbuf.h"

#include <cstring>
#include <cstdlib>
#include <algorithm>

CGameServer server;

namespace
{
	// Заголовки Valve Server Query Protocol
	constexpr int32  k_nSinglePacketHeader = -1; // 0xFFFFFFFF

	constexpr uint8  k_A2S_INFO = 0x54; // 'T'
	constexpr uint8  k_A2S_PLAYER = 0x55; // 'U'
	constexpr uint8  k_A2S_RULES = 0x56; // 'V'
	constexpr uint8  k_A2S_GETCHALLENGE = 0x57; // 'W'
	constexpr uint8  k_A2S_PING = 0x69; // 'i'

	constexpr uint8  k_S2C_CHALLENGE = 0x41; // 'A'
	constexpr uint8  k_S2A_INFO_SRC = 0x49; // 'I' (Source Engine format)
	constexpr uint8  k_S2A_PLAYER = 0x44; // 'D'
	constexpr uint8  k_S2A_RULES = 0x45; // 'E'
	constexpr uint8  k_S2A_PING_RESPONSE = 0x6A; // 'j'

	constexpr uint8  k_nProtocolVersion = 7;    // Protocol 7 для CS:S v34 (для актуальной Steam — 17/24)
	constexpr size_t k_nMaxUdpPayload = 1400;
} // namespace

CGameServer::CGameServer()
{
	m_StartTime = std::chrono::steady_clock::now();
}

void CGameServer::Start()
{
	std::lock_guard<std::mutex> lock(m_Mutex);
	m_bServerRunning = true;
	m_StartTime = std::chrono::steady_clock::now();
	m_Players.clear();
	m_OutgoingPackets.clear();

	auto ticks = static_cast<uint32>(m_StartTime.time_since_epoch().count());
	m_unChallengeSecret ^= (ticks * 2654435761u) + 0x9E3779B9u;
}

void CGameServer::Stop()
{
	std::lock_guard<std::mutex> lock(m_Mutex);
	m_bServerRunning = false;
	m_Players.clear();
	m_OutgoingPackets.clear();
}

float CGameServer::GetServerUptime() const
{
	auto now = std::chrono::steady_clock::now();
	std::chrono::duration<float> diff = now - m_StartTime;
	return MAX(0.0f, diff.count());
}

void CGameServer::PlayerConnected(CSteamID id)
{
	std::lock_guard<std::mutex> lock(m_Mutex);
	for (auto& pl : m_Players)
	{
		if (pl.id == id)
		{
			pl.connectTime = GetServerUptime();
			pl.score = 0;
			return;
		}
	}

	ServerPlayer_t player{};
	player.id = id;
	player.name[0] = '\0';
	player.score = 0;
	player.connectTime = GetServerUptime();
	m_Players.push_back(player);
}

void CGameServer::PlayerDisconnected(CSteamID id)
{
	std::lock_guard<std::mutex> lock(m_Mutex);
	m_Players.erase(
		std::remove_if(m_Players.begin(), m_Players.end(),
			[id](const ServerPlayer_t& pl) { return pl.id == id; }),
		m_Players.end()
	);
}

void CGameServer::UpdatePlayerInfo(CSteamID id, const char* name, int score)
{
	std::lock_guard<std::mutex> lock(m_Mutex);
	for (auto& pl : m_Players)
	{
		if (pl.id == id)
		{
			if (name)
			{
				std::strncpy(pl.name, name, sizeof(pl.name) - 1);
				pl.name[sizeof(pl.name) - 1] = '\0';
			}
			pl.score = score;
			return;
		}
	}

	ServerPlayer_t player{};
	player.id = id;
	if (name)
	{
		std::strncpy(player.name, name, sizeof(player.name) - 1);
		player.name[sizeof(player.name) - 1] = '\0';
	}
	player.score = score;
	player.connectTime = GetServerUptime();
	m_Players.push_back(player);
}

uint32 CGameServer::ComputeChallenge(uint32 srcIP, uint16 srcPort) const
{
	uint32 h = m_unChallengeSecret;
	h ^= srcIP * 0x85EBCA6Bu;
	h ^= static_cast<uint32>(srcPort) * 0xC2B2AE35u;
	h ^= (h >> 16);
	if (h == 0 || h == 0xFFFFFFFFu)
		h = 0x12345678u;
	return h;
}

void CGameServer::QueuePacket(uint32 dstIP, uint16 dstPort, std::vector<uint8>&& payload)
{
	if (payload.empty())
		return;

	if (m_OutgoingPackets.size() >= 256)
		m_OutgoingPackets.pop_front();

	m_OutgoingPackets.push_back(OutgoingPacket_t{ dstIP, dstPort, std::move(payload) });
}

void CGameServer::SendChallenge(uint32 srcIP, uint16 srcPort)
{
	uint8 scratch[32];
	bf_write write(scratch, sizeof(scratch));

	write.WriteLong(k_nSinglePacketHeader);
	write.WriteByte(k_S2C_CHALLENGE);
	write.WriteLong(static_cast<int32>(ComputeChallenge(srcIP, srcPort)));

	std::vector<uint8> pkt(scratch, scratch + write.GetNumBytesWritten());
	QueuePacket(srcIP, srcPort, std::move(pkt));
}

bool CGameServer::HandleIncomingPacket(const void* pData, int cbData, uint32 srcIP, uint16 srcPort)
{
	if (!pData || cbData < 5)
		return false;

	bf_read read(pData, cbData);
	if (read.ReadLong() != k_nSinglePacketHeader)
		return false;

	const uint8 packetType = static_cast<uint8>(read.ReadByte());

	std::lock_guard<std::mutex> lock(m_Mutex);
	if (!m_bServerRunning)
		return false;

	const auto* pBytes = static_cast<const uint8*>(pData);

	switch (packetType)
	{
	case k_A2S_INFO:
		HandleA2SInfo(pBytes, cbData, srcIP, srcPort);
		return true;

	case k_A2S_PLAYER:
		HandleA2SPlayer(pBytes, cbData, srcIP, srcPort);
		return true;

	case k_A2S_RULES:
		HandleA2SRules(pBytes, cbData, srcIP, srcPort);
		return true;

	case k_A2S_GETCHALLENGE:
		SendChallenge(srcIP, srcPort);
		return true;

	case k_A2S_PING:
	{
		uint8 scratch[32];
		bf_write write(scratch, sizeof(scratch));
		write.WriteLong(k_nSinglePacketHeader);
		write.WriteByte(k_S2A_PING_RESPONSE);
		write.WriteString("00000000000000");

		std::vector<uint8> pkt(scratch, scratch + write.GetNumBytesWritten());
		QueuePacket(srcIP, srcPort, std::move(pkt));
		return true;
	}

	default:
		return false;
	}
}

void CGameServer::HandleA2SInfo(const uint8* pBytes, int cbData, uint32 srcIP, uint16 srcPort)
{
	static constexpr char k_szExpectedPayload[] = "Source Engine Query";

	bf_read read(pBytes, cbData);
	read.Seek(5 * 8);

	char queryStr[64] = {};
	if (!read.ReadString(queryStr, sizeof(queryStr)) ||
		std::strcmp(queryStr, k_szExpectedPayload) != 0)
	{
		return;
	}

	if (read.GetNumBytesLeft() >= 4)
	{
		uint32 clientChallenge = static_cast<uint32>(read.ReadLong());
		uint32 expectedChallenge = ComputeChallenge(srcIP, srcPort);
		if (clientChallenge != expectedChallenge)
		{
			SendChallenge(srcIP, srcPort);
			return;
		}
	}

	uint8 scratch[k_nMaxUdpPayload];
	bf_write write(scratch, sizeof(scratch));

	write.WriteLong(k_nSinglePacketHeader);
	write.WriteByte(k_S2A_INFO_SRC);
	write.WriteByte(k_nProtocolVersion);

	write.WriteString(m_sServerName.c_str());
	write.WriteString(m_sMapName.c_str());
	write.WriteString(m_sModDir.c_str());
	write.WriteString(m_sGameDescription.c_str());

	write.WriteShort(static_cast<int16>(m_unAppID & 0xFFFF));

	uint8 playerCount = static_cast<uint8>(std::min<size_t>(m_Players.size(), 255));
	uint8 maxPlayers = static_cast<uint8>(std::clamp(m_nMaxPlayers, 0, 255));
	uint8 botCount = static_cast<uint8>(std::clamp(m_nBotPlayers, 0, 255));

	write.WriteByte(playerCount);
	write.WriteByte(maxPlayers);
	write.WriteByte(botCount);

	write.WriteByte(m_bDedicated ? 'd' : 'l');

#if defined(_WIN32)
	write.WriteByte('w');
#elif defined(__APPLE__)
	write.WriteByte('m');
#else
	write.WriteByte('l');
#endif

	write.WriteByte(m_bPasswordProtected ? 1 : 0);
	write.WriteByte(m_bSecure ? 1 : 0);

	write.WriteString(m_sVersion.c_str());

	uint8 edf = 0x80 | 0x10 | 0x01;
	if (m_unSpectatorPort != 0)
		edf |= 0x40;
	if (!m_sGameTags.empty())
		edf |= 0x20;

	write.WriteByte(edf);

	if (edf & 0x80)
	{
		write.WriteShort(static_cast<int16>(m_unGamePort));
	}
	if (edf & 0x10)
	{
		uint64 serverSteamID = (1ULL << 56) | (4ULL << 52) | (1ULL << 32) | 1ULL;
		write.WriteLongLong(static_cast<int64>(serverSteamID));
	}
	if (edf & 0x40)
	{
		write.WriteShort(static_cast<int16>(m_unSpectatorPort));
		write.WriteString(m_sSpectatorServerName.c_str());
	}
	if (edf & 0x20)
	{
		write.WriteString(m_sGameTags.c_str());
	}
	if (edf & 0x01)
	{
		uint64 gameID = static_cast<uint64>(m_unAppID & 0xFFFFFFu);
		write.WriteLongLong(static_cast<int64>(gameID));
	}

	if (write.IsOverflowed())
		return;

	std::vector<uint8> pkt(scratch, scratch + write.GetNumBytesWritten());
	QueuePacket(srcIP, srcPort, std::move(pkt));
}

void CGameServer::HandleA2SPlayer(const uint8* pBytes, int cbData, uint32 srcIP, uint16 srcPort)
{
	bf_read read(pBytes, cbData);
	read.Seek(5 * 8);

	if (read.GetNumBytesLeft() < 4)
	{
		SendChallenge(srcIP, srcPort);
		return;
	}

	int32 clientChallenge = read.ReadLong();
	uint32 expectedChallenge = ComputeChallenge(srcIP, srcPort);

	if (clientChallenge == -1 || static_cast<uint32>(clientChallenge) != expectedChallenge)
	{
		SendChallenge(srcIP, srcPort);
		return;
	}

	uint8 scratch[k_nMaxUdpPayload];
	bf_write write(scratch, sizeof(scratch));

	write.WriteLong(k_nSinglePacketHeader);
	write.WriteByte(k_S2A_PLAYER);

	const float now = GetServerUptime();
	const uint8 maxCount = static_cast<uint8>(std::min<size_t>(m_Players.size(), 255));
	write.WriteByte(maxCount);

	uint8 written = 0;
	for (uint8 i = 0; i < maxCount; ++i)
	{
		const auto& pl = m_Players[i];
		const size_t entrySize = 1 + std::strlen(pl.name) + 1 + 4 + 4;
		if (static_cast<size_t>(write.GetNumBytesWritten()) + entrySize > k_nMaxUdpPayload)
			break;

		write.WriteByte(i);
		write.WriteString(pl.name);
		write.WriteLong(pl.score);
		write.WriteFloat(MAX(0.0f, now - pl.connectTime));
		++written;
	}

	scratch[5] = written;

	if (write.IsOverflowed())
		return;

	std::vector<uint8> pkt(scratch, scratch + write.GetNumBytesWritten());
	QueuePacket(srcIP, srcPort, std::move(pkt));
}

void CGameServer::HandleA2SRules(const uint8* pBytes, int cbData, uint32 srcIP, uint16 srcPort)
{
	bf_read read(pBytes, cbData);
	read.Seek(5 * 8);

	if (read.GetNumBytesLeft() < 4)
	{
		SendChallenge(srcIP, srcPort);
		return;
	}

	int32 clientChallenge = read.ReadLong();
	uint32 expectedChallenge = ComputeChallenge(srcIP, srcPort);

	if (clientChallenge == -1 || static_cast<uint32>(clientChallenge) != expectedChallenge)
	{
		SendChallenge(srcIP, srcPort);
		return;
	}

	uint8 scratch[k_nMaxUdpPayload];
	bf_write write(scratch, sizeof(scratch));

	write.WriteLong(k_nSinglePacketHeader);
	write.WriteByte(k_S2A_RULES);

	uint16 count = static_cast<uint16>(std::min<size_t>(m_KeyValues.size(), 65535));
	write.WriteShort(static_cast<int16>(count));

	uint16 written = 0;
	for (const auto& kv : m_KeyValues)
	{
		if (written >= count)
			break;

		size_t entrySize = kv.first.size() + 1 + kv.second.size() + 1;
		if (static_cast<size_t>(write.GetNumBytesWritten()) + entrySize > k_nMaxUdpPayload)
			break;

		write.WriteString(kv.first.c_str());
		write.WriteString(kv.second.c_str());
		++written;
	}

	scratch[5] = static_cast<uint8>(written & 0xFF);
	scratch[6] = static_cast<uint8>((written >> 8) & 0xFF);

	if (write.IsOverflowed())
		return;

	std::vector<uint8> pkt(scratch, scratch + write.GetNumBytesWritten());
	QueuePacket(srcIP, srcPort, std::move(pkt));
}

int CGameServer::GetNextOutgoingPacket(void* pOut, int cbMaxOut, uint32* pNetAdr, uint16* pPort)
{
	if (!pOut || cbMaxOut <= 0)
		return 0;

	std::lock_guard<std::mutex> lock(m_Mutex);
	if (m_OutgoingPackets.empty())
		return 0;

	OutgoingPacket_t pkt = std::move(m_OutgoingPackets.front());
	m_OutgoingPackets.pop_front();

	if (static_cast<int>(pkt.data.size()) > cbMaxOut)
		return 0;

	std::memcpy(pOut, pkt.data.data(), pkt.data.size());

	if (pNetAdr)
		*pNetAdr = pkt.ip;
	if (pPort)
		*pPort = pkt.port;

	return static_cast<int>(pkt.data.size());
}

void CGameServer::SetProduct(const char* pszProduct)
{
	std::lock_guard<std::mutex> lock(m_Mutex);
	m_sProduct = pszProduct ? pszProduct : "";
}

void CGameServer::SetGameDescription(const char* pszGameDescription)
{
	std::lock_guard<std::mutex> lock(m_Mutex);
	m_sGameDescription = pszGameDescription ? pszGameDescription : "";
}

void CGameServer::SetModDir(const char* pszModDir)
{
	std::lock_guard<std::mutex> lock(m_Mutex);
	m_sModDir = pszModDir ? pszModDir : "";
}

void CGameServer::SetDedicatedServer(bool bDedicated)
{
	std::lock_guard<std::mutex> lock(m_Mutex);
	m_bDedicated = bDedicated;
}

void CGameServer::SetAppID(uint32 unAppID)
{
	std::lock_guard<std::mutex> lock(m_Mutex);
	m_unAppID = unAppID;
}

void CGameServer::SetGameVersion(const char* pszVersion)
{
	std::lock_guard<std::mutex> lock(m_Mutex);
	m_sVersion = pszVersion ? pszVersion : "";
}

void CGameServer::SetMaxPlayerCount(int cPlayersMax)
{
	std::lock_guard<std::mutex> lock(m_Mutex);
	m_nMaxPlayers = cPlayersMax;
}

void CGameServer::SetBotPlayerCount(int cBotplayers)
{
	std::lock_guard<std::mutex> lock(m_Mutex);
	m_nBotPlayers = cBotplayers;
}

void CGameServer::SetServerName(const char* pszServerName)
{
	std::lock_guard<std::mutex> lock(m_Mutex);
	m_sServerName = pszServerName ? pszServerName : "";
}

void CGameServer::SetMapName(const char* pszMapName)
{
	std::lock_guard<std::mutex> lock(m_Mutex);
	m_sMapName = pszMapName ? pszMapName : "";
}

void CGameServer::SetPasswordProtected(bool bPasswordProtected)
{
	std::lock_guard<std::mutex> lock(m_Mutex);
	m_bPasswordProtected = bPasswordProtected;
}

void CGameServer::SetSpectatorPort(uint16 unSpectatorPort)
{
	std::lock_guard<std::mutex> lock(m_Mutex);
	m_unSpectatorPort = unSpectatorPort;
}

void CGameServer::SetSpectatorServerName(const char* pszSpectatorServerName)
{
	std::lock_guard<std::mutex> lock(m_Mutex);
	m_sSpectatorServerName = pszSpectatorServerName ? pszSpectatorServerName : "";
}

void CGameServer::SetSecure(bool bSecure)
{
	std::lock_guard<std::mutex> lock(m_Mutex);
	m_bSecure = bSecure;
}

void CGameServer::ClearAllKeyValues()
{
	std::lock_guard<std::mutex> lock(m_Mutex);
	m_KeyValues.clear();
}

void CGameServer::SetKeyValue(const char* pKey, const char* pValue)
{
	if (!pKey || !*pKey)
		return;

	std::lock_guard<std::mutex> lock(m_Mutex);
	if (pValue)
		m_KeyValues[pKey] = pValue;
	else
		m_KeyValues.erase(pKey);
}

void CGameServer::SetGameTags(const char* pchGameTags)
{
	std::lock_guard<std::mutex> lock(m_Mutex);
	m_sGameTags = pchGameTags ? pchGameTags : "";
}

void CGameServer::SetGameData(const char* pchGameData)
{
	std::lock_guard<std::mutex> lock(m_Mutex);
	m_sGameData = pchGameData ? pchGameData : "";
}

void CGameServer::SetRegion(const char* pszRegion)
{
	std::lock_guard<std::mutex> lock(m_Mutex);
	m_sRegion = pszRegion ? pszRegion : "";
}
