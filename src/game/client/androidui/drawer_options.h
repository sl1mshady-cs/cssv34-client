#ifndef DRAWER_OPTIONS_H
#define DRAWER_OPTIONS_H
#ifdef _WIN32
#pragma once
#endif

#include "androidui_controls.h"

namespace AndroidUI
{
	class COptionsBaseTab;

	class COptionsDrawerContent : public CDrawerContentBase
	{
		DECLARE_CLASS_SIMPLE(COptionsDrawerContent, CDrawerContentBase);

	public:
		COptionsDrawerContent(vgui::Panel* parent);

		void OnDrawerOpened() override;

		void PerformLayout() override;
		void OnCommand(const char* command) override;

	private:
		enum OptionsTab_t
		{
			OPT_CLIENT = 0,
			OPT_TOUCH,
			OPT_MOUSE,
			OPT_AUDIO,
			OPT_VOICE,
			OPT_VIDEO,
			OPT_MULTIPLAYER
		};

		void SetActiveTab(OptionsTab_t tab);

		CTouchButton* m_pTabClient = nullptr;
		CTouchButton* m_pTabTouch = nullptr;
		CTouchButton* m_pTabMouse = nullptr;
		CTouchButton* m_pTabAudio = nullptr;
		CTouchButton* m_pTabVoice = nullptr;
		CTouchButton* m_pTabVideo = nullptr;

		COptionsBaseTab* m_pClientPage = nullptr;
		COptionsBaseTab* m_pTouchPage = nullptr;
		COptionsBaseTab* m_pMousePage = nullptr;
		COptionsBaseTab* m_pAudioPage = nullptr;
		COptionsBaseTab* m_pVoicePage = nullptr;
		COptionsBaseTab* m_pVideoPage = nullptr;

		CTouchButton* m_pBtnApply = nullptr;

		OptionsTab_t m_ActiveTab = OPT_CLIENT;
	};
}

#endif // DRAWER_OPTIONS_H
