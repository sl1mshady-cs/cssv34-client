#ifndef SERVERS_TAB_INTERNET_H
#define SERVERS_TAB_INTERNET_H
#ifdef _WIN32
#pragma once
#endif

#include "servers_base_tab.h"

namespace AndroidUI
{
	class CServersTabInternet : public CServersBaseTab
	{
		DECLARE_CLASS_SIMPLE( CServersTabInternet, CServersBaseTab );

	public:
		CServersTabInternet( vgui::Panel *parent );

	protected:
		HServerListRequest IssueServerListRequest( MatchMakingKeyValuePair_t **ppFilters, int nFilters ) override;
		const wchar_t *GetEmptyListMessage() const override;
	};
}

#endif // SERVERS_TAB_INTERNET_H
