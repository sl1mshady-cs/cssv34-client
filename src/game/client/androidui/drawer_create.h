#ifndef DRAWER_CREATE_H
#define DRAWER_CREATE_H
#ifdef _WIN32
#pragma once
#endif

#include "androidui_controls.h"
#include "androidui_drawers.h"
#include <vgui_controls/ComboBox.h>
#include <vgui_controls/Label.h>
#include <vgui_controls/ScrollBar.h>
#include <tier1/KeyValues.h>
#include <utlvector.h>

namespace AndroidUI
{
	class CCreateDrawerContent : public CDrawerContentBase
	{
		DECLARE_CLASS_SIMPLE( CCreateDrawerContent, CDrawerContentBase );

	public:
		CCreateDrawerContent( vgui::Panel *parent );
		~CCreateDrawerContent() override;

		void OnDrawerOpened();

		void ApplySchemeSettings( vgui::IScheme *pScheme ) override;
		void PerformLayout() override;
		void OnCommand( const char *command ) override;
		void OnMouseWheeled( int delta ) override;

		MESSAGE_FUNC( OnSliderMoved, "ScrollBarSliderMoved" );

	private:
		enum CreateTab_t
		{
			TAB_SERVER = 0,
			TAB_GAME,
			TAB_BOTS,
			TAB_COUNT
		};

		enum GameOptType_t
		{
			GOPT_BOOL = 0,
			GOPT_NUMBER,
			GOPT_FORCECAMERA
		};

		struct GameOptionItem_t
		{
			const char *cvar;
			const wchar_t *label;
			GameOptType_t type;
			const char *defValue;
			CTouchSegmentRow *pSeg = nullptr;
			CTouchEditRow *pEdit = nullptr;
			CTouchStepperRow *pStep = nullptr;
		};

		void SetActiveTab( CreateTab_t tab );
		void LayoutActivePage();
		void LayoutServerPage( int w, int h );
		void LayoutGamePage( int w, int h );
		void LayoutBotsPage( int w, int h );

		void LoadMapList();
		void InitHardcodedGameOptions();
		void RestoreSavedConfig();
		void UpdateStepperLabels();
		void LaunchServer();

		CreateTab_t m_ActiveTab = TAB_SERVER;
		KeyValues *m_pSavedData = nullptr;

		CTouchButton *m_pTabServer = nullptr;
		CTouchButton *m_pTabGame = nullptr;
		CTouchButton *m_pTabBots = nullptr;
		CTouchButton *m_pBtnStart = nullptr;

		vgui::ScrollBar *m_pScrollBar = nullptr;
		int m_nScrollOffsets[TAB_COUNT] = { 0, 0, 0 };

		CCommandForwardPanel *m_pPageServer = nullptr;
		vgui::EditablePanel *m_pMapRow = nullptr;
		vgui::Label *m_pLblMap = nullptr;
		CTouchButton *m_pBtnMapPrev = nullptr;
		CTouchButton *m_pBtnMapNext = nullptr;
		vgui::ComboBox *m_pMapCombo = nullptr;

		CTouchSegmentRow *m_pSegEnableBots = nullptr;
		CTouchEditRow *m_pRowBotQuota = nullptr;
		CTouchSegmentRow *m_pSegBotDifficulty = nullptr;

		CCommandForwardPanel *m_pPageGame = nullptr;
		CTouchEditRow *m_pRowHostName = nullptr;
		CTouchEditRow *m_pRowPassword = nullptr;
		CTouchEditRow *m_pRowMaxPlayers = nullptr;
		CUtlVector<GameOptionItem_t> m_GameOptions;
		int m_nForceCameraVal = 0;

		CCommandForwardPanel *m_pPageBots = nullptr;
		CTouchSegmentRow *m_pSegBotJoinTeam = nullptr;
		CTouchSegmentRow *m_pSegBotChatter = nullptr;
		CTouchEditRow *m_pRowBotPrefix = nullptr;
		CTouchSegmentRow *m_pBotChecks[10];
		const char *m_pszBotCheckCvars[10];
	};
}

#endif // DRAWER_CREATE_H
