#ifndef ANDROIDUI_FILEBROWSER_H
#define ANDROIDUI_FILEBROWSER_H
#ifdef _WIN32
#pragma once
#endif

#include "androidui_controls.h"
#include <utlvector.h>
#include <utlstring.h>

namespace vgui
{
	class ScrollBar;
}

namespace AndroidUI
{
	class CTouchFileBrowserModal : public vgui::EditablePanel
	{
		DECLARE_CLASS_SIMPLE(CTouchFileBrowserModal, vgui::EditablePanel);

	public:
		CTouchFileBrowserModal(vgui::Panel* parent, const char* pTitleToken, const wchar_t* pwszFallbackTitle);

		void SetTitleText(const char* pTitleToken, const wchar_t* pwszFallbackTitle);
		void SetFilters(const char* pszFilters);
		void SetStartDirectory(const char* pszDir);
		void OpenDrawer();
		void CloseDrawer();

		void ApplySchemeSettings(vgui::IScheme* pScheme) override;
		void PerformLayout() override;
		void PaintBackground() override;
		void OnThink() override;
		void OnCommand(const char* command) override;
		void OnMouseWheeled(int delta) override;

		MESSAGE_FUNC(OnSliderMoved, "ScrollBarSliderMoved");

	private:
		struct FileEntry_t
		{
			CUtlString name;
			CUtlString fullPath;
			CUtlString sizeStr;
			bool bIsDir;
		};

		int GetSidebarWidth() const;
		void UpdateSlideBounds();
		void PopulateDrives();
		void PopulateDirectory();
		void RebuildRowButtons();
		void LayoutList();
		bool MatchesFilter(const char* pszFileName) const;
		void GoToParentDirectory();
		void ConfirmSelection(int itemIdx);

		vgui::Label* m_pTitleLabel = nullptr;
		CTouchButton* m_pBtnClose = nullptr;

		vgui::Label* m_pPathLabel = nullptr;
		CTouchButton* m_pBtnUp = nullptr;
		CTouchButton* m_pBtnGameDir = nullptr;
		CTouchButton* m_pBtnHomeDir = nullptr;

		vgui::EditablePanel* m_pListViewport = nullptr;
		vgui::ScrollBar* m_pScrollBar = nullptr;

		CTouchButton* m_pBtnSelect = nullptr;
		CTouchButton* m_pBtnCancel = nullptr;

		CUtlVector<CTouchButton*> m_RowButtons;
		CUtlVector<FileEntry_t> m_Entries;
		CUtlVector<CUtlString> m_Filters;

		char m_szCurrentDir[MAX_PATH * 2];
		bool m_bShowingDrives = false;
		int m_nSelectedIdx = -1;
		int m_nScrollOffset = 0;

		float m_flSlideProgress = 0.0f;
		float m_flSlideTarget = 0.0f;
		double m_flLastThinkTime = 0.0;
	};
}

#endif // ANDROIDUI_FILEBROWSER_H
