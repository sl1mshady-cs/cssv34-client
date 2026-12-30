#include "cbase.h"
#include "servers_lan_tab.h"
#include <vgui/ILocalize.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

namespace AndroidUI
{
	CServersTabLan::CServersTabLan(vgui::Panel* parent)
		: BaseClass(parent, "ServersTabLan", TAB_LAN)
	{
	}

	void CServersTabLan::OnTabShown()
	{
		BaseClass::OnTabShown();
		if (!IsRefreshing())
		{
			StartRefresh();
		}
	}

	HServerListRequest CServersTabLan::IssueServerListRequest(MatchMakingKeyValuePair_t** ppFilters, int nFilters)
	{
		return steamapicontext->SteamMatchmakingServers()->RequestLANServerList(
			engine->GetAppID(), this);
	}

	const wchar_t* CServersTabLan::GetEmptyListMessage() const
	{
		return LocalizeOrFallback("#AndroidUI_SB_NoLanServers", L"No LAN servers found on local network.");
	}
}
