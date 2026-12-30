#ifndef OPTIONS_TAB_CLIENT_H
#define OPTIONS_TAB_CLIENT_H
#ifdef _WIN32
#pragma once
#endif

#include "options_base_tab.h"
#include "androidui_filebrowser.h"
#include <utlvector.h>
#include <utlstring.h>

namespace vgui
{
	class ImagePanel;
	class FileOpenDialog;
	class ScrollBar;
}

namespace AndroidUI
{
	class CCrosshairPreviewWidget;
	class CLocalAvatarPreviewWidget;

	class COptionsTabClient : public COptionsBaseTab
	{
		DECLARE_CLASS_SIMPLE(COptionsTabClient, COptionsBaseTab);

	public:
		COptionsTabClient(vgui::Panel* parent);
		~COptionsTabClient() override;

		void OnTabOpened() override;
		void ApplyChanges() override;

		void ApplySchemeSettings(vgui::IScheme* pScheme) override;
		void PerformLayout() override;
		void OnCommand(const char* command) override;
		void OnMouseWheeled(int delta) override;

		MESSAGE_FUNC(OnSliderMoved, "ScrollBarSliderMoved");
		MESSAGE_FUNC_CHARPTR(OnFileSelected, "FileSelected", fullpath);

	private:
		void RefreshAvatarPreview();
		void ApplyAvatarPath(const char* pszPath);

		void InitLogoList();
		void SelectLogoByName(const char* pszName);
		void UpdateLogoPreview();
		void UpdateLabels();
		void SyncCrosshairPreview();
		void LayoutScrollContent();

		vgui::ScrollBar* m_pScrollBar = nullptr;
		int m_nScrollOffset = 0;

		vgui::EditablePanel* m_pAvatarCard = nullptr;
		CLocalAvatarPreviewWidget* m_pAvatarPreview = nullptr;
		vgui::Label* m_pAvatarTitle = nullptr;
		CTouchEditRow* m_pRowAvatarPath = nullptr;
		CTouchButton* m_pBtnBrowseAvatar = nullptr;
		CTouchButton* m_pBtnApplyAvatar = nullptr;
		CTouchFileBrowserModal* m_pFileBrowser = nullptr;

		CTouchEditRow* m_pRowPlayerName = nullptr;

		CColorSelectionPanel* m_pColorSelector = nullptr;
		CCrosshairPreviewWidget* m_pCrosshairPreview = nullptr;

		CTouchSliderRow* m_pSliderChSize = nullptr;       // cl_crosshairsize
		CTouchSliderRow* m_pSliderChThickness = nullptr;  // cl_crosshairthickness
		CTouchSegmentRow* m_pSegChDynamic = nullptr;      // cl_dynamiccrosshair
		CTouchSegmentRow* m_pSegChDot = nullptr;          // cl_crosshairdot

		CTouchSliderRow* m_pSliderMpDecals = nullptr;       // mp_decals
		CTouchSegmentRow* m_pSegRightHand = nullptr;        // cl_righthand
		CTouchSegmentRow* m_pSegAutoWepSwitch = nullptr;    // cl_autowepswitch
		CTouchSegmentRow* m_pSegHudCenterId = nullptr;      // hud_centerid
		CTouchSegmentRow* m_pSegAutoHelp = nullptr;         // cl_autohelp
		CTouchSegmentRow* m_pSegC4ProgressBar = nullptr;    // cl_c4progressbar
		CTouchSegmentRow* m_pSegHudTakeShots = nullptr;     // hud_takesshots
		CTouchSegmentRow* m_pSegDisableFreezeCam = nullptr; // cl_disablefreezecam
		CTouchSegmentRow* m_pSegDisableHtmlMotd = nullptr;  // cl_disablehtmlmotd
		CTouchSegmentRow* m_pSegRadarLocked = nullptr;      // cl_radar_locked
		CTouchStepperRow* m_pStepDownloadFilter = nullptr;  // cl_downloadfilter

		CTouchSegmentRow* m_pSegNetGraph = nullptr;         // net_graph
		CTouchSegmentRow* m_pSegShowFps = nullptr;          // cl_showfps
		CTouchSegmentRow* m_pSegAvatarDebug = nullptr;      // rev_avatar_debug
		CTouchSegmentRow* m_pSegAutoBhop = nullptr;         // se_autobunnyhopping
		CTouchSegmentRow* m_pSegSteamNetDebug = nullptr;    // rev_debug_steamnet
		CTouchSegmentRow* m_pSegClientMod = nullptr;        // cm_enabled
		CTouchSegmentRow* m_pSegRemotePrint = nullptr;      // cl_allow_remote_print
		CTouchSegmentRow* m_pSegChatConsole = nullptr;      // cl_chat_print_to_console

		vgui::EditablePanel* m_pSprayCard = nullptr;
		vgui::ImagePanel* m_pSprayPreview = nullptr;
		CTouchButton* m_pBtnLogoPrev = nullptr;
		CTouchButton* m_pBtnLogoNext = nullptr;
		vgui::Label* m_pLblLogoName = nullptr;
		CTouchButton* m_pBtnImportSpray = nullptr;
		bool m_bSelectingSprayFile = false;

		CTouchButton* m_pBtnResetStats = nullptr;

		CUtlVector<CUtlString> m_LogoNames;
		int m_nLogoIdx = 0;
		int m_nDownloadIdx = 0;
	};
}

#endif // OPTIONS_TAB_CLIENT_H
