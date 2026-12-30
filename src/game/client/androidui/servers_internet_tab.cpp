#include "cbase.h"
#include "servers_internet_tab.h"
#include <vgui/ILocalize.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

namespace AndroidUI
{
	CServersTabInternet::CServersTabInternet(vgui::Panel* parent)
		: BaseClass(parent, "ServersTabInternet", TAB_INTERNET)
	{
	}

	HServerListRequest CServersTabInternet::IssueServerListRequest(MatchMakingKeyValuePair_t** ppFilters, int nFilters)
	{
		return steamapicontext->SteamMatchmakingServers()->RequestInternetServerList(
			engine->GetAppID(), ppFilters, nFilters, this);
	}

	const wchar_t* CServersTabInternet::GetEmptyListMessage() const
	{
		return LocalizeOrFallback("#AndroidUI_SB_NoServers", L"No Internet servers responded.");
	}
}
