#include "cbase.h"
#include "drawer_servers.h"
#include "servers_internet_tab.h"
#include "servers_favorites_tab.h"
#include "servers_history_tab.h"
#include "servers_lan_tab.h"

#include <vgui/IScheme.h>
#include <vgui_controls/Label.h>
#include <vgui_controls/TextEntry.h>
#include <netadr.h>
#include <time.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

namespace AndroidUI
{
	CServersDrawerContent::CServersDrawerContent(Panel* parent)
		: BaseClass(parent, "ServersDrawerContent")
	{
		m_pTabInternet = new CTouchButton(this, "TabInternet", LocalizeOrFallback("#AndroidUI_SB_TabInternet", L"INTERNET"), "Page_Internet");
		m_pTabFavorites = new CTouchButton(this, "TabFavorites", LocalizeOrFallback("#AndroidUI_SB_TabFavorites", L"FAVORITES"), "Page_Favorites");
		m_pTabHistory = new CTouchButton(this, "TabHistory", LocalizeOrFallback("#AndroidUI_SB_TabHistory", L"HISTORY"), "Page_History");
		m_pTabLan = new CTouchButton(this, "TabLan", LocalizeOrFallback("#AndroidUI_SB_TabLan", L"LAN"), "Page_Lan");
		m_pTabDirect = new CTouchButton(this, "TabDirect", LocalizeOrFallback("#AndroidUI_SB_TabDirect", L"DIRECT IP"), "Page_Direct");

		CTouchButton* tabs[] = { m_pTabInternet, m_pTabFavorites, m_pTabHistory, m_pTabLan, m_pTabDirect };
		for (CTouchButton* t : tabs)
		{
			t->SetContentAlignment(Label::a_center);
		}

		m_pInternetPage = new CServersTabInternet(this);
		m_pFavoritesPage = new CServersTabFavorites(this);
		m_pHistoryPage = new CServersTabHistory(this);
		m_pLanPage = new CServersTabLan(this);

		m_pDirectPage = new CCommandForwardPanel(this, "DirectIpPage");
		m_pDirectDesc = new Label(m_pDirectPage, "DirectDesc", LocalizeOrFallback("#AndroidUI_SB_DirectDesc", L"Enter IP:Port to connect directly or add to Favorites:"));
		m_pDirectDesc->SetWrap(true);

		m_pIpInput = new TextEntry(m_pDirectPage, "QuickIpInput");
		m_pIpInput->SetEditable(true);
		m_pIpInput->SetEnabled(true);
		m_pIpInput->SetText("127.0.0.1:27015");

		m_pBtnDirectConnect = new CTouchButton(m_pDirectPage, "BtnConnect", LocalizeOrFallback("#AndroidUI_SB_DirectConnect", L"CONNECT TO SERVER"), "DirectConnect");
		m_pBtnDirectConnect->SetAccentColor(Color(85, 195, 120, 255));
		m_pBtnDirectConnect->SetContentAlignment(Label::a_center);

		m_pBtnDirectAddFav = new CTouchButton(m_pDirectPage, "BtnAddFav", LocalizeOrFallback("#AndroidUI_SB_DirectAddFav", L"ADD TO FAVORITES"), "DirectAddFav");
		m_pBtnDirectAddFav->SetContentAlignment(Label::a_center);

		SetActivePage(PAGE_INTERNET);
	}

	void CServersDrawerContent::OnDrawerOpened()
	{
		SetActivePage( m_ActivePage );
	}

	void CServersDrawerContent::ApplySchemeSettings( IScheme *pScheme )
	{
		BaseClass::ApplySchemeSettings( pScheme );

		HFont bodyFont = pScheme->GetFont( "Trebuchet18", true );
		if ( bodyFont == INVALID_FONT )
			bodyFont = pScheme->GetFont( "Default", true );

		m_pDirectDesc->SetFont( bodyFont );
		m_pDirectDesc->SetFgColor( Color( 205, 215, 230, 255 ) );

		m_pIpInput->SetFont( bodyFont );
		m_pIpInput->SetBgColor( Color( 12, 15, 22, 255 ) );
		m_pIpInput->SetFgColor( Color( 255, 255, 255, 255 ) );
	}

	void CServersDrawerContent::PerformLayout()
	{
		BaseClass::PerformLayout();

		int w, h;
		GetSize( w, h );

		int tabH = PropScale( 42 );
		int gap = PropScale( 6 );
		int tabW = ( w - gap * 4 ) / 5;

		m_pTabInternet->SetBounds( 0, 0, tabW, tabH );
		m_pTabFavorites->SetBounds( ( tabW + gap ) * 1, 0, tabW, tabH );
		m_pTabHistory->SetBounds( ( tabW + gap ) * 2, 0, tabW, tabH );
		m_pTabLan->SetBounds( ( tabW + gap ) * 3, 0, tabW, tabH );
		m_pTabDirect->SetBounds( ( tabW + gap ) * 4, 0, w - ( tabW + gap ) * 4, tabH );

		int pageY = tabH + PropScale( 12 );
		int pageH = max( 80, h - pageY );

		m_pInternetPage->SetBounds( 0, pageY, w, pageH );
		m_pFavoritesPage->SetBounds( 0, pageY, w, pageH );
		m_pHistoryPage->SetBounds( 0, pageY, w, pageH );
		m_pLanPage->SetBounds( 0, pageY, w, pageH );
		m_pDirectPage->SetBounds( 0, pageY, w, pageH );

		int curY = 0;
		m_pDirectDesc->SetBounds( 0, curY, w, PropScale( 40 ) );
		curY += PropScale( 48 );

		m_pIpInput->SetBounds( 0, curY, w, PropScale( 48 ) );
		curY += PropScale( 58 );

		int btnH = PropScale( 52 );
		m_pBtnDirectConnect->SetBounds( 0, curY, w, btnH );
		curY += btnH + PropScale( 12 );

		m_pBtnDirectAddFav->SetBounds( 0, curY, w, btnH );
	}

	void CServersDrawerContent::SetActivePage( ActiveServerPage_t page )
	{
		m_ActivePage = page;

		m_pInternetPage->SetVisible( page == PAGE_INTERNET );
		m_pFavoritesPage->SetVisible( page == PAGE_FAVORITES );
		m_pHistoryPage->SetVisible( page == PAGE_HISTORY );
		m_pLanPage->SetVisible( page == PAGE_LAN );
		m_pDirectPage->SetVisible( page == PAGE_DIRECT_IP );

		m_pTabInternet->SetActiveState( page == PAGE_INTERNET );
		m_pTabFavorites->SetActiveState( page == PAGE_FAVORITES );
		m_pTabHistory->SetActiveState( page == PAGE_HISTORY );
		m_pTabLan->SetActiveState( page == PAGE_LAN );
		m_pTabDirect->SetActiveState( page == PAGE_DIRECT_IP );

		if ( page == PAGE_INTERNET )  m_pInternetPage->OnTabShown();  else m_pInternetPage->OnTabHidden();
		if ( page == PAGE_FAVORITES ) m_pFavoritesPage->OnTabShown(); else m_pFavoritesPage->OnTabHidden();
		if ( page == PAGE_HISTORY )   m_pHistoryPage->OnTabShown();   else m_pHistoryPage->OnTabHidden();
		if ( page == PAGE_LAN )       m_pLanPage->OnTabShown();       else m_pLanPage->OnTabHidden();

		InvalidateLayout();
	}

	void CServersDrawerContent::OnCommand(const char* command)
	{
		if (!Q_stricmp(command, "Page_Internet")) { SetActivePage(PAGE_INTERNET); return; }
		if (!Q_stricmp(command, "Page_Favorites")) { SetActivePage(PAGE_FAVORITES); return; }
		if (!Q_stricmp(command, "Page_History")) { SetActivePage(PAGE_HISTORY); return; }
		if (!Q_stricmp(command, "Page_Lan")) { SetActivePage(PAGE_LAN); return; }
		if (!Q_stricmp(command, "Page_Direct")) { SetActivePage(PAGE_DIRECT_IP); return; }

		if (!Q_stricmp(command, "DirectConnect"))
		{
			char szIp[128];
			m_pIpInput->GetText(szIp, sizeof(szIp));
			if (szIp[0] != '\0')
			{
				char cmd[160];
				Q_snprintf(cmd, sizeof(cmd), "connect %s\n", szIp);
				engine->ClientCmd_Unrestricted(cmd);
			}
			return;
		}

		if (!Q_stricmp(command, "DirectAddFav"))
		{
			char szIp[128];
			m_pIpInput->GetText(szIp, sizeof(szIp));
			netadr_t adr;
			adr.SetFromString(szIp, true);
			if (!adr.GetPort())
				adr.SetPort(27015);

			if (adr.IsValid() && steamapicontext && steamapicontext->SteamMatchmaking())
			{
				steamapicontext->SteamMatchmaking()->AddFavoriteGame(
					engine->GetAppID(),
					adr.GetIPHostByteOrder(),
					adr.GetPort(),
					adr.GetPort(),
					k_unFavoriteFlagFavorite,
					(uint32)time(nullptr)
				);
				SetActivePage(PAGE_FAVORITES);
				m_pFavoritesPage->StartRefresh();
			}
			return;
		}
		BaseClass::OnCommand(command);
	}
}