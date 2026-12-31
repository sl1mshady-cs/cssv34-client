#ifndef OPTIONS_TOUCH_TAB_H
#define OPTIONS_TOUCH_TAB_H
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
	class COptionsTabTouch : public COptionsBaseTab
	{
		DECLARE_CLASS_SIMPLE(COptionsTabTouch, COptionsBaseTab);

	public:
		COptionsTabTouch(vgui::Panel* parent);

		void OnTabOpened() override;
		void ApplyChanges() override;
		void PerformLayout() override;
		void OnCommand(const char* command) override;
		void OnMouseWheeled(int delta) override;

		MESSAGE_FUNC(OnSliderMoved, "ScrollBarSliderMoved");

	private:
		void UpdateEnabledStates();
		void LayoutScrollContent();

		vgui::ScrollBar* m_pScrollBar = nullptr;
		int m_nScrollOffset = 0;

		CTouchSegmentRow* m_pSegTouchEnable = nullptr;          // touch_enable (OFF / ON)
		CTouchSegmentRow* m_pSegTouchDraw = nullptr;            // touch_draw (OFF / ON)
		CTouchSliderRow* m_pSliderTouchSens = nullptr;          // touch_sensitivity
		CTouchSliderRow* m_pSliderTouchYaw = nullptr;           // touch_yaw
		CTouchSliderRow* m_pSliderTouchPitch = nullptr;         // touch_pitch
		CTouchSegmentRow* m_pSegTouchAccel = nullptr;           // touch_enable_accel (OFF / ON)
		CTouchSliderRow* m_pSliderTouchAccel = nullptr;         // touch_accel
		CTouchSegmentRow* m_pSegTouchReverse = nullptr;         // touch_reverse (OFF / ON)
		CTouchSegmentRow* m_pSegTouchFilter = nullptr;          // touch_filter (OFF / ON)
		CTouchSegmentRow* m_pSegTouchDynSpeed = nullptr;        // touch_dynamic_speed (OFF / ON)

		// Aim Assist
		CTouchSegmentRow* m_pSegAimAssist = nullptr;            // touch_aimassist (OFF / ON)
		CTouchSliderRow* m_pSliderAimAssistFov = nullptr;       // touch_aimassist_fov
		CTouchSliderRow* m_pSliderAimAssistFriction = nullptr;  // touch_aimassist_friction
		CTouchSliderRow* m_pSliderAimAssistMagnet = nullptr;    // touch_aimassist_magnet
	};
}

#endif // OPTIONS_TOUCH_TAB_H
