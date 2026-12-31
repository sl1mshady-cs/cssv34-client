#include "cbase.h"
#include "options_touch_tab.h"
#include <vgui_controls/ScrollBar.h>
#include <tier1/convar.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

namespace AndroidUI
{
	COptionsTabTouch::COptionsTabTouch(Panel* parent)
		: BaseClass(parent, "OptionsTabTouch")
	{
		m_pScrollBar = new ScrollBar(this, "TouchScrollBar", true);
		m_pScrollBar->AddActionSignalTarget(this);

		const wchar_t* toggleOpts[2] = {
			LocalizeOrFallback("#AndroidUI_Off", L"OFF"),
			LocalizeOrFallback("#AndroidUI_On",  L"ON")
		};

		m_pSegTouchEnable = new CTouchSegmentRow(this, "SegTouchEnable", LocalizeOrFallback("#AndroidUI_TouchControls", L"TOUCH CONTROLS"), toggleOpts, 2, 1);
		m_pSegTouchDraw = new CTouchSegmentRow(this, "SegTouchDraw", LocalizeOrFallback("#AndroidUI_TouchDraw", L"DRAW TOUCH OVERLAY"), toggleOpts, 2, 1);
		m_pSliderTouchSens = new CTouchSliderRow(this, "TouchSens", LocalizeOrFallback("#AndroidUI_TouchSens", L"TOUCH SENSITIVITY"), 0.1f, 6.0f, 0.1f, false);
		m_pSliderTouchYaw = new CTouchSliderRow(this, "TouchYaw", LocalizeOrFallback("#AndroidUI_TouchYaw", L"TOUCH YAW SPEED"), 50.0f, 300.0f, 5.0f, true);
		m_pSliderTouchPitch = new CTouchSliderRow(this, "TouchPitch", LocalizeOrFallback("#AndroidUI_TouchPitch", L"TOUCH PITCH SPEED"), 50.0f, 300.0f, 5.0f, true);
		m_pSegTouchAccel = new CTouchSegmentRow(this, "SegTouchAccel", LocalizeOrFallback("#AndroidUI_TouchAccel", L"TOUCH ACCELERATION"), toggleOpts, 2, 0);
		m_pSliderTouchAccel = new CTouchSliderRow(this, "TouchAccExp", LocalizeOrFallback("#AndroidUI_TouchAccelExp", L"TOUCH ACCEL EXPONENT"), 1.0f, 1.5f, 0.05f, false);
		m_pSegTouchReverse = new CTouchSegmentRow(this, "SegTouchReverse", LocalizeOrFallback("#AndroidUI_TouchReverse", L"REVERSE TOUCH LOOK"), toggleOpts, 2, 0);
		m_pSegTouchFilter = new CTouchSegmentRow(this, "SegTouchFilter", LocalizeOrFallback("#AndroidUI_TouchFilter", L"TOUCH SMOOTHING FILTER"), toggleOpts, 2, 0);
		m_pSegTouchDynSpeed = new CTouchSegmentRow(this, "SegTouchDynSpeed", LocalizeOrFallback("#AndroidUI_TouchDynamicSpeed", L"DYNAMIC MOVE SPEED"), toggleOpts, 2, 0);

		m_pSegAimAssist = new CTouchSegmentRow(this, "SegAimAssist", LocalizeOrFallback("#AndroidUI_TouchAimAssist", L"TOUCH AIM ASSIST"), toggleOpts, 2, 1);
		m_pSliderAimAssistFov = new CTouchSliderRow(this, "AimAssistFov", LocalizeOrFallback("#AndroidUI_TouchAimAssistFov", L"AIM ASSIST FOV"), 1.0f, 20.0f, 0.5f, false);
		m_pSliderAimAssistFriction = new CTouchSliderRow(this, "AimAssistFriction", LocalizeOrFallback("#AndroidUI_TouchAimAssistFriction", L"AIM ASSIST FRICTION"), 0.1f, 1.0f, 0.05f, false);
		m_pSliderAimAssistMagnet = new CTouchSliderRow(this, "AimAssistMagnet", LocalizeOrFallback("#AndroidUI_TouchAimAssistMagnet", L"AIM ASSIST MAGNETISM"), 0.0f, 1.0f, 0.05f, false);

		OnTabOpened();
	}

	void COptionsTabTouch::OnTabOpened()
	{
		ConVarRef cvEnable("touch_enable");
		if (cvEnable.IsValid()) m_pSegTouchEnable->SetSelectedIndex(cvEnable.GetBool() ? 1 : 0);

		ConVarRef cvDraw("touch_draw");
		if (cvDraw.IsValid()) m_pSegTouchDraw->SetSelectedIndex(cvDraw.GetBool() ? 1 : 0);

		ConVarRef cvSens("touch_sensitivity");
		if (cvSens.IsValid()) m_pSliderTouchSens->SetValue(cvSens.GetFloat());

		ConVarRef cvYaw("touch_yaw");
		if (cvYaw.IsValid()) m_pSliderTouchYaw->SetValue(cvYaw.GetFloat());

		ConVarRef cvPitch("touch_pitch");
		if (cvPitch.IsValid()) m_pSliderTouchPitch->SetValue(cvPitch.GetFloat());

		ConVarRef cvAccEn("touch_enable_accel");
		if (cvAccEn.IsValid()) m_pSegTouchAccel->SetSelectedIndex(cvAccEn.GetBool() ? 1 : 0);

		ConVarRef cvAcc("touch_accel");
		if (cvAcc.IsValid()) m_pSliderTouchAccel->SetValue(cvAcc.GetFloat());

		ConVarRef cvRev("touch_reverse");
		if (cvRev.IsValid()) m_pSegTouchReverse->SetSelectedIndex(cvRev.GetBool() ? 1 : 0);

		ConVarRef cvFlt("touch_filter");
		if (cvFlt.IsValid()) m_pSegTouchFilter->SetSelectedIndex(cvFlt.GetBool() ? 1 : 0);

		ConVarRef cvDynSpeed("touch_dynamic_speed");
		if (cvDynSpeed.IsValid()) m_pSegTouchDynSpeed->SetSelectedIndex(cvDynSpeed.GetBool() ? 1 : 0);

		ConVarRef cvAimAssist("touch_aimassist");
		if (cvAimAssist.IsValid()) m_pSegAimAssist->SetSelectedIndex(cvAimAssist.GetBool() ? 1 : 0);

		ConVarRef cvAimFov("touch_aimassist_fov");
		if (cvAimFov.IsValid()) m_pSliderAimAssistFov->SetValue(cvAimFov.GetFloat());

		ConVarRef cvAimFric("touch_aimassist_friction");
		if (cvAimFric.IsValid()) m_pSliderAimAssistFriction->SetValue(cvAimFric.GetFloat());

		ConVarRef cvAimMag("touch_aimassist_magnet");
		if (cvAimMag.IsValid()) m_pSliderAimAssistMagnet->SetValue(cvAimMag.GetFloat());

		UpdateEnabledStates();
	}

	void COptionsTabTouch::ApplyChanges()
	{
		ConVarRef cvEnable("touch_enable");
		if (cvEnable.IsValid()) cvEnable.SetValue(m_pSegTouchEnable->GetSelectedIndex());

		ConVarRef cvDraw("touch_draw");
		if (cvDraw.IsValid()) cvDraw.SetValue(m_pSegTouchDraw->GetSelectedIndex());

		ConVarRef cvSens("touch_sensitivity");
		if (cvSens.IsValid()) cvSens.SetValue(m_pSliderTouchSens->GetValue());

		ConVarRef cvYaw("touch_yaw");
		if (cvYaw.IsValid()) cvYaw.SetValue(m_pSliderTouchYaw->GetValue());

		ConVarRef cvPitch("touch_pitch");
		if (cvPitch.IsValid()) cvPitch.SetValue(m_pSliderTouchPitch->GetValue());

		ConVarRef cvAccEn("touch_enable_accel");
		if (cvAccEn.IsValid()) cvAccEn.SetValue(m_pSegTouchAccel->GetSelectedIndex());

		ConVarRef cvAcc("touch_accel");
		if (cvAcc.IsValid()) cvAcc.SetValue(m_pSliderTouchAccel->GetValue());

		ConVarRef cvRev("touch_reverse");
		if (cvRev.IsValid()) cvRev.SetValue(m_pSegTouchReverse->GetSelectedIndex());

		ConVarRef cvFlt("touch_filter");
		if (cvFlt.IsValid()) cvFlt.SetValue(m_pSegTouchFilter->GetSelectedIndex());

		ConVarRef cvDynSpeed("touch_dynamic_speed");
		if (cvDynSpeed.IsValid()) cvDynSpeed.SetValue(m_pSegTouchDynSpeed->GetSelectedIndex());

		ConVarRef cvAimAssist("touch_aimassist");
		if (cvAimAssist.IsValid()) cvAimAssist.SetValue(m_pSegAimAssist->GetSelectedIndex());

		ConVarRef cvAimFov("touch_aimassist_fov");
		if (cvAimFov.IsValid()) cvAimFov.SetValue(m_pSliderAimAssistFov->GetValue());

		ConVarRef cvAimFric("touch_aimassist_friction");
		if (cvAimFric.IsValid()) cvAimFric.SetValue(m_pSliderAimAssistFriction->GetValue());

		ConVarRef cvAimMag("touch_aimassist_magnet");
		if (cvAimMag.IsValid()) cvAimMag.SetValue(m_pSliderAimAssistMagnet->GetValue());
	}

	void COptionsTabTouch::PerformLayout()
	{
		BaseClass::PerformLayout();
		LayoutScrollContent();
	}

	void COptionsTabTouch::LayoutScrollContent()
	{
		int w, h;
		GetSize(w, h);

		int sbW = PropScale(20);
		int contentW = w - sbW - PropScale(6);
		int rowH = PropScale(44);
		int gapY = PropScale(4);

		bool bShowAccelExp = (m_pSegTouchAccel->GetSelectedIndex() == 1);
		m_pSliderTouchAccel->SetVisible(bShowAccelExp);

		bool bShowAimAssist = (m_pSegAimAssist->GetSelectedIndex() == 1);
		m_pSliderAimAssistFov->SetVisible(bShowAimAssist);
		m_pSliderAimAssistFriction->SetVisible(bShowAimAssist);
		m_pSliderAimAssistMagnet->SetVisible(bShowAimAssist);

		CUtlVector<Panel*> rows;
		rows.AddToTail(m_pSegTouchEnable);
		rows.AddToTail(m_pSegTouchDraw);
		rows.AddToTail(m_pSliderTouchSens);
		rows.AddToTail(m_pSliderTouchYaw);
		rows.AddToTail(m_pSliderTouchPitch);
		rows.AddToTail(m_pSegTouchAccel);
		if (bShowAccelExp)
			rows.AddToTail(m_pSliderTouchAccel);
		rows.AddToTail(m_pSegTouchReverse);
		rows.AddToTail(m_pSegTouchFilter);
		rows.AddToTail(m_pSegTouchDynSpeed);

		rows.AddToTail(m_pSegAimAssist);
		if (bShowAimAssist)
		{
			rows.AddToTail(m_pSliderAimAssistFov);
			rows.AddToTail(m_pSliderAimAssistFriction);
			rows.AddToTail(m_pSliderAimAssistMagnet);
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

	void COptionsTabTouch::OnMouseWheeled(int delta)
	{
		if (m_pScrollBar && m_pScrollBar->IsVisible())
		{
			int step = PropScale(48);
			m_pScrollBar->SetValue(m_pScrollBar->GetValue() - delta * step);
			return;
		}
		BaseClass::OnMouseWheeled(delta);
	}

	void COptionsTabTouch::OnSliderMoved()
	{
		if (m_pScrollBar)
		{
			m_nScrollOffset = m_pScrollBar->GetValue();
			LayoutScrollContent();
		}
	}

	void COptionsTabTouch::OnCommand(const char* command)
	{
		if (!Q_stricmp(command, "OptionChanged"))
		{
			UpdateEnabledStates();
			return;
		}
		BaseClass::OnCommand(command);
	}

	void COptionsTabTouch::UpdateEnabledStates()
	{
		LayoutScrollContent();
	}
}
