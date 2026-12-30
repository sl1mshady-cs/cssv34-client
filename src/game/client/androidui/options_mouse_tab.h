#ifndef OPTIONS_TAB_MOUSE_H
#define OPTIONS_TAB_MOUSE_H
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
	class COptionsTabMouse : public COptionsBaseTab
	{
		DECLARE_CLASS_SIMPLE( COptionsTabMouse, COptionsBaseTab );

	public:
		COptionsTabMouse( vgui::Panel *parent );

		void OnTabOpened() override;
		void ApplyChanges() override;
		void PerformLayout() override;
		void OnCommand( const char *command ) override;
		void OnMouseWheeled( int delta ) override;

		MESSAGE_FUNC( OnSliderMoved, "ScrollBarSliderMoved" );

	private:
		void LayoutScrollContent();

		vgui::ScrollBar *m_pScrollBar = nullptr;
		int m_nScrollOffset = 0;

		CTouchSliderRow *m_pSliderSensitivity = nullptr;   // sensitivity (0.1 - 6.0)
		CTouchSegmentRow *m_pSegReverseMouse = nullptr;    // m_pitch < 0 (OFF / ON)
		CTouchSegmentRow *m_pSegMouseFilter = nullptr;     // m_filter (OFF / ON)
		CTouchSegmentRow *m_pSegMouseRaw = nullptr;        // m_rawinput (OFF / ON)
		CTouchSegmentRow *m_pSegMouseAccel = nullptr;      // m_customaccel (OFF / ON)
		CTouchSliderRow *m_pSliderMouseAccelExp = nullptr; // m_customaccel_exponent (1.0 - 1.4)

		CTouchSegmentRow *m_pSegJoystick = nullptr;        // joystick (OFF / ON)
		CTouchSegmentRow *m_pSegJoySouthpaw = nullptr;     // joy_movement_stick (OFF / ON)
		CTouchSegmentRow *m_pSegReverseJoy = nullptr;      // joy_inverty (OFF / ON)
		CTouchSliderRow *m_pSliderJoyYawSens = nullptr;    // joy_yawsensitivity
		CTouchSliderRow *m_pSliderJoyPitchSens = nullptr;  // joy_pitchsensitivity
	};
}

#endif // OPTIONS_TAB_MOUSE_H
