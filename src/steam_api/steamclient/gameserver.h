#pragma once
#include "revCommon.h"
#include "steam/steamclientpublic.h"

#include <string>
#include <vector>
#include <deque>
#include <map>
#include <mutex>
#include <chrono>

class CGameServer
{
public:
	CGameServer();

	void Start();
	void Stop();

	void PlayerConnected(CSteamID id);
	void PlayerDisconnected(CSteamID id);
	void UpdatePlayerInfo(CSteamID id, const char* name, int score);

	bool HandleIncomingPacket(const void* pData, int cbData, uint32 srcIP, uint16 srcPort);
	int GetNextOutgoingPacket(void* pOut, int cbMaxOut, uint32* pNetAdr, uint16* pPort);

	// Настройки сервера (аналог ISteamGameServer)
	void SetProduct(const char* pszProduct);
	void SetGameDescription(const char* pszGameDescription);
	void SetModDir(const char* pszModDir);
	void SetDedicatedServer(bool bDedicated);
	void SetAppID(uint32 unAppID);
	void SetGameVersion(const char* pszVersion);
	void SetBotPlayerCount(int cBotplayers);
	void SetMaxPlayerCount(int cPlayersMax);
	void SetServerName(const char* pszServerName);
	void SetMapName(const char* pszMapName);
	void SetPasswordProtected(bool bPasswordProtected);
	void SetSpectatorPort(uint16 unSpectatorPort);
	void SetSpectatorServerName(const char* pszSpectatorServerName);
	void SetSecure(bool bSecure);

	void ClearAllKeyValues();
	void SetKeyValue(const char* pKey, const char* pValue);

	void SetGameTags(const char* pchGameTags);
	void SetGameData(const char* pchGameData);
	void SetRegion(const char* pszRegion);

private:
	struct ServerPlayer_t
	{
		CSteamID id;
		char name[256];
		int score;
		float connectTime; // Время подключения в секундах от старта сервера
	};

	struct OutgoingPacket_t
	{
		uint32 ip;
		uint16 port;
		std::vector<uint8> data;
	};

	float GetServerUptime() const;
	uint32 ComputeChallenge(uint32 srcIP, uint16 srcPort) const;
	void QueuePacket(uint32 dstIP, uint16 dstPort, std::vector<uint8>&& payload);

	void HandleA2SInfo(const uint8* pBytes, int cbData, uint32 srcIP, uint16 srcPort);
	void HandleA2SPlayer(const uint8* pBytes, int cbData, uint32 srcIP, uint16 srcPort);
	void HandleA2SRules(const uint8* pBytes, int cbData, uint32 srcIP, uint16 srcPort);
	void SendChallenge(uint32 srcIP, uint16 srcPort);

private:
	mutable std::mutex m_Mutex;

	std::vector<ServerPlayer_t> m_Players;
	std::deque<OutgoingPacket_t> m_OutgoingPackets;
	std::map<std::string, std::string> m_KeyValues;

	bool m_bServerRunning = false;
	bool m_bDedicated = true;
	bool m_bPasswordProtected = false;
	bool m_bSecure = false;

	uint32 m_unAppID = 240; // Counter-Strike: Source
	uint16 m_unGamePort = 27015;
	uint16 m_unSpectatorPort = 0;

	int m_nMaxPlayers = 32;
	int m_nBotPlayers = 0;

	std::string m_sProduct = "cstrike";
	std::string m_sModDir = "cstrike";
	std::string m_sGameDescription = "Counter-Strike: Source";
	std::string m_sVersion = "1.0.0.34";
	std::string m_sServerName = "Counter-Strike: Source Server";
	std::string m_sMapName = "de_dust2";
	std::string m_sSpectatorServerName;
	std::string m_sGameTags;
	std::string m_sGameData;
	std::string m_sRegion = "255";

	uint32 m_unChallengeSecret = 0x52455645; // "REVE"
	std::chrono::steady_clock::time_point m_StartTime;
};

extern CGameServer server;
