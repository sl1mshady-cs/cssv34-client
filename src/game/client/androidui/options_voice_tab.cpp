#include "cbase.h"
#include "options_voice_tab.h"

#include <vgui/ISurface.h>
#include <vgui/IScheme.h>
#include <vgui_controls/ScrollBar.h>
#include <tier1/convar.h>
#include <utlvector.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

namespace AndroidUI
{
	class CMicTestRow : public CCommandForwardPanel
	{
		DECLARE_CLASS_SIMPLE(CMicTestRow, CCommandForwardPanel);

	public:
		CMicTestRow(Panel* parent, const char* name, const wchar_t* btnText, const char* btnCmd, bool bShowThreshold)
			: BaseClass(parent, name), m_bShowThreshold(bShowThreshold)
		{
			SetPaintBackgroundEnabled(true);

			m_pBtn = new CTouchButton(this, "TestBtn", btnText, btnCmd);
			m_pBtn->SetAccentColor(Color(85, 195, 120, 255));
			m_pBtn->SetContentAlignment(Label::a_center);
		}

		void SetTestingState(bool bActive, const wchar_t* activeLabel, const wchar_t* idleLabel)
		{
			m_bActive = bActive;
			if (bActive)
			{
				m_pBtn->SetText(activeLabel);
				m_pBtn->SetAccentColor(Color(215, 75, 75, 255));
			}
			else
			{
				m_pBtn->SetText(idleLabel);
				m_pBtn->SetAccentColor(Color(85, 195, 120, 255));
				m_flLevel = 0.0f;
				m_bTriggered = false;
			}
			Repaint();
		}

		void SetLevelAndThreshold(float level, float threshold, bool bTriggered)
		{
			m_flLevel = clamp(level, 0.0f, 1.0f);
			m_flThreshold = clamp(threshold, 0.0f, 1.0f);
			m_bTriggered = bTriggered;
			Repaint();
		}

		void PerformLayout() override
		{
			BaseClass::PerformLayout();
			int w, h;
			GetSize(w, h);

			int pad = PropScale(6);
			int leftW = (w * 42) / 100 - pad;
			m_pBtn->SetBounds(pad, PropScale(4), max(110, leftW), h - PropScale(8));
		}

		void PaintBackground() override
		{
			int w, h;
			GetSize(w, h);

			surface()->DrawSetColor(18, 23, 33, 215);
			surface()->DrawFilledRect(0, 0, w, h);

			surface()->DrawSetColor(45, 58, 80, 140);
			surface()->DrawFilledRect(0, h - 1, w, h);
		}

		void Paint() override
		{
			BaseClass::Paint();

			int w, h;
			GetSize(w, h);

			int padR = PropScale(6);
			int rightW = (w * 56) / 100 - padR;
			int barX = w - padR - rightW;
			int barY = PropScale(6);
			int barH = h - PropScale(12);

			surface()->DrawSetColor(11, 15, 22, 245);
			surface()->DrawFilledRect(barX, barY, barX + rightW, barY + barH);

			surface()->DrawSetColor(55, 95, 160, 180);
			surface()->DrawOutlinedRect(barX, barY, barX + rightW, barY + barH);

			int innerW = rightW - PropScale(4);
			if (m_bActive && m_flLevel > 0.001f)
			{
				int fillW = clamp((int)(innerW * m_flLevel), 0, innerW);
				if (m_bShowThreshold)
				{
					if (m_bTriggered)
						surface()->DrawSetColor(85, 215, 120, 255);
					else
						surface()->DrawSetColor(95, 130, 175, 200);
				}
				else
				{
					surface()->DrawSetColor(85, 210, 115, 255);
				}
				surface()->DrawFilledRect(barX + PropScale(2), barY + PropScale(2),
					barX + PropScale(2) + fillW, barY + barH - PropScale(2));
			}

			if (m_bShowThreshold)
			{
				int threshX = barX + PropScale(2) + (int)(innerW * m_flThreshold);
				surface()->DrawSetColor(255, 195, 65, 255);
				surface()->DrawFilledRect(threshX - PropScale(1), barY + 1, threshX + PropScale(2), barY + barH - 1);
			}
		}

	private:
		CTouchButton* m_pBtn = nullptr;
		bool m_bShowThreshold = false;
		bool m_bActive = false;
		bool m_bTriggered = false;
		float m_flLevel = 0.0f;
		float m_flThreshold = 0.15f;
	};

	COptionsTabVoice::COptionsTabVoice(Panel* parent)
		: BaseClass(parent, "OptionsTabVoice")
	{
#if !defined( NO_VOICE )
		m_pVoiceTweak = engine ? engine->GetVoiceTweakAPI() : nullptr;
#endif

		m_pScrollBar = new ScrollBar(this, "VoiceScrollBar", true);
		m_pScrollBar->AddActionSignalTarget(this);

		const wchar_t* toggleOpts[2] = {
			LocalizeOrFallback("#AndroidUI_Off", L"OFF"),
			LocalizeOrFallback("#AndroidUI_On",  L"ON")
		};
		const wchar_t* codecOpts[2] = { L"OPUS", L"SPEEX" };

		m_pSegVoiceEnable = new CTouchSegmentRow(this, "SegVoiceEnable", LocalizeOrFallback("#AndroidUI_VoiceEnable", L"ENABLE VOICE CHAT"), toggleOpts, 2, 1);
		m_pSegVoiceCodec = new CTouchSegmentRow(this, "SegVoiceCodec", LocalizeOrFallback("#AndroidUI_VoiceCodec", L"VOICE CODEC"), codecOpts, 2, 0);
		m_pSegVoiceLoopback = new CTouchSegmentRow(this, "SegVoiceLoopback", LocalizeOrFallback("#AndroidUI_VoiceLoopback", L"VOICE LOOPBACK"), toggleOpts, 2, 0);
		m_pSliderReceiveVol = new CTouchSliderRow(this, "ReceiveVol", LocalizeOrFallback("#AndroidUI_VoiceReceiveVolume", L"VOICE RECEIVE VOLUME"), 0.0f, 1.0f, 0.05f, false);
		m_pSliderMicVol = new CTouchSliderRow(this, "MicVol", LocalizeOrFallback("#AndroidUI_VoiceTransmitVolume", L"MICROPHONE TRANSMIT VOLUME"), 0.0f, 100.0f, 1.0f, true);
		m_pSegMicBoost = new CTouchSegmentRow(this, "SegMicBoost", LocalizeOrFallback("#AndroidUI_VoiceMicBoost", L"MICROPHONE BOOST"), toggleOpts, 2, 0);

		m_pMicTestRow = new CMicTestRow(this, "MicTestRow", LocalizeOrFallback("#AndroidUI_TestMic", L"TEST MICROPHONE"), "ToggleTestMic", false);

		m_pSegVadEnable = new CTouchSegmentRow(this, "SegVadEnable", LocalizeOrFallback("#AndroidUI_VoiceVAD", L"VOICE ACTIVATION (VAD)"), toggleOpts, 2, 0);
		m_pSliderVadThreshold = new CTouchSliderRow(this, "VadThreshold", LocalizeOrFallback("#AndroidUI_VoiceVADThresh", L"VAD ACTIVATION THRESHOLD"), 0.0f, 1.0f, 0.05f, false);
		m_pVadTestRow = new CMicTestRow(this, "VadTestRow", LocalizeOrFallback("#AndroidUI_TestVAD", L"TEST VAD"), "ToggleTestVad", true);

		OnTabOpened();
	}

	COptionsTabVoice::~COptionsTabVoice()
	{
		if (m_bVoiceTesting)
		{
			EndTestMicrophone();
		}
	}

	void COptionsTabVoice::OnTabOpened()
	{
		ConVarRef cvEnable("voice_modenable");
		if (cvEnable.IsValid())
			m_pSegVoiceEnable->SetSelectedIndex(cvEnable.GetBool() ? 1 : 0);

		ConVarRef cvCodec("sv_voicecodec");
		if (cvCodec.IsValid() && !Q_stricmp(cvCodec.GetString(), "vaudio_speex"))
			m_pSegVoiceCodec->SetSelectedIndex(1);
		else
			m_pSegVoiceCodec->SetSelectedIndex(0);

		ConVarRef cvLoopback("voice_loopback");
		if (cvLoopback.IsValid())
			m_pSegVoiceLoopback->SetSelectedIndex(cvLoopback.GetBool() ? 1 : 0);

		ConVarRef cvScale("voice_scale");
		if (cvScale.IsValid())
			m_pSliderReceiveVol->SetValue(cvScale.GetFloat());

		if (m_pVoiceTweak)
		{
			float micVol = m_pVoiceTweak->GetControlFloat(MicrophoneVolume);
			m_pSliderMicVol->SetValue(roundf(micVol * 100.0f));

			float fBoost = m_pVoiceTweak->GetControlFloat(MicBoost);
			m_pSegMicBoost->SetSelectedIndex((fBoost > 0.5f) ? 1 : 0);

			float fVadEn = m_pVoiceTweak->GetControlFloat(VoiceVADEnable);
			m_pSegVadEnable->SetSelectedIndex((fVadEn > 0.5f) ? 1 : 0);

			float fVadThresh = m_pVoiceTweak->GetControlFloat(VoiceVADThreshold);
			m_pSliderVadThreshold->SetValue(clamp(fVadThresh, 0.0f, 1.0f));
		}

		LayoutScrollContent();
	}

	void COptionsTabVoice::ApplyChanges()
	{
		ConVarRef cvEnable("voice_modenable");
		if (cvEnable.IsValid())
			cvEnable.SetValue(m_pSegVoiceEnable->GetSelectedIndex());

		ConVarRef cvCodec("sv_voicecodec");
		if (cvCodec.IsValid())
			cvCodec.SetValue((m_pSegVoiceCodec->GetSelectedIndex() == 1) ? "vaudio_speex" : "vaudio_opus");

		ConVarRef cvLoopback("voice_loopback");
		if (cvLoopback.IsValid())
			cvLoopback.SetValue(m_pSegVoiceLoopback->GetSelectedIndex());

		ConVarRef cvScale("voice_scale");
		if (cvScale.IsValid())
			cvScale.SetValue(m_pSliderReceiveVol->GetValue());

		if (m_pVoiceTweak)
		{
			int nMic = clamp(static_cast<int>(roundf(m_pSliderMicVol->GetValue())), 0, 100);
			m_pVoiceTweak->SetControlFloat(MicrophoneVolume, (float)nMic / 100.0f);
			m_pVoiceTweak->SetControlFloat(MicBoost, (m_pSegMicBoost->GetSelectedIndex() == 1) ? 1.0f : 0.0f);

			m_pVoiceTweak->SetControlFloat(VoiceVADEnable, (m_pSegVadEnable->GetSelectedIndex() == 1) ? 1.0f : 0.0f);
			m_pVoiceTweak->SetControlFloat(VoiceVADThreshold, m_pSliderVadThreshold->GetValue());
		}
	}

	void COptionsTabVoice::PerformLayout()
	{
		BaseClass::PerformLayout();
		LayoutScrollContent();
	}

	void COptionsTabVoice::LayoutScrollContent()
	{
		int w, h;
		GetSize(w, h);

		int sbW = PropScale(20);
		int contentW = w - sbW - PropScale(6);
		int rowH = PropScale(44);
		int gapY = PropScale(4);

		bool bVoiceOn = (m_pSegVoiceEnable->GetSelectedIndex() == 1);
		bool bHasTweak = (m_pVoiceTweak != nullptr) && bVoiceOn;
		bool bVadOn = bHasTweak && (m_pSegVadEnable->GetSelectedIndex() == 1);

		m_pSegVoiceCodec->SetVisible(bVoiceOn);
		m_pSegVoiceLoopback->SetVisible(bVoiceOn);
		m_pSliderReceiveVol->SetVisible(bVoiceOn);

		m_pSliderMicVol->SetVisible(bHasTweak);
		m_pSegMicBoost->SetVisible(bHasTweak);
		m_pMicTestRow->SetVisible(bHasTweak);

		m_pSegVadEnable->SetVisible(bHasTweak);
		m_pSliderVadThreshold->SetVisible(bVadOn);
		m_pVadTestRow->SetVisible(bVadOn);

		CUtlVector<Panel*> rows;
		rows.AddToTail(m_pSegVoiceEnable);
		if (bVoiceOn)
		{
			rows.AddToTail(m_pSegVoiceCodec);
			rows.AddToTail(m_pSegVoiceLoopback);
			rows.AddToTail(m_pSliderReceiveVol);
		}

		if (bHasTweak)
		{
			rows.AddToTail(m_pSliderMicVol);
			rows.AddToTail(m_pSegMicBoost);
			rows.AddToTail(m_pMicTestRow);
			rows.AddToTail(m_pSegVadEnable);
			if (bVadOn)
			{
				rows.AddToTail(m_pSliderVadThreshold);
				rows.AddToTail(m_pVadTestRow);
			}
		}

		int totalH = rows.Count() * rowH + max(0, rows.Count() - 1) * gapY;
		int maxScroll = max(0, totalH - h);
		m_nScrollOffset = clamp(m_nScrollOffset, 0, maxScroll);

		m_pScrollBar->SetBounds(w - sbW, 0, sbW, h);
		m_pScrollBar->SetRange(0, totalH);
		m_pScrollBar->SetRangeWindow(h);
		m_pScrollBar->SetButtonPressedScrollValue(rowH + gapY);
		m_pScrollBar->SetVisible(maxScroll > 0);

		for (int i = 0; i < rows.Count(); ++i)
		{
			int y = i * (rowH + gapY) - m_nScrollOffset;
			rows[i]->SetBounds(0, y, contentW, rowH);
		}
	}

	void COptionsTabVoice::OnThink()
	{
		BaseClass::OnThink();

		if (m_bVoiceTesting && m_pVoiceTweak)
		{
			if (!m_pVoiceTweak->IsStillTweaking())
			{
				EndTestMicrophone();
				return;
			}

			float rawLevel = clamp(m_pVoiceTweak->GetControlFloat(SpeakingVolume), 0.0f, 1.0f);

			float dt = clamp(gpGlobals->frametime, 0.001f, 0.1f);
			float rate = (rawLevel > m_flSmoothedLevel) ? 28.0f : 10.0f;
			float alpha = 1.0f - expf(-rate * dt);
			m_flSmoothedLevel += (rawLevel - m_flSmoothedLevel) * alpha;

			float thresh = m_pSliderVadThreshold->GetValue();
			if (m_bTestingVad)
			{
				bool bVadTriggered = (m_pVoiceTweak->GetControlFloat(VoiceVADActive) > 0.5f);
				m_pVadTestRow->SetLevelAndThreshold(m_flSmoothedLevel, thresh, bVadTriggered);
			}
			else
			{
				m_pMicTestRow->SetLevelAndThreshold(m_flSmoothedLevel, 0.0f, false);
			}
		}
		else
		{
			m_pVadTestRow->SetLevelAndThreshold(0.0f, m_pSliderVadThreshold->GetValue(), false);
		}
	}

	void COptionsTabVoice::OnMouseWheeled(int delta)
	{
		if (m_pScrollBar && m_pScrollBar->IsVisible())
		{
			int step = PropScale(48);
			m_pScrollBar->SetValue(m_pScrollBar->GetValue() - delta * step);
			return;
		}
		BaseClass::OnMouseWheeled(delta);
	}

	void COptionsTabVoice::OnSliderMoved()
	{
		if (m_pScrollBar)
		{
			m_nScrollOffset = m_pScrollBar->GetValue();
			LayoutScrollContent();
		}
	}

	void COptionsTabVoice::OnCommand(const char* command)
	{
		if (!Q_stricmp(command, "OptionChanged"))
		{
			ConVarRef cvCodec("sv_voicecodec");
			if (cvCodec.IsValid())
				cvCodec.SetValue((m_pSegVoiceCodec->GetSelectedIndex() == 1) ? "vaudio_speex" : "vaudio_opus");

			ConVarRef cvLoopback("voice_loopback");
			if (cvLoopback.IsValid())
				cvLoopback.SetValue(m_pSegVoiceLoopback->GetSelectedIndex());

			if (m_pVoiceTweak)
			{
				m_pVoiceTweak->SetControlFloat(VoiceVADThreshold, m_pSliderVadThreshold->GetValue());
			}
			LayoutScrollContent();
			return;
		}
		if (!Q_stricmp(command, "ToggleTestMic"))
		{
			bool bWasMicTest = (m_bVoiceTesting && !m_bTestingVad);
			EndTestMicrophone();
			if (!bWasMicTest)
				StartTestMicrophone(false);
			return;
		}
		if (!Q_stricmp(command, "ToggleTestVad"))
		{
			bool bWasVadTest = (m_bVoiceTesting && m_bTestingVad);
			EndTestMicrophone();
			if (!bWasVadTest)
				StartTestMicrophone(true);
			return;
		}

		BaseClass::OnCommand(command);
	}

	void COptionsTabVoice::StartTestMicrophone(bool bVadTestOnly)
	{
		if (!m_pVoiceTweak || m_bVoiceTesting)
			return;

		ApplyChanges();
		m_pVoiceTweak->SetControlFloat(VoiceVADTestOnly, bVadTestOnly ? 1.0f : 0.0f);

		if (m_pVoiceTweak->StartVoiceTweakMode())
		{
			m_bVoiceTesting = true;
			m_bTestingVad = bVadTestOnly;
			m_flSmoothedLevel = 0.0f;

			if (bVadTestOnly)
			{
				m_pVadTestRow->SetTestingState(true,
					LocalizeOrFallback("#AndroidUI_StopTest", L"STOP TEST"),
					LocalizeOrFallback("#AndroidUI_TestVAD", L"TEST VAD"));
			}
			else
			{
				m_pMicTestRow->SetTestingState(true,
					LocalizeOrFallback("#AndroidUI_StopTest", L"STOP TEST"),
					LocalizeOrFallback("#AndroidUI_TestMic", L"TEST MICROPHONE"));
			}
		}
		else
		{
			m_pVoiceTweak->SetControlFloat(VoiceVADTestOnly, 0.0f);
		}
	}

	void COptionsTabVoice::EndTestMicrophone()
	{
		if (!m_pVoiceTweak || !m_bVoiceTesting)
			return;

		if (m_pVoiceTweak->IsStillTweaking())
		{
			m_pVoiceTweak->EndVoiceTweakMode();
		}
		m_pVoiceTweak->SetControlFloat(VoiceVADTestOnly, 0.0f);

		m_bVoiceTesting = false;
		m_bTestingVad = false;
		m_flSmoothedLevel = 0.0f;

		m_pMicTestRow->SetTestingState(false,
			LocalizeOrFallback("#AndroidUI_StopTest", L"STOP TEST"),
			LocalizeOrFallback("#AndroidUI_TestMic", L"TEST MICROPHONE"));
		m_pVadTestRow->SetTestingState(false,
			LocalizeOrFallback("#AndroidUI_StopTest", L"STOP TEST"),
			LocalizeOrFallback("#AndroidUI_TestVAD", L"TEST VAD"));
	}
}
