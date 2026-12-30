#ifndef OPTIONS_VOICE_TAB_H
#define OPTIONS_VOICE_TAB_H
#ifdef _WIN32
#pragma once
#endif

#include "options_base_tab.h"
#include "ivoicetweak.h"

namespace vgui
{
	class ScrollBar;
}

namespace AndroidUI
{
	class CMicTestRow;

	class COptionsTabVoice : public COptionsBaseTab
	{
		DECLARE_CLASS_SIMPLE(COptionsTabVoice, COptionsBaseTab);

	public:
		COptionsTabVoice(vgui::Panel* parent);
		~COptionsTabVoice() override;

		void OnTabOpened() override;
		void ApplyChanges() override;

		void PerformLayout() override;
		void OnThink() override;
		void OnCommand(const char* command) override;
		void OnMouseWheeled(int delta) override;

		MESSAGE_FUNC(OnSliderMoved, "ScrollBarSliderMoved");

	private:
		void StartTestMicrophone(bool bVadTestOnly);
		void EndTestMicrophone();
		void LayoutScrollContent();

		IVoiceTweak* m_pVoiceTweak = nullptr;

		vgui::ScrollBar* m_pScrollBar = nullptr;
		int m_nScrollOffset = 0;

		CTouchSegmentRow* m_pSegVoiceEnable = nullptr;
		CTouchSegmentRow* m_pSegVoiceCodec = nullptr;
		CTouchSegmentRow* m_pSegVoiceLoopback = nullptr;
		CTouchSliderRow* m_pSliderReceiveVol = nullptr;
		CTouchSliderRow* m_pSliderMicVol = nullptr;
		CTouchSegmentRow* m_pSegMicBoost = nullptr;

		CMicTestRow* m_pMicTestRow = nullptr;

		CTouchSegmentRow* m_pSegVadEnable = nullptr;
		CTouchSliderRow* m_pSliderVadThreshold = nullptr;
		CMicTestRow* m_pVadTestRow = nullptr;

		bool m_bVoiceTesting = false;
		bool m_bTestingVad = false;
		float m_flSmoothedLevel = 0.0f;
	};
}

#endif // OPTIONS_VOICE_TAB_H
