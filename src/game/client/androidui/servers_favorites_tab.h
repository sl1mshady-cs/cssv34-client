#ifndef SERVERS_TAB_FAVORITES_H
#define SERVERS_TAB_FAVORITES_H
#ifdef _WIN32
#pragma once
#endif

#include "servers_base_tab.h"

namespace AndroidUI
{
	class CServersTabFavorites : public CServersBaseTab
	{
		DECLARE_CLASS_SIMPLE( CServersTabFavorites, CServersBaseTab );

	public:
		CServersTabFavorites( vgui::Panel *parent );

	protected:
		HServerListRequest IssueServerListRequest( MatchMakingKeyValuePair_t **ppFilters, int nFilters ) override;
		const wchar_t *GetEmptyListMessage() const override;
		bool HasCustomActionButton() const override { return true; }
		const wchar_t *GetCustomActionLabel() const override { return L"REMOVE"; }
		void OnCustomActionPressed() override;
	};
}

#endif // SERVERS_TAB_FAVORITES_H
