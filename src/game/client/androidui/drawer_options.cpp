#include "cbase.h"
#include "drawer_options.h"
#include "options_client_tab.h"
#include "options_touch_tab.h"
#include "options_mouse_tab.h"
#include "options_audio_tab.h"
#include "options_voice_tab.h"
#include "options_video_tab.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

namespace AndroidUI
{
	COptionsDrawerContent::COptionsDrawerContent(Panel* parent)
		: BaseClass(parent, "OptionsDrawerContent")
	{
		m_pTabClient = new CTouchButton(this, "TabClient", LocalizeOrFallback("#AndroidUI_Tab_Client", L"CLIENT"), "Tab_Client");
		m_pTabTouch = new CTouchButton(this, "TabTouch", LocalizeOrFallback("#AndroidUI_Tab_Touch", L"TOUCH"), "Tab_Touch");
		m_pTabMouse = new CTouchButton(this, "TabMouse", LocalizeOrFallback("#AndroidUI_Tab_Mouse", L"MOUSE"), "Tab_Mouse");
		m_pTabAudio = new CTouchButton(this, "TabAudio", LocalizeOrFallback("#AndroidUI_Tab_Audio", L"AUDIO"), "Tab_Audio");
		m_pTabVoice = new CTouchButton(this, "TabVoice", LocalizeOrFallback("#AndroidUI_Tab_Voice", L"VOICE"), "Tab_Voice");
		m_pTabVideo = new CTouchButton(this, "TabVideo", LocalizeOrFallback("#AndroidUI_Tab_Video", L"VIDEO"), "Tab_Video");

		CTouchButton* tabs[] = { m_pTabClient, m_pTabTouch, m_pTabMouse, m_pTabAudio, m_pTabVoice, m_pTabVideo };
		for (CTouchButton* t : tabs)
		{
			t->SetContentAlignment(Label::a_center);
		}

		m_pClientPage = new COptionsTabClient(this);
		m_pTouchPage = new COptionsTabTouch(this);
		m_pMousePage = new COptionsTabMouse(this);
		m_pAudioPage = new COptionsTabAudio(this);
		m_pVoicePage = new COptionsTabVoice(this);
		m_pVideoPage = new COptionsTabVideo(this);
		
		m_pBtnApply = new CTouchButton(this, "BtnApplyOptions", LocalizeOrFallback("#AndroidUI_ApplySave", L"APPLY & SAVE"), "ApplyAllOptions");
		m_pBtnApply->SetAccentColor(Color(85, 195, 120, 255));
		m_pBtnApply->SetContentAlignment(Label::a_center);

		SetActiveTab(OPT_CLIENT);
	}

	void COptionsDrawerContent::OnDrawerOpened()
	{
		m_pClientPage->OnTabOpened();
		m_pTouchPage->OnTabOpened();
		m_pMousePage->OnTabOpened();
		m_pAudioPage->OnTabOpened();
		m_pVoicePage->OnTabOpened();
		m_pVideoPage->OnTabOpened();
		SetActiveTab(m_ActiveTab);
	}

	void COptionsDrawerContent::PerformLayout()
	{
		BaseClass::PerformLayout();

		int w, h;
		GetSize(w, h);

		int tabH = PropScale(38);
		int bottomH = PropScale(50);
		int gap = PropScale(10);

		int tGap = PropScale(5);
		int pageY = 0;

		CTouchButton* tabs[] = { m_pTabClient, m_pTabTouch, m_pTabMouse, m_pTabAudio, m_pTabVoice, m_pTabVideo };
		if (w >= PropScale(760))
		{
			int tabW = (w - tGap * 5) / 6;
			for (int i = 0; i < 6; ++i)
			{
				int itemW = (i == 5) ? (w - (tabW + tGap) * 5) : tabW;
				tabs[i]->SetBounds(i * (tabW + tGap), 0, itemW, tabH);
			}
			pageY = tabH + gap;
		}
		else
		{
			int tabW = (w - tGap * 2) / 3;
			for (int i = 0; i < 3; ++i)
			{
				int itemW = (i == 2) ? (w - (tabW + tGap) * 2) : tabW;
				tabs[i]->SetBounds(i * (tabW + tGap), 0, itemW, tabH);
				tabs[3 + i]->SetBounds(i * (tabW + tGap), tabH + tGap, itemW, tabH);
			}
			pageY = tabH * 2 + tGap + gap;
		}

		int bottomY = h - bottomH;
		m_pBtnApply->SetBounds(0, bottomY, w, bottomH);

		int pageH = max(60, bottomY - gap - pageY);
		m_pClientPage->SetBounds(0, pageY, w, pageH);
		m_pTouchPage->SetBounds(0, pageY, w, pageH);
		m_pMousePage->SetBounds(0, pageY, w, pageH);
		m_pAudioPage->SetBounds(0, pageY, w, pageH);
		m_pVoicePage->SetBounds(0, pageY, w, pageH);
		m_pVideoPage->SetBounds(0, pageY, w, pageH);
	}

	void COptionsDrawerContent::SetActiveTab(OptionsTab_t tab)
	{
		m_ActiveTab = tab;

		m_pClientPage->SetVisible(tab == OPT_CLIENT);
		m_pTouchPage->SetVisible(tab == OPT_TOUCH);
		m_pMousePage->SetVisible(tab == OPT_MOUSE);
		m_pAudioPage->SetVisible(tab == OPT_AUDIO);
		m_pVoicePage->SetVisible(tab == OPT_VOICE);
		m_pVideoPage->SetVisible(tab == OPT_VIDEO);

		m_pTabClient->SetActiveState(tab == OPT_CLIENT);
		m_pTabTouch->SetActiveState(tab == OPT_TOUCH);
		m_pTabMouse->SetActiveState(tab == OPT_MOUSE);
		m_pTabAudio->SetActiveState(tab == OPT_AUDIO);
		m_pTabVoice->SetActiveState(tab == OPT_VOICE);
		m_pTabVideo->SetActiveState(tab == OPT_VIDEO);

		if (tab == OPT_CLIENT) m_pClientPage->OnTabOpened();
		else if (tab == OPT_TOUCH) m_pTouchPage->OnTabOpened();
		else if (tab == OPT_MOUSE) m_pMousePage->OnTabOpened();
		else if (tab == OPT_AUDIO) m_pAudioPage->OnTabOpened();
		else if (tab == OPT_VOICE) m_pVoicePage->OnTabOpened();
		else if (tab == OPT_VIDEO) m_pVideoPage->OnTabOpened();

		InvalidateLayout();
	}

	void COptionsDrawerContent::OnCommand(const char* command)
	{
		if (!Q_stricmp(command, "Tab_Client")) { SetActiveTab(OPT_CLIENT); return; }
		if (!Q_stricmp(command, "Tab_Touch")) { SetActiveTab(OPT_TOUCH); return; }
		if (!Q_stricmp(command, "Tab_Mouse")) { SetActiveTab(OPT_MOUSE); return; }
		if (!Q_stricmp(command, "Tab_Audio")) { SetActiveTab(OPT_AUDIO); return; }
		if (!Q_stricmp(command, "Tab_Voice")) { SetActiveTab(OPT_VOICE); return; }
		if (!Q_stricmp(command, "Tab_Video")) { SetActiveTab(OPT_VIDEO); return; }

		if (!Q_stricmp(command, "ApplyAllOptions"))
		{
			m_pClientPage->ApplyChanges();
			m_pTouchPage->ApplyChanges();
			m_pMousePage->ApplyChanges();
			m_pAudioPage->ApplyChanges();
			m_pVoicePage->ApplyChanges();
			m_pVideoPage->ApplyChanges();

			engine->ClientCmd_Unrestricted("mat_savechanges\nhost_writeconfig\n");
			return;
		}

		BaseClass::OnCommand(command);
	}
}
