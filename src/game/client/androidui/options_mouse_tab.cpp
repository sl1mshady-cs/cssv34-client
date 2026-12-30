#include "cbase.h"
#include "options_mouse_tab.h"
#include <vgui_controls/ScrollBar.h>
#include <tier1/convar.h>
#include <utlvector.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

namespace AndroidUI
{
	COptionsTabMouse::COptionsTabMouse(Panel* parent)
		: BaseClass(parent, "OptionsTabMouse")
	{
		m_pScrollBar = new ScrollBar(this, "MouseScrollBar", true);
		m_pScrollBar->AddActionSignalTarget(this);

		const wchar_t* toggleOpts[2] = {
			LocalizeOrFallback("#AndroidUI_Off", L"OFF"),
			LocalizeOrFallback("#AndroidUI_On",  L"ON")
		};

		m_pSliderSensitivity = new CTouchSliderRow(this, "MouseSens", LocalizeOrFallback("#AndroidUI_MouseSensitivity", L"MOUSE SENSITIVITY"), 0.1f, 6.0f, 0.1f, false);
		m_pSegReverseMouse = new CTouchSegmentRow(this, "ReverseMouse", LocalizeOrFallback("#AndroidUI_MouseInvert", L"REVERSE MOUSE (m_pitch)"), toggleOpts, 2, 0);
		m_pSegMouseFilter = new CTouchSegmentRow(this, "MouseFilter", LocalizeOrFallback("#AndroidUI_MouseFilter", L"MOUSE FILTER (m_filter)"), toggleOpts, 2, 0);
		m_pSegMouseRaw = new CTouchSegmentRow(this, "MouseRaw", LocalizeOrFallback("#AndroidUI_MouseRaw", L"RAW MOUSE INPUT"), toggleOpts, 2, 1);
		m_pSegMouseAccel = new CTouchSegmentRow(this, "MouseAccel", LocalizeOrFallback("#AndroidUI_MouseAcceleration", L"MOUSE ACCELERATION"), toggleOpts, 2, 0);
		m_pSliderMouseAccelExp = new CTouchSliderRow(this, "MouseAccExp", LocalizeOrFallback("#AndroidUI_MouseAccelerationExponent", L"MOUSE ACCEL EXPONENT"), 1.0f, 1.4f, 0.05f, false);

		m_pSegJoystick = new CTouchSegmentRow(this, "Joystick", LocalizeOrFallback("#AndroidUI_Joystick", L"GAMEPAD / JOYSTICK"), toggleOpts, 2, 0);
		m_pSegJoySouthpaw = new CTouchSegmentRow(this, "JoySouthpaw", LocalizeOrFallback("#AndroidUI_JoystickSouthpaw", L"JOYSTICK SOUTHPAW STICKS"), toggleOpts, 2, 0);
		m_pSegReverseJoy = new CTouchSegmentRow(this, "ReverseJoy", LocalizeOrFallback("#AndroidUI_ReverseJoystick", L"REVERSE JOYSTICK PITCH"), toggleOpts, 2, 0);
		m_pSliderJoyYawSens = new CTouchSliderRow(this, "JoyYawSens", LocalizeOrFallback("#AndroidUI_JoystickYawSensitivity", L"JOYSTICK YAW SPEED"), 0.5f, 7.0f, 0.1f, false);
		m_pSliderJoyPitchSens = new CTouchSliderRow(this, "JoyPitchSens", LocalizeOrFallback("#AndroidUI_JoystickPitchSensitivity", L"JOYSTICK PITCH SPEED"), 0.5f, 7.0f, 0.1f, false);

		OnTabOpened();
	}

	void COptionsTabMouse::OnTabOpened()
	{
		ConVarRef cvSens("sensitivity");
		if (cvSens.IsValid()) m_pSliderSensitivity->SetValue(cvSens.GetFloat());

		ConVarRef cvPitch("m_pitch");
		if (cvPitch.IsValid()) m_pSegReverseMouse->SetSelectedIndex((cvPitch.GetFloat() < 0.0f) ? 1 : 0);

		ConVarRef cvFilter("m_filter");
		if (cvFilter.IsValid()) m_pSegMouseFilter->SetSelectedIndex(cvFilter.GetBool() ? 1 : 0);

		ConVarRef cvRaw("m_rawinput");
		if (cvRaw.IsValid()) m_pSegMouseRaw->SetSelectedIndex(cvRaw.GetBool() ? 1 : 0);

		ConVarRef cvAccel("m_customaccel");
		if (cvAccel.IsValid()) m_pSegMouseAccel->SetSelectedIndex((cvAccel.GetInt() != 0) ? 1 : 0);

		ConVarRef cvAccExp("m_customaccel_exponent");
		if (cvAccExp.IsValid()) m_pSliderMouseAccelExp->SetValue(cvAccExp.GetFloat());

		ConVarRef cvJoy("joystick");
		if (cvJoy.IsValid()) m_pSegJoystick->SetSelectedIndex(cvJoy.GetBool() ? 1 : 0);

		ConVarRef cvSouth("joy_movement_stick");
		if (cvSouth.IsValid()) m_pSegJoySouthpaw->SetSelectedIndex(cvSouth.GetBool() ? 1 : 0);

		ConVarRef cvInvJoy("joy_inverty");
		if (cvInvJoy.IsValid()) m_pSegReverseJoy->SetSelectedIndex(cvInvJoy.GetBool() ? 1 : 0);

		ConVarRef cvJoyYaw("joy_yawsensitivity");
		if (cvJoyYaw.IsValid()) m_pSliderJoyYawSens->SetValue(fabsf(cvJoyYaw.GetFloat()));

		ConVarRef cvJoyPitch("joy_pitchsensitivity");
		if (cvJoyPitch.IsValid()) m_pSliderJoyPitchSens->SetValue(fabsf(cvJoyPitch.GetFloat()));

		LayoutScrollContent();
	}

	void COptionsTabMouse::ApplyChanges()
	{
		ConVarRef cvSens("sensitivity");
		if (cvSens.IsValid()) cvSens.SetValue(m_pSliderSensitivity->GetValue());

		ConVarRef cvPitch("m_pitch");
		if (cvPitch.IsValid())
		{
			float absPitch = fabsf(cvPitch.GetFloat());
			if (absPitch < 0.0001f)
				absPitch = 0.022f;
			cvPitch.SetValue((m_pSegReverseMouse->GetSelectedIndex() == 1) ? -absPitch : absPitch);
		}

		ConVarRef cvFilter("m_filter");
		if (cvFilter.IsValid()) cvFilter.SetValue(m_pSegMouseFilter->GetSelectedIndex());

		ConVarRef cvRaw("m_rawinput");
		if (cvRaw.IsValid()) cvRaw.SetValue(m_pSegMouseRaw->GetSelectedIndex());

		ConVarRef cvAccel("m_customaccel");
		if (cvAccel.IsValid()) cvAccel.SetValue((m_pSegMouseAccel->GetSelectedIndex() == 1) ? 3 : 0);

		ConVarRef cvAccExp("m_customaccel_exponent");
		if (cvAccExp.IsValid()) cvAccExp.SetValue(m_pSliderMouseAccelExp->GetValue());

		ConVarRef cvJoy("joystick");
		if (cvJoy.IsValid()) cvJoy.SetValue(m_pSegJoystick->GetSelectedIndex());

		ConVarRef cvSouth("joy_movement_stick");
		if (cvSouth.IsValid()) cvSouth.SetValue(m_pSegJoySouthpaw->GetSelectedIndex());

		ConVarRef cvInvJoy("joy_inverty");
		if (cvInvJoy.IsValid()) cvInvJoy.SetValue(m_pSegReverseJoy->GetSelectedIndex());

		ConVarRef cvJoyYaw("joy_yawsensitivity");
		if (cvJoyYaw.IsValid()) cvJoyYaw.SetValue(-m_pSliderJoyYawSens->GetValue());

		ConVarRef cvJoyPitch("joy_pitchsensitivity");
		if (cvJoyPitch.IsValid()) cvJoyPitch.SetValue(m_pSliderJoyPitchSens->GetValue());

		engine->ClientCmd_Unrestricted("joyadvancedupdate\n");
	}

	void COptionsTabMouse::PerformLayout()
	{
		BaseClass::PerformLayout();
		LayoutScrollContent();
	}

	void COptionsTabMouse::LayoutScrollContent()
	{
		int w, h;
		GetSize(w, h);

		int sbW = PropScale(20);
		int contentW = w - sbW - PropScale(6);
		int rowH = PropScale(44);
		int gapY = PropScale(4);

		bool bAccel = (m_pSegMouseAccel->GetSelectedIndex() == 1);
		bool bJoy = (m_pSegJoystick->GetSelectedIndex() == 1);

		m_pSliderMouseAccelExp->SetVisible(bAccel);
		m_pSegJoySouthpaw->SetVisible(bJoy);
		m_pSegReverseJoy->SetVisible(bJoy);
		m_pSliderJoyYawSens->SetVisible(bJoy);
		m_pSliderJoyPitchSens->SetVisible(bJoy);

		CUtlVector<Panel*> rows;
		rows.AddToTail(m_pSliderSensitivity);
		rows.AddToTail(m_pSegReverseMouse);
		rows.AddToTail(m_pSegMouseFilter);
		rows.AddToTail(m_pSegMouseRaw);
		rows.AddToTail(m_pSegMouseAccel);
		if (bAccel)
			rows.AddToTail(m_pSliderMouseAccelExp);
		rows.AddToTail(m_pSegJoystick);
		if (bJoy)
		{
			rows.AddToTail(m_pSegJoySouthpaw);
			rows.AddToTail(m_pSegReverseJoy);
			rows.AddToTail(m_pSliderJoyYawSens);
			rows.AddToTail(m_pSliderJoyPitchSens);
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

	void COptionsTabMouse::OnMouseWheeled(int delta)
	{
		if (m_pScrollBar && m_pScrollBar->IsVisible())
		{
			int step = PropScale(48);
			m_pScrollBar->SetValue(m_pScrollBar->GetValue() - delta * step);
			return;
		}
		BaseClass::OnMouseWheeled(delta);
	}

	void COptionsTabMouse::OnSliderMoved()
	{
		if (m_pScrollBar)
		{
			m_nScrollOffset = m_pScrollBar->GetValue();
			LayoutScrollContent();
		}
	}

	void COptionsTabMouse::OnCommand(const char* command)
	{
		if (!Q_stricmp(command, "OptionChanged"))
		{
			LayoutScrollContent();
			return;
		}
		BaseClass::OnCommand(command);
	}
}
