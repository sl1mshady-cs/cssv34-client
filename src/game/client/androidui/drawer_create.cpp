//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#include "drawer_create.h"

#include <filesystem.h>
#include <tier1/convar.h>
#include <vstdlib/random.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

namespace AndroidUI
{
	CCreateDrawerContent::CCreateDrawerContent( Panel *parent )
		: BaseClass( parent, "CreateDrawerContent" )
	{
		m_pSavedData = new KeyValues( "ServerConfig" );
		if ( m_pSavedData && g_pFullFileSystem )
		{
			m_pSavedData->LoadFromFile( g_pFullFileSystem, "ServerConfig.vdf", "GAME" );
		}

		const wchar_t *toggleOpts[2] = {
			LocalizeOrFallback( "#AndroidUI_Off", L"OFF" ),
			LocalizeOrFallback( "#AndroidUI_On",  L"ON" )
		};

		// Верхние вкладки: SERVER | GAME | BOTS
		m_pTabServer = new CTouchButton( this, "TabServer", LocalizeOrFallback( "#AndroidUI_Create_TabServer", L"SERVER" ), "Tab_Server" );
		m_pTabGame   = new CTouchButton( this, "TabGame",   LocalizeOrFallback( "#AndroidUI_Create_TabGame",   L"GAME" ),   "Tab_Game" );
		m_pTabBots   = new CTouchButton( this, "TabBots",   LocalizeOrFallback( "#AndroidUI_Create_TabBots",   L"BOTS" ),   "Tab_Bots" );
		m_pTabServer->SetContentAlignment( Label::a_center );
		m_pTabGame->SetContentAlignment( Label::a_center );
		m_pTabBots->SetContentAlignment( Label::a_center );

		// Кнопка запуска сервера
		m_pBtnStart = new CTouchButton( this, "BtnStartServer", LocalizeOrFallback( "#AndroidUI_Create_StartServer", L"START SERVER" ), "StartServer" );
		m_pBtnStart->SetAccentColor( Color( 85, 195, 120, 255 ) );
		m_pBtnStart->SetContentAlignment( Label::a_center );

		// Скроллбар
		m_pScrollBar = new ScrollBar( this, "CreateScrollBar", true );
		m_pScrollBar->AddActionSignalTarget( this );

		// === КОНТЕЙНЕР 1: SERVER PAGE ===
		m_pPageServer = new CCommandForwardPanel( this, "PageServer" );

		m_pMapRow = new CCommandForwardPanel( m_pPageServer, "MapRow" );
		m_pMapRow->SetPaintBackgroundEnabled( true );

		m_pLblMap = new Label( m_pMapRow, "LblMap", LocalizeOrFallback( "#AndroidUI_Create_MapSelect", L"MAP SELECTION" ) );
		m_pBtnMapPrev = new CTouchButton( m_pMapRow, "BtnMapPrev", L"<", "MapPrev" );
		m_pBtnMapNext = new CTouchButton( m_pMapRow, "BtnMapNext", L">", "MapNext" );
		m_pBtnMapPrev->SetContentAlignment( Label::a_center );
		m_pBtnMapNext->SetContentAlignment( Label::a_center );
		m_pMapCombo = new ComboBox( m_pMapRow, "MapList", 12, false );

		m_pSegEnableBots = new CTouchSegmentRow( m_pPageServer, "EnableBots",
			LocalizeOrFallback( "#AndroidUI_Create_EnableBots", L"INCLUDE CPU PLAYERS (BOTS)" ), toggleOpts, 2, 1 );
		m_pRowBotQuota = new CTouchEditRow( m_pPageServer, "BotQuota",
			LocalizeOrFallback( "#AndroidUI_Create_BotQuota", L"NUMBER OF CPU PLAYERS" ), "bot_quota", "9" );

		const wchar_t *diffOpts[4] = {
			LocalizeOrFallback( "#AndroidUI_Create_DiffEasy",   L"EASY" ),
			LocalizeOrFallback( "#AndroidUI_Create_DiffNormal", L"NORMAL" ),
			LocalizeOrFallback( "#AndroidUI_Create_DiffHard",   L"HARD" ),
			LocalizeOrFallback( "#AndroidUI_Create_DiffExpert", L"EXPERT" )
		};
		m_pSegBotDifficulty = new CTouchSegmentRow( m_pPageServer, "BotDiff",
			LocalizeOrFallback( "#AndroidUI_Create_BotDifficulty", L"BOT DIFFICULTY" ), diffOpts, 4, 1 );

		// === КОНТЕЙНЕР 2: GAME PAGE ===
		m_pPageGame = new CCommandForwardPanel( this, "PageGame" );

		// В конструкторе CCreateDrawerContent:
		ConVarRef svPass("sv_password");
		ConVarRef svHost("hostname");

		int initMaxP = m_pSavedData ? m_pSavedData->GetInt("maxplayers", 0) : 0;
		if (initMaxP <= 0 && gpGlobals && gpGlobals->maxClients > 0)
			initMaxP = gpGlobals->maxClients;
		if (initMaxP <= 0)
			initMaxP = 32;

		char szMaxP[16];
		Q_snprintf(szMaxP, sizeof(szMaxP), "%d", clamp(initMaxP, 1, 32));

		m_pRowHostName = new CTouchEditRow(m_pPageGame, "RowHost",
			LocalizeOrFallback("#AndroidUI_Create_HostName", L"SERVER NAME"), "hostname",
			(svHost.IsValid() && svHost.GetString()[0]) ? svHost.GetString() : "Counter-Strike Source");
		m_pRowPassword = new CTouchEditRow(m_pPageGame, "RowPass",
			LocalizeOrFallback("#AndroidUI_Create_Password", L"SERVER PASSWORD"), "sv_password",
			svPass.IsValid() ? svPass.GetString() : "");
		m_pRowMaxPlayers = new CTouchEditRow(m_pPageGame, "RowMaxP",
			LocalizeOrFallback("#AndroidUI_Create_MaxPlayers", L"MAX PLAYERS (1-32)"), "maxplayers", szMaxP);

		InitHardcodedGameOptions();

		// === КОНТЕЙНЕР 3: BOTS PAGE ===
		m_pPageBots = new CCommandForwardPanel( this, "PageBots" );

		const wchar_t *teamOpts[3] = {
			LocalizeOrFallback( "#AndroidUI_Create_BotTeamAny", L"ANY" ),
			LocalizeOrFallback( "#AndroidUI_Create_BotTeamCT",  L"CT" ),
			LocalizeOrFallback( "#AndroidUI_Create_BotTeamT",   L"T" )
		};
		const wchar_t *chatOpts[4] = {
			LocalizeOrFallback( "#AndroidUI_Create_BotChatNormal",  L"NORMAL" ),
			LocalizeOrFallback( "#AndroidUI_Create_BotChatMinimal", L"MINIMAL" ),
			LocalizeOrFallback( "#AndroidUI_Create_BotChatRadio",   L"RADIO" ),
			LocalizeOrFallback( "#AndroidUI_Off",                   L"OFF" )
		};

		m_pSegBotJoinTeam = new CTouchSegmentRow( m_pPageBots, "SegBotTeam",
			LocalizeOrFallback( "#AndroidUI_Create_BotJoinTeam", L"BOTS JOIN TEAM" ), teamOpts, 3, 0 );
		m_pSegBotChatter  = new CTouchSegmentRow( m_pPageBots, "SegBotChat",
			LocalizeOrFallback( "#AndroidUI_Create_BotChatter", L"BOT RADIO" ), chatOpts, 4, 0 );
		m_pRowBotPrefix   = new CTouchEditRow( m_pPageBots, "RowBotPrefix",
			LocalizeOrFallback( "#AndroidUI_Create_BotPrefix", L"BOT NAME PREFIX" ), "bot_prefix", "" );

		struct BotCvarDef_t { const char *cvar; const char *token; const wchar_t *fallback; int defVal; };
		BotCvarDef_t botDefs[] = {
			{ "bot_join_after_player",      "#AndroidUI_Create_BotJoinAfter",   L"BOTS JOIN AFTER PLAYER",    1 },
			{ "bot_defer_to_human",         "#AndroidUI_Create_BotDeferHuman",  L"BOTS DEFER GOALS TO HUMAN", 1 },
			{ "bot_allow_rogues",           "#AndroidUI_Create_BotAllowRogues", L"ALLOW ROGUE BOTS",          1 },
			{ "bot_allow_pistols",          "#AndroidUI_Create_BotPistols",     L"ALLOW PISTOLS",             1 },
			{ "bot_allow_shotguns",         "#AndroidUI_Create_BotShotguns",    L"ALLOW SHOTGUNS",            1 },
			{ "bot_allow_sub_machine_guns", "#AndroidUI_Create_BotSMGs",        L"ALLOW SMGS",                1 },
			{ "bot_allow_rifles",           "#AndroidUI_Create_BotRifles",      L"ALLOW RIFLES",              1 },
			{ "bot_allow_machine_guns",     "#AndroidUI_Create_BotMachineGuns", L"ALLOW MACHINE GUNS",        1 },
			{ "bot_allow_snipers",          "#AndroidUI_Create_BotSnipers",     L"ALLOW SNIPER RIFLES",       1 },
			{ "bot_allow_grenades",         "#AndroidUI_Create_BotGrenades",    L"ALLOW GRENADES",            1 }
		};

		for (int i = 0; i < ARRAYSIZE(botDefs); ++i)
		{
			m_pszBotCheckCvars[i] = botDefs[i].cvar;
			bool bVal = m_pSavedData ? (m_pSavedData->GetInt(botDefs[i].cvar, botDefs[i].defVal) != 0) : (botDefs[i].defVal != 0);
			m_pBotChecks[i] = new CTouchSegmentRow(m_pPageBots, botDefs[i].cvar,
				LocalizeOrFallback(botDefs[i].token, botDefs[i].fallback), toggleOpts, 2, bVal ? 1 : 0);
		}

		LoadMapList();
		RestoreSavedConfig();
		SetActiveTab( TAB_SERVER );
	}

	CCreateDrawerContent::~CCreateDrawerContent()
	{
		if ( m_pSavedData )
		{
			m_pSavedData->deleteThis();
			m_pSavedData = nullptr;
		}
	}

	void CCreateDrawerContent::OnDrawerOpened()
	{
		if ( m_pMapCombo->GetItemCount() <= 1 )
		{
			LoadMapList();
		}
	}

	void CCreateDrawerContent::ApplySchemeSettings( IScheme *pScheme )
	{
		BaseClass::ApplySchemeSettings( pScheme );

		HFont fSub = pScheme->GetFont( "Trebuchet18", true );
		if ( fSub == INVALID_FONT )
			fSub = pScheme->GetFont( "Default", true );

		m_pLblMap->SetFont( fSub );
		m_pLblMap->SetFgColor( Color( 235, 240, 248, 255 ) );
		m_pMapRow->SetBgColor( Color( 18, 23, 33, 215 ) );
		m_pMapCombo->SetFont( fSub );
	}

	void CCreateDrawerContent::PerformLayout()
	{
		BaseClass::PerformLayout();
		LayoutActivePage();
	}

	void CCreateDrawerContent::LayoutActivePage()
	{
		int w, h;
		GetSize( w, h );

		int tabH = PropScale( 44 );
		int startH = PropScale( 50 );
		int gap = PropScale( 8 );
		int sbW = PropScale( 20 );

		// 1. Вкладки сверху
		int tabW = ( w - gap * 2 ) / 3;
		m_pTabServer->SetBounds( 0, 0, tabW, tabH );
		m_pTabGame->SetBounds( tabW + gap, 0, tabW, tabH );
		m_pTabBots->SetBounds( ( tabW + gap ) * 2, 0, w - ( tabW + gap ) * 2, tabH );

		// 2. Кнопка START SERVER внизу
		int startY = h - startH;
		m_pBtnStart->SetBounds( 0, startY, w, startH );

		// 3. Зона активной вкладки + скроллбар
		int pageY = tabH + gap;
		int pageH = max( 40, startY - gap - pageY );
		int contentW = w - sbW - PropScale( 6 );

		m_pPageServer->SetBounds( 0, pageY, contentW, pageH );
		m_pPageGame->SetBounds( 0, pageY, contentW, pageH );
		m_pPageBots->SetBounds( 0, pageY, contentW, pageH );
		m_pScrollBar->SetBounds( w - sbW, pageY, sbW, pageH );

		if ( m_ActiveTab == TAB_SERVER )
			LayoutServerPage( contentW, pageH );
		else if ( m_ActiveTab == TAB_GAME )
			LayoutGamePage( contentW, pageH );
		else
			LayoutBotsPage( contentW, pageH );
	}

	void CCreateDrawerContent::OnCommand( const char *command )
	{
		if ( !Q_stricmp( command, "Tab_Server" ) ) { SetActiveTab( TAB_SERVER ); return; }
		if ( !Q_stricmp( command, "Tab_Game" ) )   { SetActiveTab( TAB_GAME ); return; }
		if ( !Q_stricmp( command, "Tab_Bots" ) )   { SetActiveTab( TAB_BOTS ); return; }

		if ( !Q_stricmp( command, "MapPrev" ) )
		{
			int count = m_pMapCombo->GetItemCount();
			if ( count > 0 )
			{
				int idx = m_pMapCombo->GetActiveItem() - 1;
				if ( idx < 0 ) idx = count - 1;
				m_pMapCombo->ActivateItem( idx );
			}
			return;
		}
		if ( !Q_stricmp( command, "MapNext" ) )
		{
			int count = m_pMapCombo->GetItemCount();
			if ( count > 0 )
			{
				int idx = ( m_pMapCombo->GetActiveItem() + 1 ) % count;
				m_pMapCombo->ActivateItem( idx );
			}
			return;
		}
		if ( !Q_stricmp( command, "ForceCam_Next" ) )
		{
			m_nForceCameraVal = ( m_nForceCameraVal + 1 ) % 3;
			UpdateStepperLabels();
			return;
		}
		if ( !Q_stricmp( command, "ForceCam_Prev" ) )
		{
			m_nForceCameraVal = ( m_nForceCameraVal + 2 ) % 3;
			UpdateStepperLabels();
			return;
		}
		if ( !Q_stricmp( command, "OptionChanged" ) )
		{
			LayoutActivePage();
			return;
		}
		if ( !Q_stricmp( command, "StartServer" ) )
		{
			LaunchServer();
			return;
		}

		BaseClass::OnCommand( command );
	}

	void CCreateDrawerContent::OnMouseWheeled( int delta )
	{
		if ( m_pScrollBar && m_pScrollBar->IsVisible() )
		{
			int step = PropScale( 48 );
			m_pScrollBar->SetValue( m_pScrollBar->GetValue() - delta * step );
			return;
		}
		BaseClass::OnMouseWheeled( delta );
	}

	void CCreateDrawerContent::OnSliderMoved()
	{
		if ( m_pScrollBar )
		{
			m_nScrollOffsets[m_ActiveTab] = m_pScrollBar->GetValue();
			LayoutActivePage();
		}
	}

	void CCreateDrawerContent::SetActiveTab( CreateTab_t tab )
	{
		m_ActiveTab = tab;
		m_pPageServer->SetVisible( tab == TAB_SERVER );
		m_pPageGame->SetVisible( tab == TAB_GAME );
		m_pPageBots->SetVisible( tab == TAB_BOTS );

		m_pTabServer->SetActiveState( tab == TAB_SERVER );
		m_pTabGame->SetActiveState( tab == TAB_GAME );
		m_pTabBots->SetActiveState( tab == TAB_BOTS );

		m_pScrollBar->SetValue( m_nScrollOffsets[m_ActiveTab] );
		LayoutActivePage();
	}

	void CCreateDrawerContent::LayoutServerPage( int w, int h )
	{
		int rowH = PropScale( 46 );
		int gapY = PropScale( 4 );
		bool bBotsOn = ( m_pSegEnableBots->GetSelectedIndex() == 1 );

		m_pRowBotQuota->SetVisible( bBotsOn );
		m_pSegBotDifficulty->SetVisible( bBotsOn );

		CUtlVector<Panel *> rows;
		rows.AddToTail( m_pMapRow );
		rows.AddToTail( m_pSegEnableBots );
		if ( bBotsOn )
		{
			rows.AddToTail( m_pRowBotQuota );
			rows.AddToTail( m_pSegBotDifficulty );
		}

		int totalH = rows.Count() * rowH + max( 0, rows.Count() - 1 ) * gapY;
		int maxScroll = max( 0, totalH - h );
		m_nScrollOffsets[TAB_SERVER] = clamp( m_nScrollOffsets[TAB_SERVER], 0, maxScroll );

		m_pScrollBar->SetRange( 0, totalH );
		m_pScrollBar->SetRangeWindow( h );
		m_pScrollBar->SetButtonPressedScrollValue( rowH + gapY );
		m_pScrollBar->SetVisible( maxScroll > 0 );

		int offset = m_nScrollOffsets[TAB_SERVER];
		for ( int i = 0; i < rows.Count(); ++i )
		{
			rows[i]->SetBounds( 0, i * ( rowH + gapY ) - offset, w, rowH );
		}

		// Внутри m_pMapRow: название слева, < ComboBox > справа (56% ширины, как в Standoff 2)
		int pad = PropScale( 10 );
		int padR = PropScale( 6 );
		int rightW = ( w * 56 ) / 100 - padR;
		int startX = w - padR - rightW;
		int navBtnW = PropScale( 42 );
		int innerH = rowH - PropScale( 8 );

		m_pLblMap->SetBounds( pad, 0, max( 60, startX - pad * 2 ), rowH );
		m_pBtnMapPrev->SetBounds( startX, PropScale( 4 ), navBtnW, innerH );
		m_pMapCombo->SetBounds( startX + navBtnW + PropScale( 4 ), PropScale( 4 ), max( 60, rightW - navBtnW * 2 - PropScale( 8 ) ), innerH );
		m_pBtnMapNext->SetBounds( startX + rightW - navBtnW, PropScale( 4 ), navBtnW, innerH );
	}

	void CCreateDrawerContent::LayoutGamePage( int w, int h )
	{
		int rowH = PropScale( 44 );
		int gapY = PropScale( 4 );

		CUtlVector<Panel *> rows;
		rows.AddToTail( m_pRowHostName );
		rows.AddToTail( m_pRowPassword );
		rows.AddToTail( m_pRowMaxPlayers );

		for ( int i = 0; i < m_GameOptions.Count(); ++i )
		{
			if ( m_GameOptions[i].pSeg )       rows.AddToTail( m_GameOptions[i].pSeg );
			else if ( m_GameOptions[i].pEdit ) rows.AddToTail( m_GameOptions[i].pEdit );
			else if ( m_GameOptions[i].pStep ) rows.AddToTail( m_GameOptions[i].pStep );
		}

		int totalH = rows.Count() * rowH + max( 0, rows.Count() - 1 ) * gapY;
		int maxScroll = max( 0, totalH - h );
		m_nScrollOffsets[TAB_GAME] = clamp( m_nScrollOffsets[TAB_GAME], 0, maxScroll );

		m_pScrollBar->SetRange( 0, totalH );
		m_pScrollBar->SetRangeWindow( h );
		m_pScrollBar->SetButtonPressedScrollValue( rowH + gapY );
		m_pScrollBar->SetVisible( maxScroll > 0 );

		int offset = m_nScrollOffsets[TAB_GAME];
		for ( int i = 0; i < rows.Count(); ++i )
		{
			rows[i]->SetBounds( 0, i * ( rowH + gapY ) - offset, w, rowH );
		}
	}

	void CCreateDrawerContent::LayoutBotsPage( int w, int h )
	{
		int rowH = PropScale( 44 );
		int gapY = PropScale( 4 );

		CUtlVector<Panel *> rows;
		rows.AddToTail( m_pSegBotJoinTeam );
		rows.AddToTail( m_pSegBotChatter );
		rows.AddToTail( m_pRowBotPrefix );
		for ( int i = 0; i < ARRAYSIZE( m_pBotChecks ); ++i )
		{
			rows.AddToTail( m_pBotChecks[i] );
		}

		int totalH = rows.Count() * rowH + max( 0, rows.Count() - 1 ) * gapY;
		int maxScroll = max( 0, totalH - h );
		m_nScrollOffsets[TAB_BOTS] = clamp( m_nScrollOffsets[TAB_BOTS], 0, maxScroll );

		m_pScrollBar->SetRange( 0, totalH );
		m_pScrollBar->SetRangeWindow( h );
		m_pScrollBar->SetButtonPressedScrollValue( rowH + gapY );
		m_pScrollBar->SetVisible( maxScroll > 0 );

		int offset = m_nScrollOffsets[TAB_BOTS];
		for ( int i = 0; i < rows.Count(); ++i )
		{
			rows[i]->SetBounds( 0, i * ( rowH + gapY ) - offset, w, rowH );
		}
	}

	void CCreateDrawerContent::UpdateStepperLabels()
	{
		const wchar_t *camLabels[3] = {
			LocalizeOrFallback( "#AndroidUI_Create_CamAnyone",      L"SPECTATE ANYONE" ),
			LocalizeOrFallback( "#AndroidUI_Create_CamTeam",        L"TEAM ONLY" ),
			LocalizeOrFallback( "#AndroidUI_Create_CamFirstPerson", L"FIRST PERSON" )
		};

		for ( int i = 0; i < m_GameOptions.Count(); ++i )
		{
			if ( m_GameOptions[i].type == GOPT_FORCECAMERA && m_GameOptions[i].pStep )
			{
				m_GameOptions[i].pStep->SetValueText( camLabels[m_nForceCameraVal] );
				break;
			}
		}
	}

	void CCreateDrawerContent::LoadMapList()
	{
		m_pMapCombo->DeleteAllItems();
		m_pMapCombo->AddItem( LocalizeOrFallback( "#AndroidUI_Create_RandomMap", L"< Random Map >" ), new KeyValues( "data", "mapname", "#RandomMap" ) );

		if ( g_pFullFileSystem )
		{
			FileFindHandle_t findHandle = FILESYSTEM_INVALID_FIND_HANDLE;
			const char *pszFilename = g_pFullFileSystem->FindFirstEx( "maps/*.bsp", "GAME", &findHandle );
			while ( pszFilename )
			{
				char mapname[256];
				const char *str = Q_strstr( pszFilename, "maps" );
				if ( str )
					Q_strncpy( mapname, str + 5, sizeof( mapname ) );
				else
					Q_strncpy( mapname, pszFilename, sizeof( mapname ) );

				char *ext = Q_strstr( mapname, ".bsp" );
				if ( ext )
					*ext = '\0';

				if ( Q_strnicmp( mapname, "background", 10 ) != 0 )
				{
					m_pMapCombo->AddItem( mapname, new KeyValues( "data", "mapname", mapname ) );
				}

				pszFilename = g_pFullFileSystem->FindNext( findHandle );
			}
			if ( findHandle != FILESYSTEM_INVALID_FIND_HANDLE )
			{
				g_pFullFileSystem->FindClose( findHandle );
			}
		}

		m_pMapCombo->ActivateItem( 0 );
	}

	void CCreateDrawerContent::InitHardcodedGameOptions()
	{
		m_GameOptions.Purge();

		const wchar_t *toggleOpts[2] = {
			LocalizeOrFallback( "#AndroidUI_Off", L"OFF" ),
			LocalizeOrFallback( "#AndroidUI_On",  L"ON" )
		};

		struct HardcodedDef_t
		{
			const char *cvar;
			const char *token;
			const wchar_t *fallback;
			GameOptType_t type;
			const char *defVal;
		};

		HardcodedDef_t defs[] = {
			{ "mp_timelimit",      "#AndroidUI_Create_TimeLimit",      L"TIME LIMIT (MIN)",  GOPT_NUMBER,      "20"  },
			{ "mp_winlimit",       "#AndroidUI_Create_WinLimit",       L"WIN LIMIT",         GOPT_NUMBER,      "0"   },
			{ "mp_maxrounds",      "#AndroidUI_Create_MaxRounds",      L"ROUND LIMIT",       GOPT_NUMBER,      "0"   },
			{ "mp_roundtime",      "#AndroidUI_Create_RoundTime",      L"ROUND TIME (MIN)",  GOPT_NUMBER,      "5"   },
			{ "mp_freezetime",     "#AndroidUI_Create_FreezeTime",     L"FREEZE TIME (SEC)", GOPT_NUMBER,      "6"   },
			{ "mp_buytime",        "#AndroidUI_Create_BuyTime",        L"BUY TIME (MIN)",    GOPT_NUMBER,      "1.5" },
			{ "mp_startmoney",     "#AndroidUI_Create_StartMoney",     L"START MONEY",       GOPT_NUMBER,      "800" },
			{ "mp_hostagepenalty", "#AndroidUI_Create_HostagePenalty", L"HOSTAGE PENALTY",   GOPT_NUMBER,      "5"   },
			{ "mp_footsteps",      "#AndroidUI_Create_Footsteps",      L"FOOTSTEPS",         GOPT_BOOL,        "1"   },
			{ "mp_fadetoblack",    "#AndroidUI_Create_FadeToBlack",    L"FADE TO BLACK",     GOPT_BOOL,        "0"   },
			{ "mp_friendlyfire",   "#AndroidUI_Create_FriendlyFire",   L"FRIENDLY FIRE",     GOPT_BOOL,        "0"   },
			{ "mp_tkpunish",       "#AndroidUI_Create_TKPunish",       L"TK PUNISH",         GOPT_BOOL,        "1"   },
			{ "mp_autokick",       "#AndroidUI_Create_AutoKick",       L"AUTO KICK",         GOPT_BOOL,        "0"   },
			{ "mp_flashlight",     "#AndroidUI_Create_Flashlight",     L"ALLOW FLASHLIGHT",  GOPT_BOOL,        "0"   },
			{ "mp_forcecamera",    "#AndroidUI_Create_ForceCamera",    L"DEATH CAMERA",      GOPT_FORCECAMERA, "0"   }
		};

		for ( int i = 0; i < ARRAYSIZE( defs ); ++i )
		{
			GameOptionItem_t item;
			item.cvar     = defs[i].cvar;
			item.label    = LocalizeOrFallback( defs[i].token, defs[i].fallback );
			item.type     = defs[i].type;
			item.defValue = defs[i].defVal;

			const char *curStr = defs[i].defVal;
			ConVarRef cv( defs[i].cvar );
			if ( cv.IsValid() && cv.GetString()[0] != '\0' )
			{
				curStr = cv.GetString();
			}

			if ( item.type == GOPT_BOOL )
			{
				item.pSeg = new CTouchSegmentRow( m_pPageGame, item.cvar, item.label, toggleOpts, 2, ( atoi( curStr ) != 0 ) ? 1 : 0 );
			}
			else if ( item.type == GOPT_FORCECAMERA )
			{
				m_nForceCameraVal = clamp( atoi( curStr ), 0, 2 );
				item.pStep = new CTouchStepperRow( m_pPageGame, "StepForceCamera", item.label, "ForceCam" );
			}
			else
			{
				item.pEdit = new CTouchEditRow( m_pPageGame, item.cvar, item.label, item.cvar, curStr );
			}

			m_GameOptions.AddToTail( item );
		}

		UpdateStepperLabels();
	}

	void CCreateDrawerContent::RestoreSavedConfig()
	{
		if ( !m_pSavedData )
			return;

		const char *savedMap = m_pSavedData->GetString( "map", "" );
		if ( savedMap[0] != '\0' )
		{
			for ( int i = 0; i < m_pMapCombo->GetItemCount(); ++i )
			{
				KeyValues *kv = m_pMapCombo->GetItemUserData( i );
				if ( kv && !Q_stricmp( kv->GetString( "mapname", "" ), savedMap ) )
				{
					m_pMapCombo->ActivateItem( i );
					break;
				}
			}
		}

		int quota = m_pSavedData->GetInt( "bot_quota", 9 );
		m_pSegEnableBots->SetSelectedIndex( ( quota > 0 ) ? 1 : 0 );
		char szQuota[16];
		Q_snprintf( szQuota, sizeof( szQuota ), "%d", quota > 0 ? quota : 9 );
		m_pRowBotQuota->SetValue( szQuota );

		m_pSegBotDifficulty->SetSelectedIndex( clamp( m_pSavedData->GetInt( "bot_difficulty", 1 ), 0, 3 ) );

		const char *teamStr = m_pSavedData->GetString( "bot_join_team", "any" );
		if ( !Q_stricmp( teamStr, "ct" ) ) m_pSegBotJoinTeam->SetSelectedIndex( 1 );
		else if ( !Q_stricmp( teamStr, "t" ) ) m_pSegBotJoinTeam->SetSelectedIndex( 2 );
		else m_pSegBotJoinTeam->SetSelectedIndex( 0 );

		const char *chatStr = m_pSavedData->GetString( "bot_chatter", "normal" );
		if ( !Q_stricmp( chatStr, "minimal" ) ) m_pSegBotChatter->SetSelectedIndex( 1 );
		else if ( !Q_stricmp( chatStr, "radio" ) ) m_pSegBotChatter->SetSelectedIndex( 2 );
		else if ( !Q_stricmp( chatStr, "off" ) ) m_pSegBotChatter->SetSelectedIndex( 3 );
		else m_pSegBotChatter->SetSelectedIndex( 0 );

		const char *prefix = m_pSavedData->GetString( "bot_prefix", "" );
		m_pRowBotPrefix->SetValue( prefix );

		int savedMaxPlayers = m_pSavedData->GetInt("maxplayers", 0);
		if (savedMaxPlayers > 0)
		{
			char szMaxP[16];
			Q_snprintf(szMaxP, sizeof(szMaxP), "%d", clamp(savedMaxPlayers, 1, 32));
			m_pRowMaxPlayers->SetValue(szMaxP);
		}
	}

	void CCreateDrawerContent::LaunchServer()
	{
		g_pCVar->RevertFlaggedConVars( FCVAR_REPLICATED );
		g_pCVar->RevertFlaggedConVars( FCVAR_CHEAT );

		char szMapName[64] = "de_dust2";
		bool bRandomMap = false;
		int count = m_pMapCombo->GetItemCount();
		if ( count > 1 )
		{
			KeyValues *kv = m_pMapCombo->GetActiveItemUserData();
			const char *sel = kv ? kv->GetString( "mapname", "#RandomMap" ) : "#RandomMap";
			if ( !Q_stricmp( sel, "#RandomMap" ) )
			{
				bRandomMap = true;
				int which = RandomInt( 1, count - 1 );
				KeyValues *rndKv = m_pMapCombo->GetItemUserData( which );
				if ( rndKv )
				{
					Q_strncpy( szMapName, rndKv->GetString( "mapname", "de_dust2" ), sizeof( szMapName ) );
				}
			}
			else
			{
				Q_strncpy( szMapName, sel, sizeof( szMapName ) );
			}
		}

		char szQuota[16];
		m_pRowBotQuota->GetValue( szQuota, sizeof( szQuota ) );
		int quota = ( m_pSegEnableBots->GetSelectedIndex() == 1 ) ? max( 0, atoi( szQuota ) ) : 0;
		int difficulty = m_pSegBotDifficulty->GetSelectedIndex();

		ConVarRef cvQuota( "bot_quota" );
		if ( cvQuota.IsValid() ) cvQuota.SetValue( quota );

		ConVarRef cvDiff( "bot_difficulty" );
		if ( cvDiff.IsValid() ) cvDiff.SetValue( difficulty );

		const char *joinTeamArgs[3] = { "any", "ct", "t" };
		int teamIdx = m_pSegBotJoinTeam->GetSelectedIndex();
		ConVarRef cvBotTeam( "bot_join_team" );
		if ( cvBotTeam.IsValid() ) cvBotTeam.SetValue( joinTeamArgs[teamIdx] );

		const char *chatterArgs[4] = { "normal", "minimal", "radio", "off" };
		int chatIdx = m_pSegBotChatter->GetSelectedIndex();
		ConVarRef cvBotChat( "bot_chatter" );
		if ( cvBotChat.IsValid() ) cvBotChat.SetValue( chatterArgs[chatIdx] );

		char szPrefix[128];
		m_pRowBotPrefix->GetValue( szPrefix, sizeof( szPrefix ) );
		ConVarRef cvBotPrefix( "bot_prefix" );
		if ( cvBotPrefix.IsValid() ) cvBotPrefix.SetValue( szPrefix );

		for (int i = 0; i < ARRAYSIZE(m_pBotChecks); ++i)
		{
			int val = m_pBotChecks[i]->GetSelectedIndex();
			ConVarRef cv(m_pszBotCheckCvars[i]);
			if (cv.IsValid()) cv.SetValue(val);
			if (m_pSavedData) m_pSavedData->SetInt(m_pszBotCheckCvars[i], val);
		}

		if ( m_pSavedData && g_pFullFileSystem )
		{
			m_pSavedData->SetString( "map", bRandomMap ? "" : szMapName );
			m_pSavedData->SetInt( "bot_quota", quota );
			m_pSavedData->SetInt( "bot_difficulty", difficulty );
			m_pSavedData->SetString( "bot_join_team", joinTeamArgs[teamIdx] );
			m_pSavedData->SetString( "bot_chatter", chatterArgs[chatIdx] );
			m_pSavedData->SetString( "bot_prefix", szPrefix );
			m_pSavedData->SaveToFile( g_pFullFileSystem, "ServerConfig.vdf", "GAME" );
		}

		for ( int i = 0; i < m_GameOptions.Count(); ++i )
		{
			const GameOptionItem_t &opt = m_GameOptions[i];
			ConVarRef cv( opt.cvar );
			if ( !cv.IsValid() )
				continue;

			if ( opt.type == GOPT_BOOL && opt.pSeg )
			{
				cv.SetValue( opt.pSeg->GetSelectedIndex() );
			}
			else if ( opt.type == GOPT_FORCECAMERA )
			{
				cv.SetValue( m_nForceCameraVal );
			}
			else if ( opt.type == GOPT_NUMBER && opt.pEdit )
			{
				char szVal[64];
				opt.pEdit->GetValue( szVal, sizeof( szVal ) );
				cv.SetValue( szVal[0] ? szVal : opt.defValue );
			}
		}

		char szHostName[64], szPassword[64], szMaxPlayers[16];
		m_pRowHostName->GetValue(szHostName, sizeof(szHostName));
		m_pRowPassword->GetValue(szPassword, sizeof(szPassword));
		m_pRowMaxPlayers->GetValue(szMaxPlayers, sizeof(szMaxPlayers));

		int maxPlayers = clamp( atoi( szMaxPlayers ), 1, 32 );
		if ( maxPlayers <= 0 ) maxPlayers = 16;

		if (m_pSavedData && g_pFullFileSystem)
		{
			m_pSavedData->SetInt("maxplayers", maxPlayers);
			m_pSavedData->SaveToFile(g_pFullFileSystem, "ServerConfig.vdf", "GAME");
		}

		char szMapCommand[1024];
		Q_snprintf(
			szMapCommand,
			sizeof( szMapCommand ),
			"disconnect\nwait\nwait\nsetmaster enable\nmaxplayers %i\nsv_password \"%s\"\nhostname \"%s\"\nprogress_enable\nmap %s\n",
			maxPlayers,
			szPassword,
			szHostName[0] ? szHostName : "Counter-Strike Source",
			szMapName
		);

		engine->ClientCmd_Unrestricted( szMapCommand );
	}
}
