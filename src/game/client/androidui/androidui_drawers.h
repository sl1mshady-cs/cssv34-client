#ifndef ANDROIDUI_DRAWERS_H
#define ANDROIDUI_DRAWERS_H
#ifdef _WIN32
#pragma once
#endif

#include "androidui_controls.h"

namespace AndroidUI
{
	enum DrawerSection_t
	{
		DRAWER_NONE = 0,
		DRAWER_SERVERS,
		DRAWER_CREATE,
		DRAWER_OPTIONS,
		DRAWER_CONSOLE
	};

	class CSlideDrawerPanel : public vgui::EditablePanel
	{
		DECLARE_CLASS_SIMPLE(CSlideDrawerPanel, vgui::EditablePanel);

	public:
		CSlideDrawerPanel(vgui::Panel* parent);

		void OpenSection(DrawerSection_t section);
		DrawerSection_t GetSection() const { return m_Section; }

		void ApplySchemeSettings(vgui::IScheme* pScheme) override;
		void PerformLayout() override;
		void PaintBackground() override;
		void OnCommand(const char* command) override;
		void SetContent(DrawerSection_t section, const wchar_t* title, CDrawerContentBase* pContent);

	private:

		DrawerSection_t m_Section = DRAWER_NONE;
		vgui::Label* m_pTitle = nullptr;
		CTouchButton* m_pBtnClose = nullptr;
		CDrawerContentBase* m_pActiveContent = nullptr;

		CDrawerContentBase* m_pServersContent = nullptr;
		CDrawerContentBase* m_pCreateContent = nullptr;
		CDrawerContentBase* m_pOptionsContent = nullptr;
		CDrawerContentBase* m_pConsoleContent = nullptr;
	};
}

#endif // ANDROIDUI_DRAWERS_H
