#ifndef DRAWER_SERVERS_H
#define DRAWER_SERVERS_H
#ifdef _WIN32
#pragma once
#endif

#include "androidui_controls.h"

namespace vgui
{
	class TextEntry;
	class Label;
}

namespace AndroidUI
{
	class CServersBaseTab;

	class CServersDrawerContent : public CDrawerContentBase
	{
		DECLARE_CLASS_SIMPLE( CServersDrawerContent, CDrawerContentBase );

	public:
		CServersDrawerContent( vgui::Panel *parent );

		void OnDrawerOpened() override;

		void ApplySchemeSettings( vgui::IScheme *pScheme ) override;
		void PerformLayout() override;
		void OnCommand( const char *command ) override;

	private:
		enum ActiveServerPage_t
		{
			PAGE_INTERNET = 0,
			PAGE_FAVORITES,
			PAGE_HISTORY,
			PAGE_LAN,
			PAGE_DIRECT_IP
		};

		void SetActivePage( ActiveServerPage_t page );

		CTouchButton *m_pTabInternet = nullptr;
		CTouchButton *m_pTabFavorites = nullptr;
		CTouchButton *m_pTabHistory = nullptr;
		CTouchButton *m_pTabLan = nullptr;
		CTouchButton *m_pTabDirect = nullptr;

		CServersBaseTab *m_pInternetPage = nullptr;
		CServersBaseTab *m_pFavoritesPage = nullptr;
		CServersBaseTab *m_pHistoryPage = nullptr;
		CServersBaseTab *m_pLanPage = nullptr;

		CCommandForwardPanel *m_pDirectPage = nullptr;
		vgui::Label *m_pDirectDesc = nullptr;
		vgui::TextEntry *m_pIpInput = nullptr;
		CTouchButton *m_pBtnDirectConnect = nullptr;
		CTouchButton *m_pBtnDirectAddFav = nullptr;

		ActiveServerPage_t m_ActivePage = PAGE_INTERNET;
	};
}

#endif // DRAWER_SERVERS_H
