#ifndef SERVERS_TAB_LAN_H
#define SERVERS_TAB_LAN_H
#ifdef _WIN32
#pragma once
#endif

#include "servers_base_tab.h"

namespace AndroidUI
{
	class CServersTabLan : public CServersBaseTab
	{
		DECLARE_CLASS_SIMPLE( CServersTabLan, CServersBaseTab );

	public:
		CServersTabLan( vgui::Panel *parent );

		void OnTabShown() override;

	protected:
		HServerListRequest IssueServerListRequest( MatchMakingKeyValuePair_t **ppFilters, int nFilters ) override;
		const wchar_t *GetEmptyListMessage() const override;
	};
}

#endif // SERVERS_TAB_LAN_H
