#include "cbase.h"
#include "androidui_drawers.h"
#include "drawer_servers.h"
#include "drawer_create.h"
#include "drawer_options.h"
#include "drawer_console.h"

#include <vgui/ISurface.h>
#include <vgui/IScheme.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

namespace AndroidUI
{
	CSlideDrawerPanel::CSlideDrawerPanel(Panel* parent)
		: BaseClass(parent, "SlideDrawerPanel")
	{
		SetPaintBackgroundEnabled(true);
		SetPaintBorderEnabled(false);

		m_pTitle = new Label(this, "DrawerTitle", L"");

		m_pServersContent = new CServersDrawerContent(this);
		m_pCreateContent = new CCreateDrawerContent(this);
		m_pOptionsContent = new COptionsDrawerContent(this);
		m_pConsoleContent = new CConsoleDrawerContent(this);

		m_pServersContent->SetVisible(false);
		m_pCreateContent->SetVisible(false);
		m_pOptionsContent->SetVisible(false);
		m_pConsoleContent->SetVisible(false);

		m_pBtnClose = new CTouchButton(this, "DrawerCloseBtn", LocalizeOrFallback("#AndroidUI_Close", L"CLOSE"), "DrawerClose");
		m_pBtnClose->SetAccentColor(Color(215, 75, 75, 255));
		m_pBtnClose->SetContentAlignment(Label::a_center);
	}

	void CSlideDrawerPanel::OpenSection(DrawerSection_t section)
	{
		switch (section)
		{
		case DRAWER_SERVERS:
			SetContent(DRAWER_SERVERS, LocalizeOrFallback("#AndroidUI_Drawer_Servers", L"FIND SERVERS"), m_pServersContent);
			break;
		case DRAWER_CREATE:
			SetContent(DRAWER_CREATE, LocalizeOrFallback("#AndroidUI_Drawer_Create", L"CREATE SERVER"), m_pCreateContent);
			break;
		case DRAWER_OPTIONS:
			SetContent(DRAWER_OPTIONS, LocalizeOrFallback("#AndroidUI_Drawer_Options", L"GAME OPTIONS"), m_pOptionsContent);
			break;
		case DRAWER_CONSOLE:
			SetContent(DRAWER_CONSOLE, LocalizeOrFallback("#AndroidUI_Drawer_Console", L"DEVELOPER CONSOLE"), m_pConsoleContent);
			break;
		default:
			break;
		}
	}

	void CSlideDrawerPanel::SetContent(DrawerSection_t section, const wchar_t* title, CDrawerContentBase* pContent)
	{
		m_Section = section;
		m_pTitle->SetText(title ? title : L"");

		if (m_pActiveContent && m_pActiveContent != pContent)
		{
			m_pActiveContent->SetVisible(false);
		}

		m_pActiveContent = pContent;
		if (m_pActiveContent)
		{
			if (m_pActiveContent->GetParent() != this)
			{
				m_pActiveContent->SetParent(this);
			}
			m_pActiveContent->SetVisible(true);
			m_pActiveContent->OnDrawerOpened();
		}

		InvalidateLayout();
	}

	void CSlideDrawerPanel::ApplySchemeSettings(IScheme* pScheme)
	{
		BaseClass::ApplySchemeSettings(pScheme);

		HFont titleFont = pScheme->GetFont("Trebuchet24", true);
		m_pTitle->SetFont(titleFont);
		m_pTitle->SetFgColor(Color(255, 255, 255, 255));
	}

	void CSlideDrawerPanel::PerformLayout()
	{
		BaseClass::PerformLayout();

		int w, h;
		GetSize(w, h);

		int pad = PropScale(22);
		int titleH = PropScale(34);
		int closeH = PropScale(54);
		int gap = PropScale(16);

		m_pTitle->SetBounds(pad, pad, w - pad * 2, titleH);

		int closeY = h - pad - closeH;
		m_pBtnClose->SetBounds(pad, closeY, w - pad * 2, closeH);

		int contentY = pad + titleH + gap;
		int contentH = max(40, closeY - gap - contentY);
		if (m_pActiveContent)
		{
			m_pActiveContent->SetBounds(pad, contentY, w - pad * 2, contentH);
			m_pActiveContent->InvalidateLayout();
		}
	}

	void CSlideDrawerPanel::PaintBackground()
	{
		int w, h;
		GetSize(w, h);

		surface()->DrawSetColor(20, 25, 35, 252);
		surface()->DrawFilledRect(0, 0, w, h);

		int pad = PropScale(22);
		int lineY = pad + PropScale(34) + PropScale(8);
		surface()->DrawSetColor(55, 95, 160, 140);
		surface()->DrawFilledRect(pad, lineY, w - pad, lineY + PropScale(2));
	}

	void CSlideDrawerPanel::OnCommand(const char* command)
	{
		if (!Q_stricmp(command, "DrawerClose"))
		{
			if (GetParent())
			{
				GetParent()->OnCommand("CloseDrawer");
			}
			return;
		}
		BaseClass::OnCommand(command);
	}
}
