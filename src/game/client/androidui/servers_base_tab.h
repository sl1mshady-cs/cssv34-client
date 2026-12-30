#ifndef SERVERS_BASE_TAB_H
#define SERVERS_BASE_TAB_H
#ifdef _WIN32
#pragma once
#endif

#include "androidui_controls.h"
#include <steam/steam_api.h>
#include <steam/isteammatchmaking.h>
#include <utlvector.h>
#include <utlmap.h>
#include <netadr.h>

namespace vgui
{
	class ListPanel;
	class TextEntry;
	class RichText;
}

namespace AndroidUI
{
	enum EServerTabType
	{
		TAB_INTERNET = 0,
		TAB_FAVORITES,
		TAB_HISTORY,
		TAB_LAN
	};

	class CServersBaseTab : public CCommandForwardPanel,
		public ISteamMatchmakingServerListResponse,
		public ISteamMatchmakingPingResponse,
		public ISteamMatchmakingPlayersResponse
	{
		DECLARE_CLASS_SIMPLE( CServersBaseTab, CCommandForwardPanel );

	public:
		CServersBaseTab( vgui::Panel *parent, const char *panelName, EServerTabType tabType );
		~CServersBaseTab() override;

		virtual void OnTabShown();
		virtual void OnTabHidden();

		void StartRefresh();
		void StopRefresh();
		bool IsRefreshing() const;

		void ApplySchemeSettings( vgui::IScheme *pScheme ) override;
		void PerformLayout() override;
		void OnCommand( const char *command ) override;
		void OnTick() override;

		// ISteamMatchmakingServerListResponse
		void ServerResponded( HServerListRequest hRequest, int iServer ) override;
		void ServerFailedToRespond( HServerListRequest hRequest, int iServer ) override;
		void RefreshComplete( HServerListRequest hRequest, EMatchMakingServerResponse response ) override;

		// ISteamMatchmakingPingResponse
		void ServerResponded( gameserveritem_t &server ) override;
		void ServerFailedToRespond() override;

		// ISteamMatchmakingPlayersResponse
		void AddPlayerToList( const char *pchName, int nScore, float flTimePlayed ) override;
		void PlayersFailedToRespond() override;
		void PlayersRefreshComplete() override;

		MESSAGE_FUNC( OnItemSelected, "ItemSelected" );
		MESSAGE_FUNC( OnTextNewLine, "TextNewLine" );

	protected:
		struct ServerEntry_t
		{
			int m_iServerID = -1;
			int m_iListID = -1;
			gameserveritem_t m_Item;
		};

		virtual HServerListRequest IssueServerListRequest( MatchMakingKeyValuePair_t **ppFilters, int nFilters ) = 0;
		virtual const wchar_t *GetEmptyListMessage() const;
		virtual bool HasCustomActionButton() const { return false; }
		virtual const wchar_t *GetCustomActionLabel() const { return L""; }
		virtual void OnCustomActionPressed() {}

		void ClearServerList();
		void ApplyFiltersToList();
		bool PassesFilters( const gameserveritem_t &server ) const;
		int GetSelectedServerIndex() const;
		gameserveritem_t *GetSelectedServer();

		void BeginConnectToSelected();
		void ExecuteConnect( const gameserveritem_t &server, const char *pszPassword );
		void OpenServerInfoModal( const gameserveritem_t &server );
		void OpenPasswordModal( const gameserveritem_t &server );
		void CloseModals();

		EServerTabType m_TabType;
		HServerListRequest m_hRequest = nullptr;
		HServerQuery m_hPingQuery = HSERVERQUERY_INVALID;
		HServerQuery m_hPlayersQuery = HSERVERQUERY_INVALID;

		CUtlMap<int, ServerEntry_t> m_mapServers;
		CUtlMap<netadr_t, int> m_mapServerIP;
		CUtlVector<MatchMakingKeyValuePair_t> m_vecFilters;

		CTouchButton *m_pBtnToggleFilters = nullptr;
		vgui::EditablePanel *m_pFilterBar = nullptr;
		vgui::TextEntry *m_pMapFilter = nullptr;
		CTouchButton *m_pBtnNoEmpty = nullptr;
		CTouchButton *m_pBtnNoFull = nullptr;
		CTouchButton *m_pBtnNoPass = nullptr;
		CTouchButton *m_pBtnVacOnly = nullptr;

		vgui::ListPanel *m_pGameList = nullptr;
		vgui::Label *m_pStatusLabel = nullptr;

		CTouchButton *m_pBtnConnect = nullptr;
		CTouchButton *m_pBtnRefresh = nullptr;
		CTouchButton *m_pBtnInfo = nullptr;
		CTouchButton *m_pBtnFavorite = nullptr;
		CTouchButton *m_pBtnCustom = nullptr;

		bool m_bFiltersVisible = false;
		bool m_bNoEmpty = false;
		bool m_bNoFull = false;
		bool m_bNoPassword = false;
		bool m_bVacOnly = false;
		char m_szMapFilter[64];

		vgui::EditablePanel *m_pModalOverlay = nullptr;
		vgui::Label *m_pModalTitle = nullptr;
		vgui::Label *m_pModalInfoLabel = nullptr;
		vgui::ListPanel *m_pModalPlayerList = nullptr;
		vgui::TextEntry *m_pModalInput = nullptr;
		CTouchButton *m_pModalOkBtn = nullptr;
		CTouchButton *m_pModalCancelBtn = nullptr;
		bool m_bModalIsPassword = false;
		gameserveritem_t m_PendingServer;

	};
}

#endif // SERVERS_BASE_TAB_H
