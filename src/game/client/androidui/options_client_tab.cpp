#include "cbase.h"
#include "options_client_tab.h"

#include <vgui/ISurface.h>
#include <vgui/IScheme.h>
#include <vgui/ILocalize.h>
#include <vgui_controls/ImagePanel.h>
#include <vgui_controls/FileOpenDialog.h>
#include <vgui_controls/ScrollBar.h>
#include <steam/steam_api.h>
#include <tier1/convar.h>
#include <filesystem.h>
#include "imageutils.h"
#include <sys/stat.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

namespace
{
	bool GetConVarBoolSafe(const char* pszName, bool bDefault)
	{
		ConVarRef cv(pszName);
		return cv.IsValid() ? cv.GetBool() : bDefault;
	}

	int GetConVarIntSafe(const char* pszName, int nDefault)
	{
		ConVarRef cv(pszName);
		return cv.IsValid() ? cv.GetInt() : nDefault;
	}

	void SetConVarIntSafe(const char* pszName, int nValue)
	{
		ConVarRef cv(pszName);
		if (cv.IsValid())
		{
			cv.SetValue(nValue);
		}
		else
		{
			char cmd[128];
			Q_snprintf(cmd, sizeof(cmd), "%s %d\n", pszName, nValue);
			engine->ClientCmd_Unrestricted(cmd);
		}
	}

	void SetConVarStringSafe(const char* pszName, const char* pszValue)
	{
		ConVarRef cv(pszName);
		if (cv.IsValid())
		{
			cv.SetValue(pszValue);
		}
		else
		{
			char cmd[256];
			Q_snprintf(cmd, sizeof(cmd), "%s \"%s\"\n", pszName, pszValue);
			engine->ClientCmd_Unrestricted(cmd);
		}
	}
}

namespace AndroidUI
{
	class CLocalAvatarPreviewWidget : public Panel
	{
		DECLARE_CLASS_SIMPLE(CLocalAvatarPreviewWidget, Panel);

	public:
		CLocalAvatarPreviewWidget(Panel* parent) : BaseClass(parent, "LocalAvatarPreview")
		{
			SetPaintBackgroundEnabled(true);
		}

		~CLocalAvatarPreviewWidget() override
		{
			DestroyTexture();
		}

		void LoadFromFile(const char* pszPath)
		{
			m_bHasImage = false;
			if (!pszPath || !pszPath[0])
			{
				Repaint();
				return;
			}

			struct stat st;
			if (stat(pszPath, &st) != 0 || st.st_size <= 0 || st.st_size > 16 * 1024 * 1024)
			{
				Repaint();
				return;
			}

			int srcW = 0, srcH = 0;
			ConversionErrorType err = CE_CANT_OPEN_SOURCE_FILE;
			unsigned char* pixels = ImgUtl_ReadImageAsRGBA(pszPath, srcW, srcH, err);
			if (err != CE_SUCCESS || !pixels || srcW <= 0 || srcH <= 0)
			{
				if (pixels)
					free(pixels);
				Repaint();
				return;
			}

			if (srcW > 4096 || srcH > 4096)
			{
				free(pixels);
				Repaint();
				return;
			}

			const int texSize = 256;

			CUtlVector<unsigned char> resized;
			resized.SetCount(texSize * texSize * 4);
			DownscaleRGBA(pixels, srcW, srcH, resized.Base(), texSize, texSize);
			free(pixels);

			DestroyTexture();
			m_nTextureID = surface()->CreateNewTextureID(true);
			surface()->DrawSetTextureRGBA(m_nTextureID, resized.Base(), texSize, texSize, false, true);

			m_bHasImage = true;
			Repaint();
		}

		void PaintBackground() override
		{
			int w, h;
			GetSize(w, h);

			surface()->DrawSetColor(12, 16, 24, 245);
			surface()->DrawFilledRect(0, 0, w, h);

			surface()->DrawSetColor(55, 95, 160, 180);
			surface()->DrawOutlinedRect(0, 0, w, h);
		}

		void Paint() override
		{
			BaseClass::Paint();

			if (m_bHasImage && m_nTextureID != -1)
			{
				int w, h;
				GetSize(w, h);
				surface()->DrawSetColor(255, 255, 255, 255);
				surface()->DrawSetTexture(m_nTextureID);
				surface()->DrawTexturedRect(1, 1, w - 1, h - 1);
			}
		}

	private:
		void DestroyTexture()
		{
			if (m_nTextureID != -1)
			{
				surface()->DeleteTextureByID(m_nTextureID);
				m_nTextureID = -1;
			}
		}

		static void BilinearPass(const unsigned char* src, int srcW, int srcH, unsigned char* dst, int dstW, int dstH)
		{
			for (int y = 0; y < dstH; ++y)
			{
				float gy = ((float)y + 0.5f) * ((float)srcH / (float)dstH) - 0.5f;
				int y0 = clamp((int)floorf(gy), 0, srcH - 1);
				int y1 = clamp(y0 + 1, 0, srcH - 1);
				float fy = gy - floorf(gy);

				for (int x = 0; x < dstW; ++x)
				{
					float gx = ((float)x + 0.5f) * ((float)srcW / (float)dstW) - 0.5f;
					int x0 = clamp((int)floorf(gx), 0, srcW - 1);
					int x1 = clamp(x0 + 1, 0, srcW - 1);
					float fx = gx - floorf(gx);

					const unsigned char* p00 = src + (y0 * srcW + x0) * 4;
					const unsigned char* p10 = src + (y0 * srcW + x1) * 4;
					const unsigned char* p01 = src + (y1 * srcW + x0) * 4;
					const unsigned char* p11 = src + (y1 * srcW + x1) * 4;

					unsigned char* out = dst + (y * dstW + x) * 4;
					for (int c = 0; c < 4; ++c)
					{
						float top = p00[c] * (1.0f - fx) + p10[c] * fx;
						float bot = p01[c] * (1.0f - fx) + p11[c] * fx;
						out[c] = (unsigned char)(top * (1.0f - fy) + bot * fy + 0.5f);
					}
				}
			}
		}

		static void DownscaleRGBA(const unsigned char* src, int srcW, int srcH, unsigned char* dst, int dstW, int dstH)
		{
			if (srcW == dstW && srcH == dstH)
			{
				memcpy(dst, src, dstW * dstH * 4);
				return;
			}

			CUtlVector<unsigned char> bufA;
			CUtlVector<unsigned char> bufB;
			const unsigned char* curPtr = src;
			int curW = srcW;
			int curH = srcH;
			bool useA = true;

			while (curW > dstW * 2 || curH > dstH * 2)
			{
				int nextW = max(dstW, curW / 2);
				int nextH = max(dstH, curH / 2);

				CUtlVector<unsigned char>& nextBuf = useA ? bufA : bufB;
				nextBuf.SetCount(nextW * nextH * 4);
				BilinearPass(curPtr, curW, curH, nextBuf.Base(), nextW, nextH);

				curPtr = nextBuf.Base();
				curW = nextW;
				curH = nextH;
				useA = !useA;
			}

			BilinearPass(curPtr, curW, curH, dst, dstW, dstH);
		}

		int m_nTextureID = -1;
		bool m_bHasImage = false;
	};



	class CCrosshairPreviewWidget : public Panel
	{
		DECLARE_CLASS_SIMPLE(CCrosshairPreviewWidget, Panel);

	public:
		CCrosshairPreviewWidget(Panel* parent) : BaseClass(parent, "CrosshairPreview")
		{
			SetPaintBackgroundEnabled(true);
		}

		void SetParams(int r, int g, int b, int a, float size, float thickness, bool bDot)
		{
			m_R = clamp(r, 0, 255);
			m_G = clamp(g, 0, 255);
			m_B = clamp(b, 0, 255);
			m_A = clamp(a, 20, 255);
			m_flSize = clamp(size, 1.0f, 16.0f);
			m_flThickness = clamp(thickness, 0.5f, 5.0f);
			m_bDot = bDot;
			Repaint();
		}

		void PaintBackground() override
		{
			int w, h;
			GetSize(w, h);

			surface()->DrawSetColor(12, 16, 24, 245);
			surface()->DrawFilledRect(0, 0, w, h);

			surface()->DrawSetColor(55, 95, 160, 180);
			surface()->DrawOutlinedRect(0, 0, w, h);
		}

		void Paint() override
		{
			BaseClass::Paint();

			int w, h;
			GetSize(w, h);
			int cx = w / 2;
			int cy = h / 2;

			int barSize = max(2, (int)(m_flSize * 2.2f));
			int barThick = max(1, (int)(m_flThickness * 1.8f));
			int gap = PropScale(6);

			surface()->DrawSetColor(m_R, m_G, m_B, m_A);

			int y0 = cy - barThick / 2;
			surface()->DrawFilledRect(cx - gap - barSize, y0, cx - gap, y0 + barThick);
			surface()->DrawFilledRect(cx + gap, y0, cx + gap + barSize, y0 + barThick);

			int x0 = cx - barThick / 2;
			surface()->DrawFilledRect(x0, cy - gap - barSize, x0 + barThick, cy - gap);
			surface()->DrawFilledRect(x0, cy + gap, x0 + barThick, cy + gap + barSize);

			if (m_bDot)
			{
				surface()->DrawFilledRect(x0, y0, x0 + barThick, y0 + barThick);
			}
		}

	private:
		int m_R = 50, m_G = 250, m_B = 50, m_A = 200;
		float m_flSize = 5.0f;
		float m_flThickness = 0.5f;
		bool m_bDot = false;
	};

	COptionsTabClient::COptionsTabClient(Panel* parent)
		: BaseClass(parent, "OptionsTabClient")
	{
		m_pScrollBar = new ScrollBar(this, "ClientScrollBar", true);
		m_pScrollBar->AddActionSignalTarget(this);

		const wchar_t* toggleOpts[2] = {
			LocalizeOrFallback("#AndroidUI_Off", L"OFF"),
			LocalizeOrFallback("#AndroidUI_On",  L"ON")
		};
		const wchar_t* handOpts[2] = {
			LocalizeOrFallback("#AndroidUI_LeftHanded",  L"LEFT HANDED"),
			LocalizeOrFallback("#AndroidUI_RightHanded", L"RIGHT HANDED")
		};
		const wchar_t* netGraphOpts[4] = {
			LocalizeOrFallback("#AndroidUI_Off",            L"OFF"),
			LocalizeOrFallback("#AndroidUI_NetGraphBasic",  L"BASIC"),
			LocalizeOrFallback("#AndroidUI_NetGraphData",   L"DATA"),
			LocalizeOrFallback("#AndroidUI_NetGraphLegend", L"LEGEND")
		};
		const wchar_t* fpsOpts[3] = {
			LocalizeOrFallback("#AndroidUI_Off",       L"OFF"),
			LocalizeOrFallback("#AndroidUI_FpsSimple", L"FPS"),
			LocalizeOrFallback("#AndroidUI_FpsSmooth", L"SMOOTH")
		};

		m_pAvatarCard = new CCommandForwardPanel(this, "AvatarCard");
		m_pAvatarCard->SetPaintBackgroundEnabled(true);

		m_pAvatarPreview = new CLocalAvatarPreviewWidget(m_pAvatarCard);

		m_pAvatarTitle = new Label(m_pAvatarCard, "AvatarTitle", LocalizeOrFallback("#AndroidUI_AvatarPreviewTitle", L"PLAYER AVATAR (PREVIEW)"));
		m_pRowAvatarPath = new CTouchEditRow(m_pAvatarCard, "RowAvatarPath", LocalizeOrFallback("#AndroidUI_AvatarFile", L"AVATAR FILE"), "avatar_file", "");

		m_pBtnBrowseAvatar = new CTouchButton(m_pAvatarCard, "BtnBrowseAvatar", LocalizeOrFallback("#AndroidUI_Browse", L"BROWSE..."), "BrowseAvatar");
		m_pBtnBrowseAvatar->SetContentAlignment(Label::a_center);

		m_pBtnApplyAvatar = new CTouchButton(m_pAvatarCard, "BtnApplyAvatar", LocalizeOrFallback("#AndroidUI_SetAvatar", L"SET AVATAR"), "ApplyAvatar");
		m_pBtnApplyAvatar->SetAccentColor(Color(85, 195, 120, 255));
		m_pBtnApplyAvatar->SetContentAlignment(Label::a_center);

		ConVarRef cvName("name");
		const char* pszCurName = (cvName.IsValid() && cvName.GetString()[0]) ? cvName.GetString() : "Player";
		m_pRowPlayerName = new CTouchEditRow(this, "RowPlayerName", LocalizeOrFallback("#AndroidUI_PlayerName", L"PLAYER NICKNAME"), "name", pszCurName);

		m_pColorSelector = new CColorSelectionPanel(this, "CrosshairColorPanel");
		m_pColorSelector->SetMinimalAlpha(20);
		m_pCrosshairPreview = new CCrosshairPreviewWidget(this);

		m_pSliderChSize = new CTouchSliderRow(this, "ChSize", LocalizeOrFallback("#AndroidUI_CrosshairSize", L"CROSSHAIR SIZE"), 0.5f, 12.0f, 0.5f, false);
		m_pSliderChThickness = new CTouchSliderRow(this, "ChThick", LocalizeOrFallback("#AndroidUI_CrosshairThickness", L"CROSSHAIR THICKNESS"), 0.5f, 3.0f, 0.1f, false);
		m_pSegChDynamic = new CTouchSegmentRow(this, "SegChDynamic", LocalizeOrFallback("#AndroidUI_DynamicCrosshair", L"DYNAMIC CROSSHAIR"), toggleOpts, 2, 1);
		m_pSegChDot = new CTouchSegmentRow(this, "SegChDot", LocalizeOrFallback("#AndroidUI_CrosshairDot", L"CENTER CROSSHAIR DOT"), toggleOpts, 2, 0);

		m_pSliderMpDecals = new CTouchSliderRow(this, "SliderMpDecals", LocalizeOrFallback("#AndroidUI_MultiplayerDecalLimit", L"MULTIPLAYER DECAL LIMIT"), 0.0f, 4096.0f, 32.0f, true);
		m_pSegRightHand = new CTouchSegmentRow(this, "SegRightHand", LocalizeOrFallback("#AndroidUI_WeaponAlignment", L"WEAPON ALIGNMENT"), handOpts, 2, 0);
		m_pSegAutoWepSwitch = new CTouchSegmentRow(this, "SegAutoWepSwitch", LocalizeOrFallback("#AndroidUI_AutoWeaponSwitch", L"AUTOMATIC WEAPON SWITCH"), toggleOpts, 2, 1);
		m_pSegHudCenterId = new CTouchSegmentRow(this, "SegHudCenterId", LocalizeOrFallback("#AndroidUI_CenterPlayerNames", L"CENTER PLAYER NAMES"), toggleOpts, 2, 1);
		m_pSegAutoHelp = new CTouchSegmentRow(this, "SegAutoHelp", LocalizeOrFallback("#AndroidUI_AutoHelp", L"AUTO-HELP"), toggleOpts, 2, 1);
		m_pSegC4ProgressBar = new CTouchSegmentRow(this, "SegC4ProgressBar", LocalizeOrFallback("#AndroidUI_C4ProgressBar", L"C4 PROGRESS BAR"), toggleOpts, 2, 1);
		m_pSegHudTakeShots = new CTouchSegmentRow(this, "SegHudTakeShots", LocalizeOrFallback("#AndroidUI_AutoScoreboardScreenshots", L"AUTO-SAVE SCOREBOARD SCREENSHOTS"), toggleOpts, 2, 0);
		m_pSegDisableFreezeCam = new CTouchSegmentRow(this, "SegDisableFreezeCam", LocalizeOrFallback("#AndroidUI_DisableFreezeCam", L"DISABLE FREEZE CAM"), toggleOpts, 2, 0);
		m_pSegDisableHtmlMotd = new CTouchSegmentRow(this, "SegDisableHtmlMotd", LocalizeOrFallback("#AndroidUI_DisableHtmlMotd", L"DISABLE HTML MOTD"), toggleOpts, 2, 0);
		m_pSegRadarLocked = new CTouchSegmentRow(this, "SegRadarLock", LocalizeOrFallback("#AndroidUI_RadarLocked", L"LOCK RADAR ROTATION"), toggleOpts, 2, 0);
		m_pStepDownloadFilter = new CTouchStepperRow(this, "StepDlFilter", LocalizeOrFallback("#AndroidUI_DownloadFilter", L"CUSTOM SERVER FILES"), "Download");

		m_pSegNetGraph = new CTouchSegmentRow(this, "SegNetGraph", LocalizeOrFallback("#AndroidUI_NetGraph", L"NET GRAPH"), netGraphOpts, 4, 0);
		m_pSegShowFps = new CTouchSegmentRow(this, "SegShowFps", LocalizeOrFallback("#AndroidUI_ShowFPS", L"SHOW FPS"), fpsOpts, 3, 0);
		m_pSegAvatarDebug = new CTouchSegmentRow(this, "SegAvatarDebug", LocalizeOrFallback("#AndroidUI_AvatarDebug", L"AVATAR DEBUG (rev_avatar_debug)"), toggleOpts, 2, GetConVarBoolSafe("rev_avatar_debug", false) ? 1 : 0);
		m_pSegAutoBhop = new CTouchSegmentRow(this, "SegAutoBhop", LocalizeOrFallback("#AndroidUI_AutoBhop", L"AUTO BUNNYHOP (se_autobunnyhopping)"), toggleOpts, 2, GetConVarBoolSafe("se_autobunnyhopping", false) ? 1 : 0);
		m_pSegSteamNetDebug = new CTouchSegmentRow(this, "SegSteamNetDebug", LocalizeOrFallback("#AndroidUI_SteamNetDebug", L"STEAMNET DEBUG (rev_debug_steamnet)"), toggleOpts, 2, GetConVarBoolSafe("rev_debug_steamnet", false) ? 1 : 0);
		m_pSegClientMod = new CTouchSegmentRow(this, "SegClientMod", LocalizeOrFallback("#AndroidUI_ClientMod", L"CLIENTMOD EMULATION (cm_enabled)"), toggleOpts, 2, GetConVarBoolSafe("cm_enabled", false) ? 1 : 0);
		m_pSegRemotePrint = new CTouchSegmentRow(this, "SegRemotePrint", LocalizeOrFallback("#AndroidUI_RemotePrint", L"REMOTE CONSOLE PRINT (cl_allow_remote_print)"), toggleOpts, 2, GetConVarBoolSafe("cl_allow_remote_print", false) ? 1 : 0);
		m_pSegChatConsole = new CTouchSegmentRow(this, "SegChatConsole", LocalizeOrFallback("#AndroidUI_ChatConsole", L"CHAT TO CONSOLE (cl_chat_print_to_console)"), toggleOpts, 2, GetConVarBoolSafe("cl_chat_print_to_console", true) ? 1 : 0);

		m_pSprayCard = new CCommandForwardPanel(this, "SprayCard");
		m_pSprayCard->SetPaintBackgroundEnabled(true);

		m_pSprayPreview = new ImagePanel(m_pSprayCard, "SprayPreview");
		m_pSprayPreview->SetShouldScaleImage(true);

		m_pBtnLogoPrev = new CTouchButton(m_pSprayCard, "BtnLogoPrev", L"<", "PrevLogo");
		m_pBtnLogoNext = new CTouchButton(m_pSprayCard, "BtnLogoNext", L">", "NextLogo");
		m_pBtnLogoPrev->SetContentAlignment(Label::a_center);
		m_pBtnLogoNext->SetContentAlignment(Label::a_center);

		m_pLblLogoName = new Label(m_pSprayCard, "LblLogoName", LocalizeOrFallback("#AndroidUI_NoSpray", L"No Spray"));
		m_pLblLogoName->SetContentAlignment(Label::a_center);

		m_pBtnImportSpray = new CTouchButton(m_pSprayCard, "BtnImportSpray", LocalizeOrFallback("#AndroidUI_ImportSprayBtn", L"IMPORT SPRAY IMAGE..."), "ImportSprayImage");
		m_pBtnImportSpray->SetAccentColor(Color(85, 195, 120, 255));
		m_pBtnImportSpray->SetContentAlignment(Label::a_center);

		m_pBtnResetStats = new CTouchButton(this, "BtnResetStats", LocalizeOrFallback("#AndroidUI_ResetStats", L"RESET PLAYER STATS"), "ResetStats");
		m_pBtnResetStats->SetAccentColor(Color(215, 75, 75, 255));
		m_pBtnResetStats->SetContentAlignment(Label::a_center);

		InitLogoList();
		OnTabOpened();
	}

	COptionsTabClient::~COptionsTabClient()
	{
		if (m_pFileBrowser) { m_pFileBrowser->MarkForDeletion(); m_pFileBrowser = nullptr; }
	}

	void COptionsTabClient::InitLogoList()
	{
		m_LogoNames.Purge();
		if (!g_pFullFileSystem)
			return;

		FileFindHandle_t fh = FILESYSTEM_INVALID_FIND_HANDLE;
		const char* fn = g_pFullFileSystem->FindFirst("materials/vgui/logos/*.vtf", &fh);
		while (fn)
		{
			char name[128];
			Q_strncpy(name, fn, sizeof(name));
			int len = Q_strlen(name);
			if (len > 4)
			{
				name[len - 4] = '\0';
				m_LogoNames.AddToTail(CUtlString(name));
			}
			fn = g_pFullFileSystem->FindNext(fh);
		}
		if (fh != FILESYSTEM_INVALID_FIND_HANDLE)
		{
			g_pFullFileSystem->FindClose(fh);
		}
	}

	void COptionsTabClient::SelectLogoByName(const char* pszName)
	{
		if (!pszName || !pszName[0])
			return;

		for (int i = 0; i < m_LogoNames.Count(); ++i)
		{
			if (!Q_stricmp(m_LogoNames[i].String(), pszName))
			{
				m_nLogoIdx = i;
				UpdateLabels();
				UpdateLogoPreview();
				return;
			}
		}
	}

	void COptionsTabClient::UpdateLogoPreview()
	{
		if (!m_LogoNames.IsValidIndex(m_nLogoIdx) || !g_pFullFileSystem)
		{
			m_pSprayPreview->SetImage((IImage*)nullptr);
			return;
		}

		const char* logoname = m_LogoNames[m_nLogoIdx].String();
		char fullLogoVmt[512];

		g_pFullFileSystem->CreateDirHierarchy("materials/VGUI/logos/UI", "GAME");
		Q_snprintf(fullLogoVmt, sizeof(fullLogoVmt), "materials/VGUI/logos/UI/%s.vmt", logoname);
		if (!g_pFullFileSystem->FileExists(fullLogoVmt, "GAME"))
		{
			FileHandle_t fp = g_pFullFileSystem->Open(fullLogoVmt, "wb", "GAME");
			if (fp)
			{
				char data[1024];
				Q_snprintf(data, sizeof(data),
					"\"UnlitGeneric\"\n"
					"{\n"
					"\t\"$translucent\" 1\n"
					"\t\"$basetexture\" \"VGUI/logos/%s\"\n"
					"\t\"$vertexcolor\" 1\n"
					"\t\"$vertexalpha\" 1\n"
					"\t\"$no_fullbright\" 1\n"
					"\t\"$ignorez\" 1\n"
					"}\n",
					logoname
				);
				g_pFullFileSystem->Write(data, Q_strlen(data), fp);
				g_pFullFileSystem->Close(fp);
			}
		}

		char imagePath[256];
		Q_snprintf(imagePath, sizeof(imagePath), "logos/UI/%s", logoname);
		m_pSprayPreview->SetImage(imagePath);
	}

	void COptionsTabClient::OnTabOpened()
	{
		char szAvatar[MAX_PATH] = { 0 };
		ConVarRef cvAvatar("rev_avatar_file");
		if (cvAvatar.IsValid() && cvAvatar.GetString()[0] != '\0')
		{
			Q_strncpy(szAvatar, cvAvatar.GetString(), sizeof(szAvatar));
		}
		else if (steamapicontext && steamapicontext->SteamUtils())
		{
			steamapicontext->SteamUtils()->GetAvatarFile(szAvatar, sizeof(szAvatar));
		}
		m_pRowAvatarPath->SetValue(szAvatar);
		RefreshAvatarPreview();

		ConVarRef cvName("name");
		if (cvName.IsValid())
		{
			m_pRowPlayerName->SetValue(cvName.GetString());
		}

		ConVarRef cvR("cl_crosshaircolor_r");
		ConVarRef cvG("cl_crosshaircolor_g");
		ConVarRef cvB("cl_crosshaircolor_b");
		ConVarRef cvUseAlpha("cl_crosshairusealpha");
		ConVarRef cvAlpha("cl_crosshairalpha");

		int a = (cvUseAlpha.IsValid() && !cvUseAlpha.GetBool())
			? 255
			: (cvAlpha.IsValid() ? cvAlpha.GetInt() : 200);

		m_pColorSelector->SetColor(
			cvR.IsValid() ? cvR.GetInt() : 50,
			cvG.IsValid() ? cvG.GetInt() : 250,
			cvB.IsValid() ? cvB.GetInt() : 50,
			a
		);

		ConVarRef cvSize("cl_crosshairsize");
		if (cvSize.IsValid()) m_pSliderChSize->SetValue(cvSize.GetFloat());

		ConVarRef cvThick("cl_crosshairthickness");
		if (cvThick.IsValid()) m_pSliderChThickness->SetValue(cvThick.GetFloat());

		ConVarRef cvDyn("cl_dynamiccrosshair");
		if (cvDyn.IsValid()) m_pSegChDynamic->SetSelectedIndex(cvDyn.GetBool() ? 1 : 0);

		ConVarRef cvDot("cl_crosshairdot");
		if (cvDot.IsValid()) m_pSegChDot->SetSelectedIndex(cvDot.GetBool() ? 1 : 0);

		ConVarRef cvDecals("mp_decals");
		if (cvDecals.IsValid()) m_pSliderMpDecals->SetValue(cvDecals.GetFloat());

		m_pSegRightHand->SetSelectedIndex(GetConVarBoolSafe("cl_righthand", false) ? 1 : 0);
		m_pSegAutoWepSwitch->SetSelectedIndex(GetConVarBoolSafe("cl_autowepswitch", true) ? 1 : 0);
		m_pSegHudCenterId->SetSelectedIndex(GetConVarBoolSafe("hud_centerid", true) ? 1 : 0);
		m_pSegAutoHelp->SetSelectedIndex(GetConVarBoolSafe("cl_autohelp", true) ? 1 : 0);
		m_pSegC4ProgressBar->SetSelectedIndex(GetConVarBoolSafe("cl_c4progressbar", true) ? 1 : 0);
		m_pSegHudTakeShots->SetSelectedIndex(GetConVarBoolSafe("hud_takesshots", false) ? 1 : 0);
		m_pSegDisableFreezeCam->SetSelectedIndex(GetConVarBoolSafe("cl_disablefreezecam", false) ? 1 : 0);
		m_pSegDisableHtmlMotd->SetSelectedIndex(GetConVarBoolSafe("cl_disablehtmlmotd", false) ? 1 : 0);
		m_pSegRadarLocked->SetSelectedIndex(GetConVarBoolSafe("cl_radar_locked", false) ? 1 : 0);

		ConVarRef cvDl("cl_downloadfilter");
		if (cvDl.IsValid())
		{
			if (!Q_stricmp(cvDl.GetString(), "nosounds")) m_nDownloadIdx = 1;
			else if (!Q_stricmp(cvDl.GetString(), "mapsonly")) m_nDownloadIdx = 2;
			else if (!Q_stricmp(cvDl.GetString(), "none")) m_nDownloadIdx = 3;
			else m_nDownloadIdx = 0;
		}

		m_pSegNetGraph->SetSelectedIndex(clamp(GetConVarIntSafe("net_graph", 0), 0, 3));
		m_pSegShowFps->SetSelectedIndex(clamp(GetConVarIntSafe("cl_showfps", 0), 0, 2));
		m_pSegAvatarDebug->SetSelectedIndex(GetConVarBoolSafe("rev_avatar_debug", false) ? 1 : 0);
		m_pSegAutoBhop->SetSelectedIndex(GetConVarBoolSafe("se_autobunnyhopping", false) ? 1 : 0);
		m_pSegSteamNetDebug->SetSelectedIndex(GetConVarBoolSafe("rev_debug_steamnet", false) ? 1 : 0);
		m_pSegClientMod->SetSelectedIndex(GetConVarBoolSafe("cm_enabled", false) ? 1 : 0);
		m_pSegRemotePrint->SetSelectedIndex(GetConVarBoolSafe("cl_allow_remote_print", false) ? 1 : 0);
		m_pSegChatConsole->SetSelectedIndex(GetConVarBoolSafe("cl_chat_print_to_console", true) ? 1 : 0);

		ConVarRef cvLogo("cl_logofile");
		if (cvLogo.IsValid() && m_LogoNames.Count() > 0)
		{
			const char* curLogo = cvLogo.GetString();
			for (int i = 0; i < m_LogoNames.Count(); ++i)
			{
				if (Q_stristr(curLogo, m_LogoNames[i].String()))
				{
					m_nLogoIdx = i;
					break;
				}
			}
		}

		UpdateLabels();
		UpdateLogoPreview();
		SyncCrosshairPreview();
		LayoutScrollContent();
	}

	void COptionsTabClient::ApplyChanges()
	{
		char szAvatarPath[MAX_PATH];
		m_pRowAvatarPath->GetValue(szAvatarPath, sizeof(szAvatarPath));
		ApplyAvatarPath(szAvatarPath);

		char szName[64];
		m_pRowPlayerName->GetValue(szName, sizeof(szName));
		if (szName[0] != '\0')
		{
			SetConVarStringSafe("name", szName);
		}

		Color col = m_pColorSelector->GetSelectedColor();
		int useAlpha = (col.a() < 255) ? 1 : 0;

		char cmd[1024];
		Q_snprintf(cmd, sizeof(cmd),
			"cl_crosshaircolor 5; cl_crosshaircolor_r %d; cl_crosshaircolor_g %d; cl_crosshaircolor_b %d; "
			"cl_crosshairusealpha %d; cl_crosshairalpha %d; cl_dynamiccrosshair %d; cl_crosshairdot %d; "
			"cl_crosshairsize %.1f; cl_crosshairthickness %.1f; cl_radar_locked %d; "
			"mp_decals %d; cl_righthand %d; cl_autowepswitch %d; hud_centerid %d; "
			"cl_autohelp %d; cl_c4progressbar %d; hud_takesshots %d; cl_disablefreezecam %d; cl_disablehtmlmotd %d\n",
			col.r(), col.g(), col.b(),
			useAlpha,
			col.a(),
			m_pSegChDynamic->GetSelectedIndex(),
			m_pSegChDot->GetSelectedIndex(),
			m_pSliderChSize->GetValue(),
			m_pSliderChThickness->GetValue(),
			m_pSegRadarLocked->GetSelectedIndex(),
			(int)m_pSliderMpDecals->GetValue(),
			m_pSegRightHand->GetSelectedIndex(),
			m_pSegAutoWepSwitch->GetSelectedIndex(),
			m_pSegHudCenterId->GetSelectedIndex(),
			m_pSegAutoHelp->GetSelectedIndex(),
			m_pSegC4ProgressBar->GetSelectedIndex(),
			m_pSegHudTakeShots->GetSelectedIndex(),
			m_pSegDisableFreezeCam->GetSelectedIndex(),
			m_pSegDisableHtmlMotd->GetSelectedIndex()
		);
		engine->ClientCmd_Unrestricted(cmd);

		SetConVarIntSafe("net_graph", m_pSegNetGraph->GetSelectedIndex());
		SetConVarIntSafe("cl_showfps", m_pSegShowFps->GetSelectedIndex());
		SetConVarIntSafe("rev_avatar_debug", m_pSegAvatarDebug->GetSelectedIndex());
		SetConVarIntSafe("se_autobunnyhopping", m_pSegAutoBhop->GetSelectedIndex());
		SetConVarIntSafe("rev_debug_steamnet", m_pSegSteamNetDebug->GetSelectedIndex());
		SetConVarIntSafe("cm_enabled", m_pSegClientMod->GetSelectedIndex());
		SetConVarIntSafe("cl_allow_remote_print", m_pSegRemotePrint->GetSelectedIndex());
		SetConVarIntSafe("cl_chat_print_to_console", m_pSegChatConsole->GetSelectedIndex());

		if (m_LogoNames.IsValidIndex(m_nLogoIdx))
		{
			Q_snprintf(cmd, sizeof(cmd), "cl_logofile \"materials/vgui/logos/%s.vtf\"\n", m_LogoNames[m_nLogoIdx].String());
			engine->ClientCmd_Unrestricted(cmd);
		}

		const char* dlModes[4] = { "all", "nosounds", "mapsonly", "none" };
		ConVarRef cvDl("cl_downloadfilter");
		if (cvDl.IsValid())
			cvDl.SetValue(dlModes[m_nDownloadIdx]);

		SyncCrosshairPreview();
	}

	void COptionsTabClient::ApplySchemeSettings(IScheme* pScheme)
	{
		BaseClass::ApplySchemeSettings(pScheme);

		HFont fHeader = pScheme->GetFont("Trebuchet18", true);
		if (fHeader == INVALID_FONT)
			fHeader = pScheme->GetFont("Default", true);

		m_pAvatarTitle->SetFont(fHeader);
		m_pAvatarTitle->SetFgColor(Color(130, 185, 255, 255));
		m_pAvatarCard->SetBgColor(Color(18, 23, 33, 225));

		m_pLblLogoName->SetFont(fHeader);
		m_pLblLogoName->SetFgColor(Color(235, 240, 248, 255));
		m_pSprayCard->SetBgColor(Color(18, 23, 33, 215));
	}

	void COptionsTabClient::PerformLayout()
	{
		BaseClass::PerformLayout();
		LayoutScrollContent();
	}

	void COptionsTabClient::LayoutScrollContent()
	{
		int w, h;
		GetSize(w, h);

		int sbW = PropScale(20);
		int contentW = w - sbW - PropScale(6);
		int gapX = PropScale(8);
		int gapY = PropScale(4);
		int rowH = PropScale(44);
		int avatarCardH = PropScale(116);
		int pickerH = PropScale(142);
		int sprayCardH = PropScale(86);

		Panel* crosshairRows[] = {
			m_pSliderChSize,
			m_pSliderChThickness,
			m_pSegChDynamic,
			m_pSegChDot
		};

		Panel* otherRows[] = {
			m_pRowPlayerName,
			m_pSliderMpDecals,
			m_pSegRightHand,
			m_pSegAutoWepSwitch,
			m_pSegHudCenterId,
			m_pSegAutoHelp,
			m_pSegC4ProgressBar,
			m_pSegHudTakeShots,
			m_pSegDisableFreezeCam,
			m_pSegDisableHtmlMotd,
			m_pSegRadarLocked,
			m_pStepDownloadFilter,
			m_pSegNetGraph,
			m_pSegShowFps,
			m_pSegAvatarDebug,
			m_pSegAutoBhop,
			m_pSegSteamNetDebug,
			m_pSegClientMod,
			m_pSegRemotePrint,
			m_pSegChatConsole
		};

		int totalH = avatarCardH + gapY
			+ sprayCardH + gapY
			+ pickerH + gapY
			+ ARRAYSIZE(crosshairRows) * (rowH + gapY)
			+ ARRAYSIZE(otherRows) * (rowH + gapY)
			+ rowH;

		int maxScroll = max(0, totalH - h);
		m_nScrollOffset = clamp(m_nScrollOffset, 0, maxScroll);

		m_pScrollBar->SetBounds(w - sbW, 0, sbW, h);
		m_pScrollBar->SetRange(0, totalH);
		m_pScrollBar->SetRangeWindow(h);
		m_pScrollBar->SetButtonPressedScrollValue(rowH + gapY);
		m_pScrollBar->SetVisible(maxScroll > 0);

		int curY = -m_nScrollOffset;

		m_pAvatarCard->SetBounds(0, curY, contentW, avatarCardH);
		int pad = PropScale(10);
		int avSize = avatarCardH - pad * 2;
		m_pAvatarPreview->SetBounds(pad, pad, avSize, avSize);

		int rightX = pad + avSize + PropScale(12);
		int rightW = max(100, contentW - rightX - pad);

		m_pAvatarTitle->SetBounds(rightX, pad, rightW, PropScale(20));
		m_pRowAvatarPath->SetBounds(rightX, pad + PropScale(22), rightW, PropScale(34));

		int btnY = pad + PropScale(60);
		int btnH = avatarCardH - pad - btnY;
		int halfBtnW = (rightW - PropScale(8)) / 2;
		m_pBtnBrowseAvatar->SetBounds(rightX, btnY, halfBtnW, btnH);
		m_pBtnApplyAvatar->SetBounds(rightX + halfBtnW + PropScale(8), btnY, rightW - halfBtnW - PropScale(8), btnH);
		curY += avatarCardH + gapY;

		m_pSprayCard->SetBounds(0, curY, contentW, sprayCardH);
		int sPad = PropScale(8);
		int imgSize = sprayCardH - sPad * 2;
		m_pSprayPreview->SetBounds(sPad, sPad, imgSize, imgSize);

		int sRightX = sPad + imgSize + PropScale(10);
		int sRightW = max(100, contentW - sRightX - sPad);
		int navBtnW = PropScale(42);
		int navH = PropScale(34);

		m_pBtnLogoPrev->SetBounds(sRightX, sPad, navBtnW, navH);
		m_pBtnLogoNext->SetBounds(sRightX + sRightW - navBtnW, sPad, navBtnW, navH);
		m_pLblLogoName->SetBounds(sRightX + navBtnW + PropScale(4), sPad, max(20, sRightW - navBtnW * 2 - PropScale(8)), navH);

		int impY = sPad + navH + PropScale(6);
		m_pBtnImportSpray->SetBounds(sRightX, impY, sRightW, max(PropScale(32), sprayCardH - sPad - impY));
		curY += sprayCardH + gapY;

		int previewSize = pickerH;
		int colorW = max(160, contentW - previewSize - gapX);
		m_pColorSelector->SetBounds(0, curY, colorW, pickerH);
		m_pCrosshairPreview->SetBounds(contentW - previewSize, curY, previewSize, previewSize);
		curY += pickerH + gapY;

		for (int i = 0; i < ARRAYSIZE(crosshairRows); ++i)
		{
			crosshairRows[i]->SetBounds(0, curY, contentW, rowH);
			curY += rowH + gapY;
		}

		for (int i = 0; i < ARRAYSIZE(otherRows); ++i)
		{
			otherRows[i]->SetBounds(0, curY, contentW, rowH);
			curY += rowH + gapY;
		}

		m_pBtnResetStats->SetBounds(0, curY, contentW, rowH);
	}



	void COptionsTabClient::OnMouseWheeled(int delta)
	{
		if (m_pScrollBar && m_pScrollBar->IsVisible())
		{
			int step = PropScale(48);
			m_pScrollBar->SetValue(m_pScrollBar->GetValue() - delta * step);
			return;
		}
		BaseClass::OnMouseWheeled(delta);
	}

	void COptionsTabClient::OnSliderMoved()
	{
		if (m_pScrollBar)
		{
			m_nScrollOffset = m_pScrollBar->GetValue();
			LayoutScrollContent();
		}
	}

	void COptionsTabClient::OnCommand(const char* command)
	{
		if (!Q_stricmp(command, "OptionChanged"))
		{
			SyncCrosshairPreview();
			SetConVarIntSafe("net_graph", m_pSegNetGraph->GetSelectedIndex());
			SetConVarIntSafe("cl_showfps", m_pSegShowFps->GetSelectedIndex());
			SetConVarIntSafe("rev_avatar_debug", m_pSegAvatarDebug->GetSelectedIndex());
			SetConVarIntSafe("se_autobunnyhopping", m_pSegAutoBhop->GetSelectedIndex());
			SetConVarIntSafe("rev_debug_steamnet", m_pSegSteamNetDebug->GetSelectedIndex());
			SetConVarIntSafe("cm_enabled", m_pSegClientMod->GetSelectedIndex());
			SetConVarIntSafe("cl_allow_remote_print", m_pSegRemotePrint->GetSelectedIndex());
			SetConVarIntSafe("cl_chat_print_to_console", m_pSegChatConsole->GetSelectedIndex());
			return;
		}

		if (!Q_stricmp(command, "BrowseAvatar"))
		{
			m_bSelectingSprayFile = false;
			if (!m_pFileBrowser)
			{
				Panel* pRootMenu = this;
				while (pRootMenu->GetParent() && Q_stricmp(pRootMenu->GetName(), "AndroidMainMenu") != 0)
				{
					pRootMenu = pRootMenu->GetParent();
				}
				m_pFileBrowser = new CTouchFileBrowserModal(pRootMenu, "#AndroidUI_SelectAvatarTitle", L"SELECT AVATAR IMAGE");
				m_pFileBrowser->AddActionSignalTarget(this);
			}
			m_pFileBrowser->SetTitleText("#AndroidUI_SelectAvatarTitle", L"SELECT AVATAR IMAGE");
			m_pFileBrowser->SetFilters("*.jpg,*.jpeg,*.png,*.tga,*.bmp");
			m_pFileBrowser->OpenDrawer();
			return;
		}

		if (!Q_stricmp(command, "ApplyAvatar"))
		{
			char szPath[MAX_PATH];
			m_pRowAvatarPath->GetValue(szPath, sizeof(szPath));
			ApplyAvatarPath(szPath);
			return;
		}

		if (!Q_stricmp(command, "PrevLogo"))
		{
			if (m_LogoNames.Count() > 0)
			{
				m_nLogoIdx = (m_nLogoIdx - 1 + m_LogoNames.Count()) % m_LogoNames.Count();
				UpdateLabels();
				UpdateLogoPreview();
			}
			return;
		}

		if (!Q_stricmp(command, "NextLogo"))
		{
			if (m_LogoNames.Count() > 0)
			{
				m_nLogoIdx = (m_nLogoIdx + 1) % m_LogoNames.Count();
				UpdateLabels();
				UpdateLogoPreview();
			}
			return;
		}

		if (!Q_stricmp(command, "ImportSprayImage"))
		{
			m_bSelectingSprayFile = true;
			if (!m_pFileBrowser)
			{
				Panel* pRootMenu = this;
				while (pRootMenu->GetParent() && Q_stricmp(pRootMenu->GetName(), "AndroidMainMenu") != 0)
				{
					pRootMenu = pRootMenu->GetParent();
				}
				m_pFileBrowser = new CTouchFileBrowserModal(pRootMenu, "#AndroidUI_SelectAvatarTitle", L"SELECT AVATAR IMAGE");
				m_pFileBrowser->AddActionSignalTarget(this);
			}
			m_pFileBrowser->SetTitleText("#AndroidUI_ImportSprayTitle", L"IMPORT SPRAY IMAGE");
			m_pFileBrowser->SetFilters("*.tga,*.jpg,*.jpeg,*.bmp,*.vtf");
			m_pFileBrowser->OpenDrawer();
			return;
		}

		if (!Q_stricmp(command, "Download_Next"))
		{
			m_nDownloadIdx = (m_nDownloadIdx + 1) % 4;
			UpdateLabels();
			return;
		}

		if (!Q_stricmp(command, "Download_Prev"))
		{
			m_nDownloadIdx = (m_nDownloadIdx + 3) % 4;
			UpdateLabels();
			return;
		}

		if (!Q_stricmp(command, "ResetStats"))
		{
			engine->ClientCmd_Unrestricted("stats_reset\n");
			return;
		}

		BaseClass::OnCommand(command);
	}

	void COptionsTabClient::OnFileSelected(const char* fullpath)
	{
		if (!fullpath || fullpath[0] == '\0')
			return;

		if (m_bSelectingSprayFile)
		{
			surface()->SetCursor(dc_hourglass);

			ConversionErrorType err = ImgUtl_ConvertToVTFAndDumpVMT(
				fullpath,
				IsPosix() ? "/vgui/logos" : "\\vgui\\logos",
				256,
				256
			);

			if (err == CE_SUCCESS)
			{
				InitLogoList();
				char szRootName[MAX_PATH];
				V_FileBase(fullpath, szRootName, sizeof(szRootName));
				SelectLogoByName(szRootName);
			}

			surface()->SetCursor(dc_user);
		}
		else
		{
			m_pRowAvatarPath->SetValue(fullpath);
			ApplyAvatarPath(fullpath);
		}
	}

	void COptionsTabClient::ApplyAvatarPath(const char* pszPath)
	{
		const char* pszClean = pszPath ? pszPath : "";
		SetConVarStringSafe("rev_avatar_file", pszClean);

		if (steamapicontext && steamapicontext->SteamUtils())
		{
			steamapicontext->SteamUtils()->SetAvatarFile(pszClean);
		}
		RefreshAvatarPreview();
	}

	void COptionsTabClient::RefreshAvatarPreview()
	{
		if (!m_pAvatarPreview)
			return;

		char szPath[MAX_PATH] = { 0 };
		m_pRowAvatarPath->GetValue(szPath, sizeof(szPath));
		if (!szPath[0])
		{
			ConVarRef cvAvatar("rev_avatar_file");
			if (cvAvatar.IsValid())
			{
				Q_strncpy(szPath, cvAvatar.GetString(), sizeof(szPath));
			}
		}

		m_pAvatarPreview->LoadFromFile(szPath);
	}

	void COptionsTabClient::UpdateLabels()
	{
		const wchar_t* dl[4] = {
			LocalizeOrFallback("#AndroidUI_DownloadAll",      L"ALL FILES"),
			LocalizeOrFallback("#AndroidUI_DownloadNoSounds", L"NO SOUNDS"),
			LocalizeOrFallback("#AndroidUI_DownloadMapsOnly", L"MAPS ONLY"),
			LocalizeOrFallback("#AndroidUI_DownloadNone",     L"NONE")
		};
		m_pStepDownloadFilter->SetValueText(dl[m_nDownloadIdx]);

		if (m_LogoNames.IsValidIndex(m_nLogoIdx))
		{
			wchar_t wszLogo[128];
			g_pVGuiLocalize->ConvertANSIToUnicode(m_LogoNames[m_nLogoIdx].String(), wszLogo, sizeof(wszLogo));
			m_pLblLogoName->SetText(wszLogo);
		}
		else
		{
			m_pLblLogoName->SetText(LocalizeOrFallback("#AndroidUI_NoSpray", L"No Spray"));
		}
	}

	void COptionsTabClient::SyncCrosshairPreview()
	{
		Color col = m_pColorSelector->GetSelectedColor();

		m_pCrosshairPreview->SetParams(
			col.r(), col.g(), col.b(), col.a(),
			m_pSliderChSize->GetValue(),
			m_pSliderChThickness->GetValue(),
			(m_pSegChDot->GetSelectedIndex() == 1)
		);
	}
}
