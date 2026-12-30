#include "cbase.h"
#include "androidui.h"
#include "options_video_tab.h"

#include <vgui/ISurface.h>
#include <vgui/IScheme.h>
#include <vgui_controls/ComboBox.h>
#include <vgui_controls/ScrollBar.h>
#include <tier0/icommandline.h>
#include <tier1/convar.h>
#include <tier1/KeyValues.h>
#include "IGameUIFuncs.h"
#include "modes.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/materialsystem_config.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

namespace
{
	struct RatioToAspectMode_t
	{
		int anamorphic;
		float aspectRatio;
	};

	static const RatioToAspectMode_t g_RatioToAspectModes[] =
	{
		{ 0, 4.0f / 3.0f },
		{ 1, 16.0f / 9.0f },
		{ 2, 16.0f / 10.0f },
		{ 2, 1.0f }
	};

	int GetScreenAspectMode(int width, int height)
	{
		if (height <= 0)
			return 0;

		float aspectRatio = (float)width / (float)height;
		float closestDist = 99999.0f;
		int closestMode = 0;

		for (int i = 0; i < ARRAYSIZE(g_RatioToAspectModes); ++i)
		{
			float dist = fabsf(g_RatioToAspectModes[i].aspectRatio - aspectRatio);
			if (dist < closestDist)
			{
				closestDist = dist;
				closestMode = g_RatioToAspectModes[i].anamorphic;
			}
		}
		return closestMode;
	}
}

namespace AndroidUI
{
	COptionsTabVideo::COptionsTabVideo(Panel* parent)
		: BaseClass(parent, "OptionsTabVideo")
	{
		bool bAndroidUI = NeedsAndroidUI();

		m_pScrollBar = new ScrollBar(this, "VideoScrollBar", true);
		m_pScrollBar->AddActionSignalTarget(this);

		m_pStepAspectRatio = new CTouchStepperRow(this, "StepAspect", LocalizeOrFallback("#AndroidUI_AspectRatio", L"ASPECT RATIO"), "Aspect");

		m_pResComboRow = new CCommandForwardPanel(this, "ResComboRow");
		m_pResComboRow->SetPaintBackgroundEnabled(true);
		m_pLblResCombo = new Label(m_pResComboRow, "LblResCombo", LocalizeOrFallback("#AndroidUI_Resolution", L"RESOLUTION"));
		m_pModeCombo = new ComboBox(m_pResComboRow, "ResolutionCombo", 12, false);

		m_pStepWindowed = new CTouchStepperRow(this, "StepWindowed", LocalizeOrFallback("#AndroidUI_DisplayMode", L"DISPLAY MODE"), "DisplayMode");

		const wchar_t* resOpts[3] = {
			LocalizeOrFallback("#AndroidUI_Low",    L"LOW"),
			LocalizeOrFallback("#AndroidUI_Medium", L"MEDIUM"),
			LocalizeOrFallback("#AndroidUI_High",   L"HIGH")
		};
		m_pSegResolution = new CTouchSegmentRow(this, "SegResolution", LocalizeOrFallback("#AndroidUI_Resolution", L"SCREEN RESOLUTION"), resOpts, 3, 2);

		m_pStepAspectRatio->SetVisible(!bAndroidUI);
		m_pResComboRow->SetVisible(!bAndroidUI);
		m_pStepWindowed->SetVisible(!bAndroidUI);
		m_pSegResolution->SetVisible(bAndroidUI);

		const wchar_t* toggleOpts[2] = {
			LocalizeOrFallback("#AndroidUI_Off", L"OFF"),
			LocalizeOrFallback("#AndroidUI_On",  L"ON")
		};
		const wchar_t* opts2[2] = {
			LocalizeOrFallback("#AndroidUI_Low",  L"LOW"),
			LocalizeOrFallback("#AndroidUI_High", L"HIGH")
		};
		const wchar_t* opts3[3] = {
			LocalizeOrFallback("#AndroidUI_Low",    L"LOW"),
			LocalizeOrFallback("#AndroidUI_Medium", L"MEDIUM"),
			LocalizeOrFallback("#AndroidUI_High",   L"HIGH")
		};
		const wchar_t* opts4[4] = {
			LocalizeOrFallback("#AndroidUI_Low",    L"LOW"),
			LocalizeOrFallback("#AndroidUI_Medium", L"MEDIUM"),
			LocalizeOrFallback("#AndroidUI_High",   L"HIGH"),
			LocalizeOrFallback("#AndroidUI_Ultra",  L"ULTRA")
		};

		m_pSegShaderDetail = new CTouchSegmentRow(this, "SegShader", LocalizeOrFallback("#AndroidUI_ShaderDetail", L"SHADER DETAIL"), opts2, 2, 1);
		m_pSegTextureDetail = new CTouchSegmentRow(this, "SegTexture", LocalizeOrFallback("#AndroidUI_TextureDetail", L"TEXTURE DETAIL"), opts4, 4, 2);
		m_pSegModelDetail = new CTouchSegmentRow(this, "SegModel", LocalizeOrFallback("#AndroidUI_ModelDetail", L"MODEL DETAIL"), opts3, 3, 2);
		m_pSegShadowDetail = new CTouchSegmentRow(this, "SegShadow", LocalizeOrFallback("#AndroidUI_ShadowDetail", L"SHADOW DETAIL"), opts3, 3, 1);
		m_pSegWaterDetail = new CTouchSegmentRow(this, "SegWater", LocalizeOrFallback("#AndroidUI_WaterDetail", L"WATER DETAIL"), opts3, 3, 1);

		m_pStepAntialiasing = new CTouchStepperRow(this, "StepAA", LocalizeOrFallback("#AndroidUI_Antialiasing", L"ANTIALIASING"), "AA");
		m_pStepFiltering = new CTouchStepperRow(this, "StepFilter", LocalizeOrFallback("#AndroidUI_Filtering", L"ANISOTROPIC FILTERING"), "Filter");
		m_pStepHDR = new CTouchStepperRow(this, "StepHDR", LocalizeOrFallback("#AndroidUI_HDR", L"HIGH DYNAMIC RANGE"), "HDR");

		m_pSliderGamma = new CTouchSliderRow(this, "SliderGamma", LocalizeOrFallback("#AndroidUI_Gamma", L"BRIGHTNESS / GAMMA"), 1.6f, 2.6f, 0.1f, false);
		m_pSegVSync = new CTouchSegmentRow(this, "SegVSync", LocalizeOrFallback("#AndroidUI_VSync", L"VERTICAL SYNC"), toggleOpts, 2, 0);
		m_pSegMulticore = new CTouchSegmentRow(this, "SegMulticore", LocalizeOrFallback("#AndroidUI_MulticoreRendering", L"MULTICORE RENDERING"), toggleOpts, 2, 1);
		m_pSegColorCorrection = new CTouchSegmentRow(this, "SegColorCorr", LocalizeOrFallback("#AndroidUI_ColorCorrection", L"COLOR CORRECTION"), toggleOpts, 2, 0);
		m_pSegMotionBlur = new CTouchSegmentRow(this, "SegMotionBlur", LocalizeOrFallback("#AndroidUI_MotionBlur", L"MOTION BLUR"), toggleOpts, 2, 0);

#ifdef ANDROID
		m_pSliderGamma->SetEnabled(false);
#endif

		const MaterialSystem_Config_t& config = materials->GetCurrentConfigForVideoCard();
		m_nAspectMode = GetScreenAspectMode(config.m_VideoMode.m_Width, config.m_VideoMode.m_Height);

		BuildAAModesList();
		PrepareResolutionList();
		OnTabOpened();
	}

	void COptionsTabVideo::BuildAAModesList()
	{
		m_AAModes.Purge();

		AAModeItem_t noneMode = { 1, 0, LocalizeOrFallback("#AndroidUI_Disabled", L"DISABLED") };
		m_AAModes.AddToTail(noneMode);

		if (!materials)
			return;

		if (materials->SupportsMSAAMode(2)) { AAModeItem_t m = { 2, 0, L"2X MSAA" }; m_AAModes.AddToTail(m); }
		if (materials->SupportsMSAAMode(4)) { AAModeItem_t m = { 4, 0, L"4X MSAA" }; m_AAModes.AddToTail(m); }
		if (materials->SupportsMSAAMode(6)) { AAModeItem_t m = { 6, 0, L"6X MSAA" }; m_AAModes.AddToTail(m); }
		if (materials->SupportsCSAAMode(4, 2)) { AAModeItem_t m = { 4, 2, L"8X CSAA" }; m_AAModes.AddToTail(m); }
		if (materials->SupportsCSAAMode(4, 4)) { AAModeItem_t m = { 4, 4, L"16X CSAA" }; m_AAModes.AddToTail(m); }
		if (materials->SupportsMSAAMode(8)) { AAModeItem_t m = { 8, 0, L"8X MSAA" }; m_AAModes.AddToTail(m); }
		if (materials->SupportsCSAAMode(8, 2)) { AAModeItem_t m = { 8, 2, L"16XQ CSAA" }; m_AAModes.AddToTail(m); }
	}

	void COptionsTabVideo::PrepareResolutionList()
	{
		m_pModeCombo->DeleteAllItems();
		m_VideoModes.Purge();

		m_bHasAspect[0] = false;
		m_bHasAspect[1] = false;
		m_bHasAspect[2] = false;

		vmode_t* plist = NULL;
		int count = 0;
		if (gameuifuncs)
		{
			gameuifuncs->GetVideoModes(&plist, &count);
		}

		int desktopW = 1280, desktopH = 720;
		if (gameuifuncs)
		{
			gameuifuncs->GetDesktopResolution(desktopW, desktopH);
		}
		else
		{
			surface()->GetScreenSize(desktopW, desktopH);
		}

		const MaterialSystem_Config_t& config = materials->GetCurrentConfigForVideoCard();
		int curW = config.m_VideoMode.m_Width;
		int curH = config.m_VideoMode.m_Height;

		bool bAndroidUI = NeedsAndroidUI();
		int selectedItemID = -1;

		for (int i = 0; i < count; ++i, ++plist)
		{
			if ((m_bWindowed || bAndroidUI) && (plist->width > desktopW || plist->height > desktopH))
				continue;

			int aspectMode = GetScreenAspectMode(plist->width, plist->height);
			if (aspectMode >= 0 && aspectMode < 3)
			{
				m_bHasAspect[aspectMode] = true;
			}

			if (bAndroidUI)
			{
				float aspect = (float)plist->width / (float)plist->height;
				float nativeAspect = (float)desktopW / (float)desktopH;
				if (fabsf(nativeAspect - aspect) >= 0.02f)
					continue;
			}
			else
			{
				if (aspectMode != m_nAspectMode)
					continue;
			}

			VideoModeItem_t modeItem = { plist->width, plist->height };
			int itemIdx = m_VideoModes.AddToTail(modeItem);

			wchar_t wszLabel[64];
			if (plist->width == desktopW && plist->height == desktopH)
			{
				V_swprintf_safe(wszLabel, L"%d x %d (%ls)", plist->width, plist->height,
					LocalizeOrFallback("#AndroidUI_Native", L"native"));
			}
			else
			{
				V_swprintf_safe(wszLabel, L"%d x %d", plist->width, plist->height);
			}
			m_pModeCombo->AddItem(wszLabel, new KeyValues("mode", "index", itemIdx));

			if (plist->width == curW && plist->height == curH)
			{
				selectedItemID = itemIdx;
			}
		}

		if (m_VideoModes.Count() == 0 && curW > 0 && curH > 0)
		{
			VideoModeItem_t curItem = { curW, curH };
			selectedItemID = m_VideoModes.AddToTail(curItem);
			char szLabel[64];
			Q_snprintf(szLabel, sizeof(szLabel), "%d x %d", curW, curH);
			m_pModeCombo->AddItem(szLabel, new KeyValues("mode", "index", selectedItemID));
		}

		if (bAndroidUI)
		{
			int cnt = m_VideoModes.Count();
			int idxLow = (cnt > 1) ? 1 : 0;
			int idxMed = cnt / 2;

			if (selectedItemID == idxLow)
				SelectPresetIndex(0);
			else if (selectedItemID == idxMed)
				SelectPresetIndex(1);
			else
				SelectPresetIndex(2);
		}
		else
		{
			m_nSelectedModeIdx = selectedItemID;
			if (selectedItemID >= 0)
			{
				m_pModeCombo->ActivateItem(selectedItemID);
			}
			else if (m_VideoModes.Count() > 0)
			{
				m_nSelectedModeIdx = 0;
				m_pModeCombo->ActivateItem(0);
			}
		}
	}

	void COptionsTabVideo::SelectPresetIndex(int presetIdx)
	{
		int clamped = clamp(presetIdx, 0, 2);
		m_pSegResolution->SetSelectedIndex(clamped);

		int cnt = m_VideoModes.Count();
		if (cnt <= 0)
		{
			m_nSelectedModeIdx = -1;
			return;
		}

		if (clamped == 0)
			m_nSelectedModeIdx = (cnt > 1) ? 1 : 0;
		else if (clamped == 1)
			m_nSelectedModeIdx = cnt / 2;
		else
			m_nSelectedModeIdx = cnt - 1;
	}

	void COptionsTabVideo::OnTabOpened()
	{
		const MaterialSystem_Config_t& config = materials->GetCurrentConfigForVideoCard();
		m_bWindowed = config.Windowed();

		ConVarRef cvGamma("mat_monitorgamma");
		if (cvGamma.IsValid()) m_pSliderGamma->SetValue(cvGamma.GetFloat());

		ConVarRef cvFillRate("mat_reducefillrate");
		m_pSegShaderDetail->SetSelectedIndex((cvFillRate.IsValid() && cvFillRate.GetBool()) ? 0 : 1);

		ConVarRef cvPic("mat_picmip");
		m_pSegTextureDetail->SetSelectedIndex(cvPic.IsValid() ? clamp(2 - cvPic.GetInt(), 0, 3) : 2);

		ConVarRef cvRoot("r_rootlod");
		m_pSegModelDetail->SetSelectedIndex(cvRoot.IsValid() ? clamp(2 - cvRoot.GetInt(), 0, 2) : 2);

		ConVarRef cvFlashShad("r_flashlightdepthtexture");
		ConVarRef cvRttShad("r_shadowrendertotexture");
		if (cvFlashShad.IsValid() && cvFlashShad.GetBool())
			m_pSegShadowDetail->SetSelectedIndex(2);
		else if (cvRttShad.IsValid() && cvRttShad.GetBool())
			m_pSegShadowDetail->SetSelectedIndex(1);
		else
			m_pSegShadowDetail->SetSelectedIndex(0);

		ConVarRef cvWaterExp("r_waterforceexpensive");
		ConVarRef cvWaterEnt("r_waterforcereflectentities");
		if (cvWaterExp.IsValid() && cvWaterExp.GetBool())
			m_pSegWaterDetail->SetSelectedIndex((cvWaterEnt.IsValid() && cvWaterEnt.GetBool()) ? 2 : 1);
		else
			m_pSegWaterDetail->SetSelectedIndex(0);

		ConVarRef cvAniso("mat_forceaniso");
		ConVarRef cvTri("mat_trilinear");
		int aniso = cvAniso.IsValid() ? cvAniso.GetInt() : 1;
		if (aniso >= 16) m_nFilterIdx = 5;
		else if (aniso >= 8) m_nFilterIdx = 4;
		else if (aniso >= 4) m_nFilterIdx = 3;
		else if (aniso >= 2) m_nFilterIdx = 2;
		else if (cvTri.IsValid() && cvTri.GetBool()) m_nFilterIdx = 1;
		else m_nFilterIdx = 0;

		ConVarRef cvAA("mat_antialias");
		ConVarRef cvAAQ("mat_aaquality");
		int samples = cvAA.IsValid() ? cvAA.GetInt() : 1;
		int quality = cvAAQ.IsValid() ? cvAAQ.GetInt() : 0;
		m_nAAIdx = 0;
		for (int i = 0; i < m_AAModes.Count(); ++i)
		{
			if (m_AAModes[i].samples == samples && m_AAModes[i].quality == quality)
			{
				m_nAAIdx = i;
				break;
			}
		}
		m_pStepAntialiasing->SetEnabled(m_AAModes.Count() > 1);

		ConVarRef cvHDR("mat_hdr_level");
		m_nHDRIdx = cvHDR.IsValid() ? clamp(cvHDR.GetInt(), 0, 2) : 0;

		ConVarRef cvVsync("mat_vsync");
		if (cvVsync.IsValid()) m_pSegVSync->SetSelectedIndex(cvVsync.GetBool() ? 1 : 0);

		ConVarRef cvQueue("mat_queue_mode");
		if (cvQueue.IsValid()) m_pSegMulticore->SetSelectedIndex((cvQueue.GetInt() != 0) ? 1 : 0);

		ConVarRef cvCC("mat_colorcorrection");
		if (cvCC.IsValid()) m_pSegColorCorrection->SetSelectedIndex(cvCC.GetBool() ? 1 : 0);

		ConVarRef cvBlur("mat_motion_blur_enabled");
		if (cvBlur.IsValid()) m_pSegMotionBlur->SetSelectedIndex(cvBlur.GetBool() ? 1 : 0);

		UpdateStepperLabels();
	}

	void COptionsTabVideo::ApplyChanges()
	{
		char cmd[512];
		bool bAndroidUI = NeedsAndroidUI();

		int modeIdx = bAndroidUI ? m_nSelectedModeIdx : m_pModeCombo->GetActiveItem();
		if (m_VideoModes.IsValidIndex(modeIdx))
		{
			const MaterialSystem_Config_t& config = materials->GetCurrentConfigForVideoCard();
			int newW = m_VideoModes[modeIdx].width;
			int newH = m_VideoModes[modeIdx].height;
			bool bWin = bAndroidUI ? false : m_bWindowed;

			if (config.m_VideoMode.m_Width != newW || config.m_VideoMode.m_Height != newH || config.Windowed() != bWin)
			{
				Q_snprintf(cmd, sizeof(cmd), "mat_setvideomode %d %d %d\n", newW, newH, bWin ? 1 : 0);
				engine->ClientCmd_Unrestricted(cmd);
			}
		}

		ConVarRef cvGamma("mat_monitorgamma");
		if (cvGamma.IsValid()) cvGamma.SetValue(m_pSliderGamma->GetValue());

		int reduceFill = (m_pSegShaderDetail->GetSelectedIndex() == 0) ? 1 : 0;
		int picmip = 2 - m_pSegTextureDetail->GetSelectedIndex();
		int rootlod = 2 - m_pSegModelDetail->GetSelectedIndex();
		int shadIdx = m_pSegShadowDetail->GetSelectedIndex();
		int waterIdx = m_pSegWaterDetail->GetSelectedIndex();

		const int anisoMap[6] = { 1, 1, 2, 4, 8, 16 };
		Q_snprintf(cmd, sizeof(cmd),
			"mat_reducefillrate %d; mat_picmip %d; r_rootlod %d; "
			"r_shadowrendertotexture %d; r_flashlightdepthtexture %d; "
			"r_waterforceexpensive %d; r_waterforcereflectentities %d; "
			"mat_trilinear %d; mat_forceaniso %d\n",
			reduceFill,
			picmip,
			rootlod,
			(shadIdx >= 1) ? 1 : 0,
			(shadIdx >= 2) ? 1 : 0,
			(waterIdx >= 1) ? 1 : 0,
			(waterIdx >= 2) ? 1 : 0,
			(m_nFilterIdx == 1) ? 1 : 0,
			anisoMap[m_nFilterIdx]
		);
		engine->ClientCmd_Unrestricted(cmd);

		if (m_AAModes.IsValidIndex(m_nAAIdx))
		{
			Q_snprintf(cmd, sizeof(cmd), "mat_antialias %d; mat_aaquality %d\n",
				m_AAModes[m_nAAIdx].samples, m_AAModes[m_nAAIdx].quality);
			engine->ClientCmd_Unrestricted(cmd);
		}

		ConVarRef cvHDR("mat_hdr_level");
		if (cvHDR.IsValid()) cvHDR.SetValue(m_nHDRIdx);

		Q_snprintf(cmd, sizeof(cmd),
			"mat_vsync %d; mat_queue_mode %d; mat_colorcorrection %d; mat_motion_blur_enabled %d\n",
			(m_pSegVSync->GetSelectedIndex() == 1) ? 1 : 0,
			(m_pSegMulticore->GetSelectedIndex() == 1) ? -1 : 0,
			(m_pSegColorCorrection->GetSelectedIndex() == 1) ? 1 : 0,
			(m_pSegMotionBlur->GetSelectedIndex() == 1) ? 1 : 0
		);
		engine->ClientCmd_Unrestricted(cmd);
	}

	void COptionsTabVideo::ApplySchemeSettings(IScheme* pScheme)
	{
		BaseClass::ApplySchemeSettings(pScheme);
		HFont f = pScheme->GetFont("Trebuchet18", true);
		if (f == INVALID_FONT)
			f = pScheme->GetFont("Default", true);

		m_pLblResCombo->SetFont(f);
		m_pLblResCombo->SetFgColor(Color(235, 240, 248, 255));
		m_pModeCombo->SetFont(f);
		m_pResComboRow->SetBgColor(Color(18, 23, 33, 215));
	}

	void COptionsTabVideo::PerformLayout()
	{
		BaseClass::PerformLayout();
		LayoutScrollContent();
	}

	void COptionsTabVideo::LayoutScrollContent()
	{
		int w, h;
		GetSize(w, h);

		int sbW = PropScale(20);
		int contentW = w - sbW - PropScale(6);
		int rowH = PropScale(44);
		int gapY = PropScale(4);

		bool bAndroidUI = NeedsAndroidUI();

		CUtlVector<Panel*> rows;
		if (bAndroidUI)
		{
			rows.AddToTail(m_pSegResolution);
		}
		else
		{
			rows.AddToTail(m_pStepAspectRatio);
			rows.AddToTail(m_pResComboRow);
			rows.AddToTail(m_pStepWindowed);
		}

		rows.AddToTail(m_pSegShaderDetail);
		rows.AddToTail(m_pSegTextureDetail);
		rows.AddToTail(m_pSegModelDetail);
		rows.AddToTail(m_pSegShadowDetail);
		rows.AddToTail(m_pSegWaterDetail);
		rows.AddToTail(m_pStepAntialiasing);
		rows.AddToTail(m_pStepFiltering);
		rows.AddToTail(m_pStepHDR);
		rows.AddToTail(m_pSliderGamma);
		rows.AddToTail(m_pSegVSync);
		rows.AddToTail(m_pSegMulticore);
		rows.AddToTail(m_pSegColorCorrection);
		rows.AddToTail(m_pSegMotionBlur);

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

		if (!bAndroidUI)
		{
			int pad = PropScale(10);
			int padR = PropScale(6);
			int rightW = (contentW * 56) / 100 - padR;
			int startX = contentW - padR - rightW;
			m_pLblResCombo->SetBounds(pad, 0, max(60, startX - pad * 2), rowH);
			m_pModeCombo->SetBounds(startX, PropScale(4), rightW, rowH - PropScale(8));
		}
	}

	void COptionsTabVideo::OnMouseWheeled(int delta)
	{
		if (m_pScrollBar && m_pScrollBar->IsVisible())
		{
			int step = PropScale(48);
			m_pScrollBar->SetValue(m_pScrollBar->GetValue() - delta * step);
			return;
		}
		BaseClass::OnMouseWheeled(delta);
	}

	void COptionsTabVideo::OnSliderMoved()
	{
		if (m_pScrollBar)
		{
			m_nScrollOffset = m_pScrollBar->GetValue();
			LayoutScrollContent();
		}
	}

	void COptionsTabVideo::OnCommand(const char* command)
	{
		if (!Q_stricmp(command, "OptionChanged"))
		{
			if (NeedsAndroidUI())
			{
				SelectPresetIndex(m_pSegResolution->GetSelectedIndex());
			}
			return;
		}
		if (!Q_stricmp(command, "Aspect_Next") || !Q_stricmp(command, "Aspect_Prev"))
		{
			int dir = !Q_stricmp(command, "Aspect_Next") ? 1 : 2;
			for (int step = 1; step <= 3; ++step)
			{
				int next = (m_nAspectMode + step * dir) % 3;
				if (m_bHasAspect[next] || next == 0)
				{
					m_nAspectMode = next;
					break;
				}
			}
			PrepareResolutionList();
			UpdateStepperLabels();
			return;
		}
		if (!Q_stricmp(command, "DisplayMode_Next") || !Q_stricmp(command, "DisplayMode_Prev"))
		{
			m_bWindowed = !m_bWindowed;
			PrepareResolutionList();
			UpdateStepperLabels();
			return;
		}
		if (!Q_stricmp(command, "AA_Next") || !Q_stricmp(command, "AA_Prev"))
		{
			int cnt = m_AAModes.Count();
			if (cnt > 0)
			{
				int dir = !Q_stricmp(command, "AA_Next") ? 1 : (cnt - 1);
				m_nAAIdx = (m_nAAIdx + dir) % cnt;
				UpdateStepperLabels();
			}
			return;
		}
		if (!Q_stricmp(command, "Filter_Next") || !Q_stricmp(command, "Filter_Prev"))
		{
			int dir = !Q_stricmp(command, "Filter_Next") ? 1 : 5;
			m_nFilterIdx = (m_nFilterIdx + dir) % 6;
			UpdateStepperLabels();
			return;
		}
		if (!Q_stricmp(command, "HDR_Next") || !Q_stricmp(command, "HDR_Prev"))
		{
			int maxHDR = (materials && materials->SupportsHDRMode(HDR_TYPE_INTEGER)) ? 3 : 2;
			int dir = !Q_stricmp(command, "HDR_Next") ? 1 : (maxHDR - 1);
			m_nHDRIdx = (m_nHDRIdx + dir) % maxHDR;
			UpdateStepperLabels();
			return;
		}

		BaseClass::OnCommand(command);
	}

	void COptionsTabVideo::UpdateStepperLabels()
	{
		wchar_t wszNormal4x3[64], wszWide16x9[64], wszWide16x10[64];
		V_swprintf_safe(wszNormal4x3, L"4:3 (%ls)", LocalizeOrFallback("#AndroidUI_Default", L"NORMAL"));
		V_swprintf_safe(wszWide16x9, L"16:9 (%ls)", LocalizeOrFallback("#AndroidUI_Widescreen", L"WIDESCREEN"));
		V_swprintf_safe(wszWide16x10, L"16:10 (%ls)", LocalizeOrFallback("#AndroidUI_Widescreen", L"WIDESCREEN"));

		const wchar_t* aspectLabels[3] = {
			wszNormal4x3,
			wszWide16x9,
			wszWide16x10
		};
		m_pStepAspectRatio->SetValueText(aspectLabels[m_nAspectMode]);

		m_pStepWindowed->SetValueText(m_bWindowed
			? LocalizeOrFallback("#AndroidUI_Windowed", L"WINDOWED")
			: LocalizeOrFallback("#AndroidUI_Fullscreen", L"FULLSCREEN"));

		const wchar_t* fltLabels[6] = {
			LocalizeOrFallback("#AndroidUI_Bilinear", L"BILINEAR"),
			LocalizeOrFallback("#AndroidUI_Trilinear",L"TRILINEAR"),
			LocalizeOrFallback("#AndroidUI_Aniso2X",  L"ANISOTROPIC 2X"),
			LocalizeOrFallback("#AndroidUI_Aniso4X",  L"ANISOTROPIC 4X"),
			LocalizeOrFallback("#AndroidUI_Aniso8X",  L"ANISOTROPIC 8X"),
			LocalizeOrFallback("#AndroidUI_Aniso16X", L"ANISOTROPIC 16X")
		};
		m_pStepFiltering->SetValueText(fltLabels[m_nFilterIdx]);

		const wchar_t* hdrLabels[3] = {
			LocalizeOrFallback("#AndroidUI_Disabled",  L"DISABLED"),
			LocalizeOrFallback("#AndroidUI_BloomOnly", L"BLOOM ONLY"),
			LocalizeOrFallback("#AndroidUI_FullHDR",   L"FULL HDR")
		};
		m_pStepHDR->SetValueText(hdrLabels[m_nHDRIdx]);

		if (m_AAModes.IsValidIndex(m_nAAIdx))
		{
			m_pStepAntialiasing->SetValueText(m_AAModes[m_nAAIdx].label);
		}
	}
}
