#ifndef OPTIONS_TAB_AUDIO_H
#define OPTIONS_TAB_AUDIO_H
#ifdef _WIN32
#pragma once
#endif

#include "options_base_tab.h"

namespace vgui
{
	class ScrollBar;
}

namespace AndroidUI
{
	class COptionsTabAudio : public COptionsBaseTab
	{
		DECLARE_CLASS_SIMPLE( COptionsTabAudio, COptionsBaseTab );

	public:
		COptionsTabAudio( vgui::Panel *parent );

		void OnTabOpened() override;
		void ApplyChanges() override;
		void PerformLayout() override;
		void OnCommand( const char *command ) override;
		void OnMouseWheeled( int delta ) override;

		MESSAGE_FUNC( OnSliderMoved, "ScrollBarSliderMoved" );

	private:
		void UpdateStepperLabels();
		void LayoutScrollContent();

		vgui::ScrollBar *m_pScrollBar = nullptr;
		int m_nScrollOffset = 0;

		CTouchSliderRow *m_pSliderSfxVolume = nullptr;     // volume
		CTouchSliderRow *m_pSliderMusicVolume = nullptr;   // Snd_MusicVolume
		CTouchSegmentRow *m_pSegSoundQuality = nullptr;    // LOW / MEDIUM / HIGH
		CTouchStepperRow *m_pStepSpeakers = nullptr;       // < HEADPHONES / 2 / 4 / 5.1 / 7.1 >
		CTouchSegmentRow *m_pSegCaptions = nullptr;        // NONE / SUBTITLES & SFX / SUBTITLES
		CTouchSegmentRow *m_pSegMuteLoseFocus = nullptr;   // OFF / ON

		int m_nSpeakersIdx = 0; // 0=Headphones(0), 1=2Speakers(2), 2=4(4), 3=5.1(5), 4=7.1(7)
	};
}

#endif // OPTIONS_TAB_AUDIO_H
