#include "cbase.h"
#include "servers_history_tab.h"
#include <vgui/ILocalize.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

namespace AndroidUI
{
	CServersTabHistory::CServersTabHistory(vgui::Panel* parent)
		: BaseClass(parent, "ServersTabHistory", TAB_HISTORY)
	{
	}

	HServerListRequest CServersTabHistory::IssueServerListRequest(MatchMakingKeyValuePair_t** ppFilters, int nFilters)
	{
		return steamapicontext->SteamMatchmakingServers()->RequestHistoryServerList(
			engine->GetAppID(), ppFilters, nFilters, this);
	}

	const wchar_t* CServersTabHistory::GetEmptyListMessage() const
	{
		return LocalizeOrFallback("#AndroidUI_SB_NoHistoryServers", L"No recently played servers.");
	}

	void CServersTabHistory::OnCustomActionPressed()
	{
		gameserveritem_t* pServer = GetSelectedServer();
		if (!pServer || !steamapicontext || !steamapicontext->SteamMatchmaking())
			return;

		steamapicontext->SteamMatchmaking()->RemoveFavoriteGame(
			pServer->m_nAppID,
			pServer->m_NetAdr.GetIP(),
			pServer->m_NetAdr.GetConnectionPort(),
			pServer->m_NetAdr.GetQueryPort(),
			k_unFavoriteFlagHistory
		);

		StartRefresh();
	}
}
