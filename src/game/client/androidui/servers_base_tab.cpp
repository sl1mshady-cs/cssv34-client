#include "cbase.h"
#include "servers_base_tab.h"

#include <vgui/ISurface.h>
#include <vgui/IScheme.h>
#include <vgui/ILocalize.h>
#include <vgui/IVGui.h>
#include <vgui_controls/ListPanel.h>
#include <vgui_controls/TextEntry.h>
#include <KeyValues.h>
#include <time.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

namespace
{
	enum
	{
		COL_PASS = 0,
		COL_VAC,
		COL_NAME,
		COL_PLAYERS,
		COL_BOTS,
		COL_MAP,
		COL_PING
	};

	int __cdecl SortByPing(ListPanel* pPanel, const ListPanelItem& item1, const ListPanelItem& item2)
	{
		int p1 = item1.kv->GetInt("Ping", 9999);
		int p2 = item2.kv->GetInt("Ping", 9999);
		return p1 - p2;
	}

	int __cdecl SortByPlayers(ListPanel* pPanel, const ListPanelItem& item1, const ListPanelItem& item2)
	{
		int c1 = item1.kv->GetInt("PlayerCount", 0);
		int c2 = item2.kv->GetInt("PlayerCount", 0);
		return c2 - c1;
	}

	int __cdecl SortByName(ListPanel* pPanel, const ListPanelItem& item1, const ListPanelItem& item2)
	{
		return Q_stricmp(item1.kv->GetString("Name", ""), item2.kv->GetString("Name", ""));
	}

	int __cdecl SortByMap(ListPanel* pPanel, const ListPanelItem& item1, const ListPanelItem& item2)
	{
		return Q_stricmp(item1.kv->GetString("Map", ""), item2.kv->GetString("Map", ""));
	}

	int __cdecl SortPlayerByScore(ListPanel* pPanel, const ListPanelItem& p1, const ListPanelItem& p2)
	{
		int s1 = p1.kv->GetInt("Score", 0);
		int s2 = p2.kv->GetInt("Score", 0);
		return s2 - s1;
	}

	class CModalOverlayPanel : public vgui::EditablePanel
	{
		DECLARE_CLASS_SIMPLE(CModalOverlayPanel, vgui::EditablePanel);

	public:
		CModalOverlayPanel(Panel* parent, const char* name) : BaseClass(parent, name)
		{
			SetPaintBackgroundEnabled(true);
			SetPaintBorderEnabled(false);
			SetMouseInputEnabled(true);
			SetKeyBoardInputEnabled(true);
		}

		void PaintBackground() override
		{
			int w, h;
			GetSize(w, h);

			surface()->DrawSetColor(16, 20, 28, 252);
			surface()->DrawFilledRect(0, 0, w, h);

			surface()->DrawSetColor(80, 155, 255, 220);
			surface()->DrawOutlinedRect(0, 0, w, h);
		}

		void OnCommand(const char* command) override
		{
			if (GetParent())
			{
				GetParent()->OnCommand(command);
				return;
			}
			BaseClass::OnCommand(command);
		}
	};
}

namespace AndroidUI
{
	CServersBaseTab::CServersBaseTab(Panel* parent, const char* panelName, EServerTabType tabType)
		: BaseClass(parent, panelName), m_TabType(tabType)
	{
		SetDefLessFunc(m_mapServers);
		SetDefLessFunc(m_mapServerIP);
		SetProportional(true);
		m_szMapFilter[0] = '\0';

		m_pBtnToggleFilters = new CTouchButton(this, "BtnToggleFilters", LocalizeOrFallback("#AndroidUI_SB_Filter", L"FILTERS"), "ToggleFilters");
		m_pBtnToggleFilters->SetContentAlignment(Label::a_center);

		m_pFilterBar = new CCommandForwardPanel(this, "FilterBar");
		m_pFilterBar->SetVisible(false);

		m_pMapFilter = new TextEntry(m_pFilterBar, "MapFilter");
		m_pMapFilter->SetEditable(true);
		m_pMapFilter->SetEnabled(true);
		m_pMapFilter->SendNewLine(true);

		m_pBtnNoEmpty = new CTouchButton(m_pFilterBar, "BtnNoEmpty", LocalizeOrFallback("#AndroidUI_SB_NotEmpty", L"NOT EMPTY"), "FilterNoEmpty");
		m_pBtnNoFull = new CTouchButton(m_pFilterBar, "BtnNoFull", LocalizeOrFallback("#AndroidUI_SB_NotFull", L"NOT FULL"), "FilterNoFull");
		m_pBtnNoPass = new CTouchButton(m_pFilterBar, "BtnNoPass", LocalizeOrFallback("#AndroidUI_SB_NoPass", L"NO PASS"), "FilterNoPass");
		m_pBtnVacOnly = new CTouchButton(m_pFilterBar, "BtnVacOnly", LocalizeOrFallback("#AndroidUI_SB_VacOnly", L"VAC ONLY"), "FilterVacOnly");

		m_pBtnNoEmpty->SetContentAlignment(Label::a_center);
		m_pBtnNoFull->SetContentAlignment(Label::a_center);
		m_pBtnNoPass->SetContentAlignment(Label::a_center);
		m_pBtnVacOnly->SetContentAlignment(Label::a_center);

		m_pGameList = new ListPanel(this, "GameList");
		m_pGameList->AddActionSignalTarget(this);
		m_pGameList->SetMultiselectEnabled(false);

		m_pGameList->AddColumnHeader(COL_PASS, "Pass", "#AndroidUI_SB_ColPass", PropScale(36), ListPanel::COLUMN_FIXEDSIZE);
		m_pGameList->AddColumnHeader(COL_VAC, "Vac", "#AndroidUI_SB_ColVac", PropScale(42), ListPanel::COLUMN_FIXEDSIZE);
		m_pGameList->AddColumnHeader(COL_NAME, "Name", "#AndroidUI_SB_ColServers", PropScale(240), ListPanel::COLUMN_RESIZEWITHWINDOW);
		m_pGameList->AddColumnHeader(COL_PLAYERS, "Players", "#AndroidUI_SB_ColPlayers", PropScale(82), ListPanel::COLUMN_FIXEDSIZE);
		m_pGameList->AddColumnHeader(COL_BOTS, "Bots", "#AndroidUI_SB_ColBots", PropScale(54), ListPanel::COLUMN_FIXEDSIZE);
		m_pGameList->AddColumnHeader(COL_MAP, "Map", "#AndroidUI_SB_ColMap", PropScale(110));
		m_pGameList->AddColumnHeader(COL_PING, "Ping", "#AndroidUI_SB_ColPing", PropScale(62), ListPanel::COLUMN_FIXEDSIZE);

		m_pGameList->SetSortFunc(COL_NAME, SortByName);
		m_pGameList->SetSortFunc(COL_PLAYERS, SortByPlayers);
		m_pGameList->SetSortFunc(COL_MAP, SortByMap);
		m_pGameList->SetSortFunc(COL_PING, SortByPing);
		m_pGameList->SetSortColumn(COL_PING);

		m_pStatusLabel = new Label(this, "StatusLabel", LocalizeOrFallback("#AndroidUI_SB_Ready", L"Ready."));

		m_pBtnConnect = new CTouchButton(this, "BtnConnect", LocalizeOrFallback("#AndroidUI_SB_Connect", L"CONNECT"), "ConnectSelected");
		m_pBtnRefresh = new CTouchButton(this, "BtnRefresh", LocalizeOrFallback("#AndroidUI_SB_Refresh", L"REFRESH"), "RefreshList");
		m_pBtnInfo = new CTouchButton(this, "BtnInfo", LocalizeOrFallback("#AndroidUI_SB_Info", L"INFO"), "ViewServerInfo");
		m_pBtnFavorite = new CTouchButton(this, "BtnFav", LocalizeOrFallback("#AndroidUI_SB_AddFav", L"+ FAV"), "AddToFavorites");
		m_pBtnCustom = new CTouchButton(this, "BtnCustom", L"", "CustomAction");

		m_pBtnConnect->SetAccentColor(Color(85, 195, 120, 255));
		m_pBtnConnect->SetContentAlignment(Label::a_center);
		m_pBtnRefresh->SetContentAlignment(Label::a_center);
		m_pBtnInfo->SetContentAlignment(Label::a_center);
		m_pBtnFavorite->SetContentAlignment(Label::a_center);
		m_pBtnCustom->SetContentAlignment(Label::a_center);

		m_pBtnConnect->SetEnabled(false);
		m_pBtnInfo->SetEnabled(false);
		m_pBtnFavorite->SetEnabled(false);
		m_pBtnCustom->SetVisible(false);

		m_pModalOverlay = new CModalOverlayPanel(this, "ServerModalOverlay");
		m_pModalOverlay->SetVisible(false);

		m_pModalTitle = new Label(m_pModalOverlay, "ModalTitle", L"");
		m_pModalInfoLabel = new Label(m_pModalOverlay, "ModalInfoLabel", L"");
		m_pModalInfoLabel->SetWrap(true);

		m_pModalPlayerList = new ListPanel(m_pModalOverlay, "ModalPlayerList");
		m_pModalPlayerList->SetMultiselectEnabled(false);
		m_pModalPlayerList->AddColumnHeader(0, "PlayerName", "#AndroidUI_SB_ColPlayerName", PropScale(220), ListPanel::COLUMN_RESIZEWITHWINDOW);
		m_pModalPlayerList->AddColumnHeader(1, "Score", "#AndroidUI_SB_ColScore", PropScale(80), ListPanel::COLUMN_FIXEDSIZE);
		m_pModalPlayerList->AddColumnHeader(2, "Time", "#AndroidUI_SB_ColTime", PropScale(100), ListPanel::COLUMN_FIXEDSIZE);
		m_pModalPlayerList->SetSortFunc(1, SortPlayerByScore);
		m_pModalPlayerList->SetSortColumn(1);

		m_pModalInput = new TextEntry(m_pModalOverlay, "ModalInput");
		m_pModalInput->SetEditable(true);
		m_pModalInput->SetEnabled(true);
		m_pModalInput->SendNewLine(true);

		m_pModalOkBtn = new CTouchButton(m_pModalOverlay, "ModalOkBtn", LocalizeOrFallback("#AndroidUI_SB_JoinGame", L"JOIN"), "ModalConfirm");
		m_pModalOkBtn->SetAccentColor(Color(85, 195, 120, 255));
		m_pModalOkBtn->SetContentAlignment(Label::a_center);

		m_pModalCancelBtn = new CTouchButton(m_pModalOverlay, "ModalCancelBtn", LocalizeOrFallback("#AndroidUI_Back", L"BACK"), "ModalCancel");
		m_pModalCancelBtn->SetAccentColor(Color(215, 75, 75, 255));
		m_pModalCancelBtn->SetContentAlignment(Label::a_center);

		ivgui()->AddTickSignal(GetVPanel(), 250);
	}

	CServersBaseTab::~CServersBaseTab()
	{
		ivgui()->RemoveTickSignal(GetVPanel());
		StopRefresh();
		ClearServerList();
	}

	void CServersBaseTab::OnTabShown()
	{
		m_pBtnCustom->SetVisible(HasCustomActionButton());
		if (HasCustomActionButton())
		{
			m_pBtnCustom->SetText(GetCustomActionLabel());
		}
		InvalidateLayout();

		if (m_mapServers.Count() == 0 && !IsRefreshing())
		{
			StartRefresh();
		}
	}

	void CServersBaseTab::OnTabHidden()
	{
		CloseModals();
	}

	void CServersBaseTab::ApplySchemeSettings(IScheme* pScheme)
	{
		BaseClass::ApplySchemeSettings(pScheme);

		HFont fSmall = pScheme->GetFont("Trebuchet18", true);
		if (fSmall == INVALID_FONT)
			fSmall = pScheme->GetFont("Default", true);

		HFont fTitle = pScheme->GetFont("Trebuchet24", true);

		m_pGameList->SetFont(fSmall);
		m_pGameList->SetBgColor(Color(12, 15, 22, 240));
		m_pGameList->SetFgColor(Color(235, 240, 248, 255));

		m_pStatusLabel->SetFont(fSmall);
		m_pStatusLabel->SetFgColor(Color(145, 185, 240, 255));

		m_pMapFilter->SetFont(fSmall);
		m_pMapFilter->SetBgColor(Color(12, 15, 22, 255));
		m_pMapFilter->SetFgColor(Color(255, 255, 255, 255));

		m_pModalTitle->SetFont(fTitle);
		m_pModalTitle->SetFgColor(Color(255, 255, 255, 255));

		m_pModalInfoLabel->SetFont(fSmall);
		m_pModalInfoLabel->SetFgColor(Color(170, 205, 255, 255));

		m_pModalPlayerList->SetFont(fSmall);
		m_pModalPlayerList->SetBgColor(Color(11, 14, 20, 255));
		m_pModalPlayerList->SetFgColor(Color(235, 240, 248, 255));

		m_pModalInput->SetFont(fSmall);
		m_pModalInput->SetBgColor(Color(10, 13, 19, 255));
		m_pModalInput->SetFgColor(Color(255, 255, 255, 255));
	}

	void CServersBaseTab::PerformLayout()
	{
		BaseClass::PerformLayout();

		int w, h;
		GetSize(w, h);

		int gap = PropScale(8);
		int topBarH = PropScale(38);
		int bottomBtnH = PropScale(48);

		int filterToggleW = PropScale(150);
		m_pBtnToggleFilters->SetBounds(0, 0, filterToggleW, topBarH);
		m_pStatusLabel->SetBounds(filterToggleW + gap, 0, max(60, w - filterToggleW - gap), topBarH);

		int curY = topBarH + gap;

		if (m_bFiltersVisible)
		{
			int fRowH = PropScale(38);
			int filterH = fRowH * 2 + PropScale(6);
			m_pFilterBar->SetVisible(true);
			m_pFilterBar->SetBounds(0, curY, w, filterH);

			m_pMapFilter->SetBounds(0, 0, w, fRowH);

			int fGap = PropScale(6);
			int fBtnW = (w - fGap * 3) / 4;
			int fRow2Y = fRowH + PropScale(6);
			m_pBtnNoEmpty->SetBounds(0, fRow2Y, fBtnW, fRowH);
			m_pBtnNoFull->SetBounds(fBtnW + fGap, fRow2Y, fBtnW, fRowH);
			m_pBtnNoPass->SetBounds((fBtnW + fGap) * 2, fRow2Y, fBtnW, fRowH);
			m_pBtnVacOnly->SetBounds((fBtnW + fGap) * 3, fRow2Y, w - (fBtnW + fGap) * 3, fRowH);

			curY += filterH + gap;
		}
		else
		{
			m_pFilterBar->SetVisible(false);
		}

		int bottomY = h - bottomBtnH;
		int btnCount = HasCustomActionButton() ? 5 : 4;
		int bGap = PropScale(6);
		int bW = (w - bGap * (btnCount - 1)) / btnCount;

		m_pBtnConnect->SetBounds(0, bottomY, bW, bottomBtnH);
		m_pBtnRefresh->SetBounds(bW + bGap, bottomY, bW, bottomBtnH);
		m_pBtnInfo->SetBounds((bW + bGap) * 2, bottomY, bW, bottomBtnH);
		m_pBtnFavorite->SetBounds((bW + bGap) * 3, bottomY, bW, bottomBtnH);
		if (HasCustomActionButton())
		{
			m_pBtnCustom->SetVisible(true);
			m_pBtnCustom->SetBounds((bW + bGap) * 4, bottomY, w - (bW + bGap) * 4, bottomBtnH);
		}

		int listH = max(PropScale(80), bottomY - gap - curY);
		m_pGameList->SetBounds(0, curY, w, listH);

		if (m_pModalOverlay->IsVisible())
		{
			m_pModalOverlay->SetBounds(0, 0, w, h);
			m_pModalOverlay->MoveToFront();

			int mPad = PropScale(16);
			int mBtnH = PropScale(48);
			m_pModalTitle->SetBounds(mPad, mPad, w - mPad * 2, PropScale(32));

			int mBottomY = h - mPad - mBtnH;
			int halfW = (w - mPad * 2 - gap) / 2;
			m_pModalOkBtn->SetBounds(mPad, mBottomY, halfW, mBtnH);
			m_pModalCancelBtn->SetBounds(mPad + halfW + gap, mBottomY, halfW, mBtnH);

			int bodyY = mPad + PropScale(40);
			if (m_bModalIsPassword)
			{
				m_pModalPlayerList->SetVisible(false);
				m_pModalInput->SetVisible(true);

				m_pModalInfoLabel->SetBounds(mPad, bodyY, w - mPad * 2, PropScale(54));
				m_pModalInput->SetBounds(mPad, bodyY + PropScale(62), w - mPad * 2, PropScale(48));
			}
			else
			{
				m_pModalInput->SetVisible(false);
				m_pModalPlayerList->SetVisible(true);

				int infoH = PropScale(46);
				m_pModalInfoLabel->SetBounds(mPad, bodyY, w - mPad * 2, infoH);

				int listY = bodyY + infoH + PropScale(8);
				m_pModalPlayerList->SetBounds(mPad, listY, w - mPad * 2, max(60, mBottomY - gap - listY));
			}
		}
	}

	void CServersBaseTab::OnTick()
	{
		BaseClass::OnTick();

		bool bRefreshing = IsRefreshing();
		m_pBtnRefresh->SetText(bRefreshing
			? LocalizeOrFallback("#AndroidUI_SB_StopRefresh", L"STOP")
			: LocalizeOrFallback("#AndroidUI_SB_Refresh", L"REFRESH"));
	}

	void CServersBaseTab::OnItemSelected()
	{
		bool bHasSel = (GetSelectedServerIndex() != -1);
		m_pBtnConnect->SetEnabled(bHasSel);
		m_pBtnInfo->SetEnabled(bHasSel);
		m_pBtnFavorite->SetEnabled(bHasSel);
	}

	void CServersBaseTab::OnTextNewLine()
	{
		if (m_pModalOverlay->IsVisible() && m_bModalIsPassword)
		{
			OnCommand("ModalConfirm");
			return;
		}

		m_pMapFilter->GetText(m_szMapFilter, sizeof(m_szMapFilter));
		Q_strlower(m_szMapFilter);
		ApplyFiltersToList();
	}

	void CServersBaseTab::OnCommand(const char* command)
	{
		if (!Q_stricmp(command, "ToggleFilters"))
		{
			m_bFiltersVisible = !m_bFiltersVisible;
			m_pBtnToggleFilters->SetActiveState(m_bFiltersVisible);
			if (!m_bFiltersVisible)
			{
				m_pMapFilter->GetText(m_szMapFilter, sizeof(m_szMapFilter));
				Q_strlower(m_szMapFilter);
				ApplyFiltersToList();
			}
			InvalidateLayout();
			return;
		}
		if (!Q_stricmp(command, "FilterNoEmpty"))
		{
			m_bNoEmpty = !m_bNoEmpty;
			m_pBtnNoEmpty->SetActiveState(m_bNoEmpty);
			ApplyFiltersToList();
			return;
		}
		if (!Q_stricmp(command, "FilterNoFull"))
		{
			m_bNoFull = !m_bNoFull;
			m_pBtnNoFull->SetActiveState(m_bNoFull);
			ApplyFiltersToList();
			return;
		}
		if (!Q_stricmp(command, "FilterNoPass"))
		{
			m_bNoPassword = !m_bNoPassword;
			m_pBtnNoPass->SetActiveState(m_bNoPassword);
			ApplyFiltersToList();
			return;
		}
		if (!Q_stricmp(command, "FilterVacOnly"))
		{
			m_bVacOnly = !m_bVacOnly;
			m_pBtnVacOnly->SetActiveState(m_bVacOnly);
			ApplyFiltersToList();
			return;
		}
		if (!Q_stricmp(command, "RefreshList"))
		{
			if (IsRefreshing())
				StopRefresh();
			else
				StartRefresh();
			return;
		}
		if (!Q_stricmp(command, "ConnectSelected"))
		{
			BeginConnectToSelected();
			return;
		}
		if (!Q_stricmp(command, "ViewServerInfo"))
		{
			gameserveritem_t* pServer = GetSelectedServer();
			if (pServer)
				OpenServerInfoModal(*pServer);
			return;
		}
		if (!Q_stricmp(command, "AddToFavorites"))
		{
			gameserveritem_t* pServer = GetSelectedServer();
			if (pServer && steamapicontext && steamapicontext->SteamMatchmaking())
			{
				steamapicontext->SteamMatchmaking()->AddFavoriteGame(
					pServer->m_nAppID,
					pServer->m_NetAdr.GetIP(),
					pServer->m_NetAdr.GetConnectionPort(),
					pServer->m_NetAdr.GetQueryPort(),
					k_unFavoriteFlagFavorite,
					(uint32)time(nullptr)
				);
				m_pStatusLabel->SetText(LocalizeOrFallback("#AndroidUI_SB_AddFav", L"Added to Favorites"));
			}
			return;
		}
		if (!Q_stricmp(command, "CustomAction"))
		{
			OnCustomActionPressed();
			return;
		}
		if (!Q_stricmp(command, "ModalConfirm"))
		{
			if (m_bModalIsPassword)
			{
				char szPass[64];
				m_pModalInput->GetText(szPass, sizeof(szPass));
				CloseModals();
				ExecuteConnect(m_PendingServer, szPass);
			}
			else
			{
				CloseModals();
				BeginConnectToSelected();
			}
			return;
		}
		if (!Q_stricmp(command, "ModalCancel"))
		{
			CloseModals();
			return;
		}

		BaseClass::OnCommand(command);
	}

	const wchar_t* CServersBaseTab::GetEmptyListMessage() const
	{
		return LocalizeOrFallback("#AndroidUI_SB_NoServers", L"No servers responded.");
	}

	void CServersBaseTab::ClearServerList()
	{
		m_mapServers.RemoveAll();
		m_mapServerIP.RemoveAll();
		m_pGameList->RemoveAll();
		OnItemSelected();
	}

	void CServersBaseTab::StartRefresh()
	{
		if (!steamapicontext || !steamapicontext->SteamMatchmakingServers())
		{
			m_pGameList->SetEmptyListText(LocalizeOrFallback("#AndroidUI_SB_NoServers", L"Steam Matchmaking unavailable."));
			m_pStatusLabel->SetText(LocalizeOrFallback("#AndroidUI_SB_NoServers", L"Matchmaking offline."));
			return;
		}

		StopRefresh();
		ClearServerList();

		m_pMapFilter->GetText(m_szMapFilter, sizeof(m_szMapFilter));
		Q_strlower(m_szMapFilter);

		m_vecFilters.RemoveAll();
		m_vecFilters.AddToTail(MatchMakingKeyValuePair_t("gamedir", "cstrike"));
		if (m_bNoEmpty)
			m_vecFilters.AddToTail(MatchMakingKeyValuePair_t("empty", "1"));
		if (m_bNoFull)
			m_vecFilters.AddToTail(MatchMakingKeyValuePair_t("full", "1"));
		if (m_bVacOnly)
			m_vecFilters.AddToTail(MatchMakingKeyValuePair_t("secure", "1"));

		MatchMakingKeyValuePair_t* pFilters = m_vecFilters.Base();
		m_hRequest = IssueServerListRequest(&pFilters, m_vecFilters.Count());

		m_pGameList->SetEmptyListText(LocalizeOrFallback("#AndroidUI_SB_Refreshing", L"Refreshing server list..."));
		m_pStatusLabel->SetText(LocalizeOrFallback("#AndroidUI_SB_Refreshing", L"Refreshing..."));
		m_pBtnRefresh->SetText(LocalizeOrFallback("#AndroidUI_SB_StopRefresh", L"STOP"));
	}

	void CServersBaseTab::StopRefresh()
	{
		if (m_hRequest && steamapicontext && steamapicontext->SteamMatchmakingServers())
		{
			steamapicontext->SteamMatchmakingServers()->CancelQuery(m_hRequest);
			steamapicontext->SteamMatchmakingServers()->ReleaseRequest(m_hRequest);
			m_hRequest = nullptr;
		}
		m_pBtnRefresh->SetText(LocalizeOrFallback("#AndroidUI_SB_Refresh", L"REFRESH"));
	}

	bool CServersBaseTab::IsRefreshing() const
	{
		return m_hRequest && steamapicontext && steamapicontext->SteamMatchmakingServers() &&
			steamapicontext->SteamMatchmakingServers()->IsRefreshing(m_hRequest);
	}

	void CServersBaseTab::ServerResponded(HServerListRequest hRequest, int iServer)
	{
		if (hRequest != m_hRequest || !steamapicontext || !steamapicontext->SteamMatchmakingServers())
			return;

		gameserveritem_t* pServerItem = steamapicontext->SteamMatchmakingServers()->GetServerDetails(hRequest, iServer);
		if (!pServerItem)
			return;

		pServerItem->m_nPlayers = (uint8)(int8)pServerItem->m_nPlayers;
		pServerItem->m_nBotPlayers = (uint8)(int8)pServerItem->m_nBotPlayers;
		pServerItem->m_nMaxPlayers = (uint8)(int8)pServerItem->m_nMaxPlayers;

		netadr_t netAdr(pServerItem->m_NetAdr.GetIP(), pServerItem->m_NetAdr.GetConnectionPort());
		int iIPIdx = m_mapServerIP.Find(netAdr);
		if (iIPIdx != m_mapServerIP.InvalidIndex())
		{
			int oldServerID = m_mapServerIP[iIPIdx];
			int oldMapIdx = m_mapServers.Find(oldServerID);
			if (oldMapIdx != m_mapServers.InvalidIndex())
			{
				if (m_pGameList->IsValidItemID(m_mapServers[oldMapIdx].m_iListID))
					m_pGameList->RemoveItem(m_mapServers[oldMapIdx].m_iListID);
				m_mapServers.RemoveAt(oldMapIdx);
			}
			m_mapServerIP.RemoveAt(iIPIdx);
		}

		ServerEntry_t entry;
		entry.m_iServerID = iServer;
		entry.m_Item = *pServerItem;

		bool bVisible = PassesFilters(*pServerItem);

		KeyValues* kv = new KeyValues("Server");
		kv->SetString("Pass", pServerItem->m_bPassword ? "LOCK" : "");
		kv->SetString("Vac", pServerItem->m_bSecure ? "VAC" : "");
		kv->SetString("Name", pServerItem->GetName());

		int realPlayers = max(0, pServerItem->m_nPlayers - pServerItem->m_nBotPlayers);
		char szPlayers[32];
		Q_snprintf(szPlayers, sizeof(szPlayers), "%d / %d", realPlayers, pServerItem->m_nMaxPlayers);
		kv->SetString("Players", szPlayers);
		kv->SetInt("PlayerCount", realPlayers);

		if (pServerItem->m_nBotPlayers > 0)
			kv->SetInt("Bots", pServerItem->m_nBotPlayers);
		else
			kv->SetString("Bots", "");

		kv->SetString("Map", pServerItem->m_szMap);
		kv->SetInt("Ping", pServerItem->m_nPing);

		entry.m_iListID = m_pGameList->AddItem(kv, iServer, false, false);
		m_pGameList->SetItemVisible(entry.m_iListID, bVisible);
		kv->deleteThis();

		m_mapServers.Insert(iServer, entry);
		m_mapServerIP.Insert(netAdr, iServer);

		wchar_t wszStatus[128], wszCount[16];
		V_swprintf_safe(wszCount, L"%d", m_mapServers.Count());
		const wchar_t* pFmt = g_pVGuiLocalize ? g_pVGuiLocalize->Find("#AndroidUI_SB_ServersFound") : nullptr;
		if (pFmt)
			g_pVGuiLocalize->ConstructString(wszStatus, sizeof(wszStatus), pFmt, 1, wszCount);
		else
			V_swprintf_safe(wszStatus, L"Servers found: %d", m_mapServers.Count());
		m_pStatusLabel->SetText(wszStatus);
	}

	void CServersBaseTab::ServerFailedToRespond(HServerListRequest hRequest, int iServer)
	{
	}

	void CServersBaseTab::RefreshComplete(HServerListRequest hRequest, EMatchMakingServerResponse response)
	{
		if (hRequest != m_hRequest)
			return;

		m_pBtnRefresh->SetText(LocalizeOrFallback("#AndroidUI_SB_Refresh", L"REFRESH"));
		m_pGameList->SortList();

		if (m_mapServers.Count() == 0)
		{
			m_pGameList->SetEmptyListText(GetEmptyListMessage());
			m_pStatusLabel->SetText(GetEmptyListMessage());
		}
		else
		{
			wchar_t wszStatus[128], wszCount[16];
			V_swprintf_safe(wszCount, L"%d", m_mapServers.Count());
			const wchar_t* pFmt = g_pVGuiLocalize ? g_pVGuiLocalize->Find("#AndroidUI_SB_ServersFound") : nullptr;
			if (pFmt)
				g_pVGuiLocalize->ConstructString(wszStatus, sizeof(wszStatus), pFmt, 1, wszCount);
			else
				V_swprintf_safe(wszStatus, L"Total servers: %d", m_mapServers.Count());
			m_pStatusLabel->SetText(wszStatus);
		}
	}

	bool CServersBaseTab::PassesFilters(const gameserveritem_t& server) const
	{
		int realPlayers = max(0, server.m_nPlayers - server.m_nBotPlayers);
		if (m_bNoEmpty && realPlayers < 1)
			return false;
		if (m_bNoFull && server.m_nPlayers >= server.m_nMaxPlayers)
			return false;
		if (m_bNoPassword && server.m_bPassword)
			return false;
		if (m_bVacOnly && !server.m_bSecure)
			return false;

		if (m_szMapFilter[0] != '\0')
		{
			if (!Q_stristr(server.m_szMap, m_szMapFilter))
				return false;
		}

		return true;
	}

	void CServersBaseTab::ApplyFiltersToList()
	{
		FOR_EACH_MAP_FAST(m_mapServers, i)
		{
			ServerEntry_t& entry = m_mapServers[i];
			if (m_pGameList->IsValidItemID(entry.m_iListID))
			{
				m_pGameList->SetItemVisible(entry.m_iListID, PassesFilters(entry.m_Item));
			}
		}
		m_pGameList->SortList();
	}

	int CServersBaseTab::GetSelectedServerIndex() const
	{
		if (m_pGameList->GetSelectedItemsCount() <= 0)
			return -1;
		return m_pGameList->GetItemUserData(m_pGameList->GetSelectedItem(0));
	}

	gameserveritem_t* CServersBaseTab::GetSelectedServer()
	{
		int serverID = GetSelectedServerIndex();
		if (serverID == -1)
			return nullptr;

		int idx = m_mapServers.Find(serverID);
		if (idx == m_mapServers.InvalidIndex())
			return nullptr;

		return &m_mapServers[idx].m_Item;
	}

	void CServersBaseTab::BeginConnectToSelected()
	{
		gameserveritem_t* pServer = GetSelectedServer();
		if (!pServer)
			return;

		StopRefresh();

		if (pServer->m_bPassword)
		{
			OpenPasswordModal(*pServer);
			return;
		}

		ExecuteConnect(*pServer, nullptr);
	}

	void CServersBaseTab::ExecuteConnect(const gameserveritem_t& server, const char* pszPassword)
	{
		char cmd[512];
		if (pszPassword && pszPassword[0] != '\0')
		{
			Q_snprintf(cmd, sizeof(cmd), "password \"%s\"; connect %s\n",
				pszPassword, server.m_NetAdr.GetConnectionAddressString());
		}
		else
		{
			Q_snprintf(cmd, sizeof(cmd), "connect %s\n",
				server.m_NetAdr.GetConnectionAddressString());
		}
		engine->ClientCmd_Unrestricted(cmd);
	}

	void CServersBaseTab::OpenPasswordModal(const gameserveritem_t& server)
	{
		m_PendingServer = server;
		m_bModalIsPassword = true;

		m_pModalTitle->SetText(LocalizeOrFallback("#AndroidUI_SB_PasswordTitle", L"SERVER REQUIRES PASSWORD"));

		wchar_t wszName[128];
		g_pVGuiLocalize->ConvertANSIToUnicode(server.GetName(), wszName, sizeof(wszName));
		m_pModalInfoLabel->SetText(wszName);

		m_pModalPlayerList->SetVisible(false);
		m_pModalInput->SetVisible(true);
		m_pModalInput->SetText("");
		m_pModalOkBtn->SetText(LocalizeOrFallback("#AndroidUI_SB_JoinGame", L"JOIN SERVER"));
		m_pModalOverlay->SetVisible(true);
		InvalidateLayout();
		m_pModalInput->RequestFocus();
	}

	void CServersBaseTab::OpenServerInfoModal(const gameserveritem_t& server)
	{
		m_PendingServer = server;
		m_bModalIsPassword = false;

		wchar_t wszTitle[128];
		g_pVGuiLocalize->ConvertANSIToUnicode(server.GetName(), wszTitle, sizeof(wszTitle));
		m_pModalTitle->SetText(wszTitle);

		wchar_t wszInfo[256];
		V_swprintf_safe(wszInfo, L"%hs   |   %hs   |   %d / %d   |   %d ms",
			server.m_NetAdr.GetConnectionAddressString(),
			server.m_szMap,
			server.m_nPlayers,
			server.m_nMaxPlayers,
			server.m_nPing);
		m_pModalInfoLabel->SetText(wszInfo);

		m_pModalInput->SetVisible(false);
		m_pModalPlayerList->SetVisible(true);
		m_pModalPlayerList->DeleteAllItems();
		m_pModalPlayerList->SetEmptyListText(LocalizeOrFallback("#AndroidUI_SB_QueryingPlayers", L"Querying players..."));

		m_pModalOkBtn->SetText(LocalizeOrFallback("#AndroidUI_SB_JoinGame", L"JOIN SERVER"));
		m_pModalOverlay->SetVisible(true);
		InvalidateLayout(true);
		m_pModalOverlay->MoveToFront();
		m_pModalOkBtn->MoveToFront();
		m_pModalCancelBtn->MoveToFront();

		if (steamapicontext && steamapicontext->SteamMatchmakingServers())
		{
			if (m_hPlayersQuery != HSERVERQUERY_INVALID)
				steamapicontext->SteamMatchmakingServers()->CancelServerQuery(m_hPlayersQuery);

			m_hPlayersQuery = steamapicontext->SteamMatchmakingServers()->PlayerDetails(
				server.m_NetAdr.GetIP(), server.m_NetAdr.GetQueryPort(), this);
		}
	}

	void CServersBaseTab::CloseModals()
	{
		if (m_hPingQuery != HSERVERQUERY_INVALID && steamapicontext && steamapicontext->SteamMatchmakingServers())
		{
			steamapicontext->SteamMatchmakingServers()->CancelServerQuery(m_hPingQuery);
			m_hPingQuery = HSERVERQUERY_INVALID;
		}
		if (m_hPlayersQuery != HSERVERQUERY_INVALID && steamapicontext && steamapicontext->SteamMatchmakingServers())
		{
			steamapicontext->SteamMatchmakingServers()->CancelServerQuery(m_hPlayersQuery);
			m_hPlayersQuery = HSERVERQUERY_INVALID;
		}
		m_pModalOverlay->SetVisible(false);
	}

	void CServersBaseTab::ServerResponded(gameserveritem_t& server)
	{
	}

	void CServersBaseTab::ServerFailedToRespond()
	{
	}

	void CServersBaseTab::AddPlayerToList(const char* pchName, int nScore, float flTimePlayed)
	{
		if (!m_pModalOverlay->IsVisible() || m_bModalIsPassword)
			return;

		int seconds = (int)flTimePlayed;
		int minutes = seconds / 60;
		int hours = minutes / 60;
		seconds %= 60;
		minutes %= 60;

		char szTime[64];
		if (hours > 0)
			Q_snprintf(szTime, sizeof(szTime), "%dh %dm %ds", hours, minutes, seconds);
		else if (minutes > 0)
			Q_snprintf(szTime, sizeof(szTime), "%dm %ds", minutes, seconds);
		else
			Q_snprintf(szTime, sizeof(szTime), "%ds", seconds);

		KeyValues* kv = new KeyValues("player");
		kv->SetString("PlayerName", (pchName && pchName[0]) ? pchName : "...");
		kv->SetInt("Score", nScore);
		kv->SetString("Time", szTime);

		m_pModalPlayerList->AddItem(kv, 0, false, false);
		kv->deleteThis();

		m_pModalPlayerList->SortList();
	}

	void CServersBaseTab::PlayersFailedToRespond()
	{
		if (m_pModalOverlay->IsVisible() && !m_bModalIsPassword)
		{
			m_pModalPlayerList->SetEmptyListText(LocalizeOrFallback("#AndroidUI_SB_NoPlayerResponse", L"Server did not respond to player query."));
		}
	}

	void CServersBaseTab::PlayersRefreshComplete()
	{
		m_hPlayersQuery = HSERVERQUERY_INVALID;
		if (m_pModalOverlay->IsVisible() && !m_bModalIsPassword && m_pModalPlayerList->GetItemCount() == 0)
		{
			m_pModalPlayerList->SetEmptyListText(LocalizeOrFallback("#AndroidUI_SB_NoPlayersOnline", L"Server has no players online."));
		}
	}
}
