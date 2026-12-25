#include "steamnet.h"

#ifdef REVEMU_ENABLE_EOS
#include "networking/eos_puid_mapper.h"
#include "networking/eos_avatar.h"
#include "networking/eos_networking.h"
#include "networking/eos_packet_handler.h"
#endif

#include <cstring>
#include <algorithm>
#include <tier1/convar.h>

#ifdef REVEMU_ENABLE_EOS
ConVar rev_debug_steamnet("rev_debug_steamnet", "1", 0, "Debug SteamNetworking");

const char* SendResultToString(ESendResult res)
{
	switch (res)
	{
	case ESendResult::Sent:                return "Sent";
	case ESendResult::SendNotInitialized:  return "Not initialized";
	case ESendResult::SendNotLoggedIn:     return "Not logged in";
	case ESendResult::SendOffline:         return "Offline";
	case ESendResult::TooLarge:            return "Too large";
	}
	return "Unknown"; // safety net for out-of-range values
}

bool CSteamNet::SendP2PPacket(CSteamID steamIDRemote, const void* pubData, uint32 cubData, EP2PSend eP2PSendType, int nChannel)
{
	if (!pubData || cubData == 0)
		return false;

	const char* puid = g_PUIDMapper.GetPUID(steamIDRemote.ConvertToUint64());
	if (!puid || !puid[0])
		return false;

	ESendResult res = eosnet.SendP2PPacket(puid, (const char*)pubData, (int)cubData, CHANNNEL_STEAMNET);

	if (rev_debug_steamnet.GetBool())
	{
		Msg("SteamNet -> %s (%s): size %i, result=%s\n", steamIDRemote.Render(), puid, cubData, SendResultToString(res));
	}

	return res == ESendResult::Sent;
}

bool CSteamNet::ReadP2PPacket(void* pubDest, uint32 cubDest, uint32* pcubMsgSize, CSteamID* psteamIDRemote, int nChannel)
{
	static thread_local char dat[96000];
	int len = sizeof(dat);

	char from[256];
	int fromLen = sizeof(from);
	EReceiveResult res = eosnet.ReceiveP2PPacket(dat, &len, from, fromLen, CHANNNEL_STEAMNET);

	if (res == EReceiveResult::Success)
	{
		if (pcubMsgSize)
			*pcubMsgSize = (uint32)len;

		if (pubDest && cubDest > 0 && len > 0)
		{
			uint32 copyBytes = std::min<uint32>((uint32)len, cubDest);
			memcpy(pubDest, dat, copyBytes);
		}

		if (psteamIDRemote)
			*psteamIDRemote = g_PUIDMapper.GetSteamID(from);

		if (rev_debug_steamnet.GetBool())
		{
			Msg("SteamNet <- %s (%s): size %i\n", psteamIDRemote->Render(), from, len);
		}

		return true;
	}

	return false;
}
#else
bool CSteamNet::SendP2PPacket(CSteamID steamIDRemote, const void* pubData, uint32 cubData, EP2PSend eP2PSendType, int nChannel)
{
	return false;
}

bool CSteamNet::ReadP2PPacket(void* pubDest, uint32 cubDest, uint32* pcubMsgSize, CSteamID* psteamIDRemote, int nChannel)
{
	return false;
}
#endif