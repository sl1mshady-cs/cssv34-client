#ifndef OPTIONS_TAB_VIDEO_H
#define OPTIONS_TAB_VIDEO_H
#ifdef _WIN32
#pragma once
#endif

#include "options_base_tab.h"
#include <utlvector.h>

namespace vgui
{
	class ComboBox;
	class Label;
	class ScrollBar;
}

namespace AndroidUI
{
	class COptionsTabVideo : public COptionsBaseTab
	{
		DECLARE_CLASS_SIMPLE(COptionsTabVideo, COptionsBaseTab);

	public:
		COptionsTabVideo(vgui::Panel* parent);

		void OnTabOpened() override;
		void ApplyChanges() override;

		void ApplySchemeSettings(vgui::IScheme* pScheme) override;
		void PerformLayout() override;
		void OnCommand(const char* command) override;
		void OnMouseWheeled(int delta) override;

		MESSAGE_FUNC(OnSliderMoved, "ScrollBarSliderMoved");

	private:
		struct VideoModeItem_t
		{
			int width;
			int height;
		};

		struct AAModeItem_t
		{
			int samples;
			int quality;
			const wchar_t* label;
		};

		void PrepareResolutionList();
		void BuildAAModesList();
		void SelectPresetIndex(int presetIdx);
		void UpdateStepperLabels();
		void LayoutScrollContent();

		vgui::ScrollBar* m_pScrollBar = nullptr;
		int m_nScrollOffset = 0;

		CTouchStepperRow* m_pStepAspectRatio = nullptr;
		vgui::EditablePanel* m_pResComboRow = nullptr;
		vgui::Label* m_pLblResCombo = nullptr;
		vgui::ComboBox* m_pModeCombo = nullptr;
		CTouchStepperRow* m_pStepWindowed = nullptr;

		CTouchSegmentRow* m_pSegResolution = nullptr;

		CTouchSegmentRow* m_pSegShaderDetail = nullptr;
		CTouchSegmentRow* m_pSegTextureDetail = nullptr;
		CTouchSegmentRow* m_pSegModelDetail = nullptr;
		CTouchSegmentRow* m_pSegShadowDetail = nullptr;
		CTouchSegmentRow* m_pSegWaterDetail = nullptr;

		CTouchStepperRow* m_pStepAntialiasing = nullptr;
		CTouchStepperRow* m_pStepFiltering = nullptr;
		CTouchStepperRow* m_pStepHDR = nullptr;

		CTouchSliderRow* m_pSliderGamma = nullptr;
		CTouchSegmentRow* m_pSegVSync = nullptr;
		CTouchSegmentRow* m_pSegMulticore = nullptr;
		CTouchSegmentRow* m_pSegColorCorrection = nullptr;
		CTouchSegmentRow* m_pSegMotionBlur = nullptr;

		CUtlVector<VideoModeItem_t> m_VideoModes;
		CUtlVector<AAModeItem_t> m_AAModes;

		int m_nAspectMode = 0;
		bool m_bHasAspect[3] = { true, false, false };
		int m_nSelectedModeIdx = -1;
		bool m_bWindowed = false;

		int m_nFilterIdx = 1;
		int m_nAAIdx = 0;
		int m_nHDRIdx = 0;
	};
}

#endif // OPTIONS_TAB_VIDEO_H
