#include "cbase.h"
#include "servers_favorites_tab.h"
#include <vgui/ILocalize.h>
#include <vgui_controls/ListPanel.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

namespace AndroidUI
{
	CServersTabFavorites::CServersTabFavorites(vgui::Panel* parent)
		: BaseClass(parent, "ServersTabFavorites", TAB_FAVORITES)
	{
	}

	HServerListRequest CServersTabFavorites::IssueServerListRequest(MatchMakingKeyValuePair_t** ppFilters, int nFilters)
	{
		return steamapicontext->SteamMatchmakingServers()->RequestFavoritesServerList(
			engine->GetAppID(), ppFilters, nFilters, this);
	}

	const wchar_t* CServersTabFavorites::GetEmptyListMessage() const
	{
		return LocalizeOrFallback("#AndroidUI_SB_NoFavServers", L"No favorite servers saved.");
	}

	void CServersTabFavorites::OnCustomActionPressed()
	{
		gameserveritem_t* pServer = GetSelectedServer();
		if (!pServer || !steamapicontext || !steamapicontext->SteamMatchmaking())
			return;

		steamapicontext->SteamMatchmaking()->RemoveFavoriteGame(
			pServer->m_nAppID,
			pServer->m_NetAdr.GetIP(),
			pServer->m_NetAdr.GetConnectionPort(),
			pServer->m_NetAdr.GetQueryPort(),
			k_unFavoriteFlagFavorite
		);

		StartRefresh();
	}
}
