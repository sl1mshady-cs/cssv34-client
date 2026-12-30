#include "cbase.h"
#include "androidui.h"
#include "androidui_controls.h"
#include "androidui_drawers.h"
#include "drawer_servers.h"
#include "drawer_create.h"
#include "drawer_options.h"
#include "drawer_console.h"
#include "cstrikeclientscoreboard.h"
#include <game/client/iviewport.h>
#include <steam/steam_api.h>

#include <filesystem.h>
#include <GameUI/IGameUI.h>
#include <ienginevgui.h>
#include <vgui/ISurface.h>
#include <vgui/IScheme.h>
#include <vgui/ILocalize.h>
#include <vgui/IVGui.h>
#include <vgui/IInput.h>
#include <vgui_controls/EditablePanel.h>
#include <vgui_controls/Label.h>
#include <vgui_controls/TextEntry.h>
#include <vgui_controls/RichText.h>
#include <vgui_controls/Button.h>

#include "c_playerresource.h"
#include "c_cs_playerresource.h"
#include "c_team.h"
#include "hud.h"
#include "hudelement.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;
using namespace AndroidUI;

namespace
{
	struct ChatSegment_t
	{
		Color clr;
		CUtlVector<wchar_t> text;
	};

	CUtlVector<ChatSegment_t> g_ChatSegments;
	bool g_bChatDirty = false;

	wchar_t g_wszHudMenuRaw[2048] = { 0 };
	int g_nHudMenuSlotsMask = 0;
	bool g_bHudMenuActive = false;

	class CInvisibleTeamJoinButton : public Button
	{
		DECLARE_CLASS_SIMPLE(CInvisibleTeamJoinButton, Button);

	public:
		CInvisibleTeamJoinButton(Panel* parent, const char* name, const char* cmd)
			: BaseClass(parent, name, L"")
		{
			SetCommand(cmd);
			SetPaintBackgroundEnabled(false);
			SetPaintBorderEnabled(false);
			SetMouseInputEnabled(true);
		}

		void Paint() override
		{
			if (IsArmed() || IsDepressed())
			{
				int w, h;
				GetSize(w, h);
				surface()->DrawSetColor(255, 255, 255, IsDepressed() ? 32 : 16);
				surface()->DrawFilledRect(0, 0, w, h);
				surface()->DrawSetColor(120, 185, 255, 110);
				surface()->DrawOutlinedRect(0, 0, w, h);
			}
		}
	};

	class CTeamScoreZonePanel : public CCommandForwardPanel
	{
		DECLARE_CLASS_SIMPLE(CTeamScoreZonePanel, CCommandForwardPanel);

	public:
		CTeamScoreZonePanel(Panel* parent, const char* name, int teamId, Color accentCol, const char* joinCmd)
			: BaseClass(parent, name), m_nTeamId(teamId), m_AccentCol(accentCol)
		{
			SetPaintBackgroundEnabled(true);
			SetMouseInputEnabled(true);

			m_pHeaderLabel = new Label(this, "TeamHdr", L"");
			m_pHeaderLabel->SetMouseInputEnabled(false);

			m_pPlayersText = new RichText(this, "TeamPlayers");
			m_pPlayersText->SetVerticalScrollbar(false);
			m_pPlayersText->SetMouseInputEnabled(false);

			m_pJoinOverlayBtn = new CInvisibleTeamJoinButton(this, "InvisibleJoinBtn", joinCmd);
		}

		void ApplySchemeSettings(IScheme* pScheme) override
		{
			BaseClass::ApplySchemeSettings(pScheme);

			HFont hHdr = pScheme->GetFont("Trebuchet18", true);
			if (hHdr == INVALID_FONT)
				hHdr = pScheme->GetFont("Default", true);

			HFont hMono = pScheme->GetFont("DefaultFixed", true);
			if (hMono == INVALID_FONT)
				hMono = hHdr;

			m_pHeaderLabel->SetFont(hHdr);
			m_pHeaderLabel->SetFgColor(m_AccentCol);

			m_pPlayersText->SetFont(hMono);
			m_pPlayersText->SetBgColor(Color(12, 16, 24, 220));
			m_pPlayersText->SetFgColor(Color(235, 240, 245, 255));
		}

		void PerformLayout() override
		{
			BaseClass::PerformLayout();

			int w, h;
			GetSize(w, h);
			int hdrH = PropScale(28);

			m_pHeaderLabel->SetBounds(PropScale(10), 0, w - PropScale(20), hdrH);
			m_pPlayersText->SetBounds(PropScale(4), hdrH, w - PropScale(8), max(20, h - hdrH - PropScale(4)));
			m_pJoinOverlayBtn->SetBounds(0, 0, w, h);
			m_pJoinOverlayBtn->MoveToFront();
		}

		void PaintBackground() override
		{
			int w, h;
			GetSize(w, h);

			surface()->DrawSetColor(14, 18, 27, 235);
			surface()->DrawFilledRect(0, 0, w, h);

			surface()->DrawSetColor(m_AccentCol.r(), m_AccentCol.g(), m_AccentCol.b(), 140);
			surface()->DrawOutlinedRect(0, 0, w, h);

			surface()->DrawSetColor(m_AccentCol);
			surface()->DrawFilledRect(0, 0, PropScale(4), h);
		}

		void RefreshTeamPlayers(const wchar_t* pwszTeamTitle)
		{
			int teamScore = 0;
			C_Team* pTeam = GetGlobalTeam(m_nTeamId);
			if (pTeam)
			{
				teamScore = pTeam->Get_Score();
			}

			wchar_t wszHdr[128];
			V_swprintf_safe(wszHdr, L"%ls   [%ls: %d]   (%ls)",
				pwszTeamTitle,
				LocalizeOrFallback("#AndroidUI_SB_ColScore", L"Score"),
				teamScore,
				LocalizeOrFallback("#AndroidUI_IG_TapToJoin", L"Tap to join"));
			m_pHeaderLabel->SetText(wszHdr);

			m_pPlayersText->SetText(L"");
			if (!g_PR)
				return;

			C_CS_PlayerResource* pCSPR = dynamic_cast<C_CS_PlayerResource*>(g_PR);

			m_pPlayersText->InsertColorChange(Color(150, 165, 185, 255));
			wchar_t cols[256];
			V_swprintf_safe(cols, L"  %-22ls | %-6ls | %-5ls | %-5ls | %ls\n",
				LocalizeOrFallback("#AndroidUI_SB_ColPlayerName", L"Player"),
				LocalizeOrFallback("#AndroidUI_IG_ColStatus", L"Status"),
				LocalizeOrFallback("#AndroidUI_SB_ColScore", L"Score"),
				LocalizeOrFallback("#AndroidUI_IG_ColDeaths", L"Deaths"),
				LocalizeOrFallback("#AndroidUI_SB_ColPing", L"Ping"));
			m_pPlayersText->InsertString(cols);

			bool bAny = false;
			int localIdx = GetLocalPlayerIndex();

			for (int i = 1; i <= gpGlobals->maxClients; ++i)
			{
				if (!g_PR->IsConnected(i) || g_PR->GetTeam(i) != m_nTeamId)
					continue;

				bAny = true;
				const char* pszName = g_PR->GetPlayerName(i);
				int frags = g_PR->GetPlayerScore(i);
				int deaths = g_PR->GetDeaths(i);
				int ping = g_PR->GetPing(i);
				bool bAlive = g_PR->IsAlive(i);

				const wchar_t* pwszStatus = L"";
				if (!bAlive)
				{
					pwszStatus = LocalizeOrFallback("#AndroidUI_IG_Dead", L"DEAD");
				}
				else if (pCSPR && pCSPR->HasC4(i))
				{
					pwszStatus = L"C4";
				}
				else if (pCSPR && pCSPR->IsVIP(i))
				{
					pwszStatus = L"VIP";
				}

				if (i == localIdx)
					m_pPlayersText->InsertColorChange(Color(255, 225, 110, 255));
				else if (!bAlive)
					m_pPlayersText->InsertColorChange(Color(145, 150, 160, 255));
				else
					m_pPlayersText->InsertColorChange(Color(235, 240, 248, 255));

				wchar_t wszName[64];
				g_pVGuiLocalize->ConvertANSIToUnicode(pszName ? pszName : "Player", wszName, sizeof(wszName));

				wchar_t row[256];
				V_swprintf_safe(row, L"  %-22ls | %-6ls | %-5d | %-5d | %d ms\n",
					wszName, pwszStatus, frags, deaths, ping);
				m_pPlayersText->InsertString(row);
			}

			if (!bAny)
			{
				m_pPlayersText->InsertColorChange(Color(120, 125, 135, 255));
				m_pPlayersText->InsertString(LocalizeOrFallback("#AndroidUI_IG_EmptyTeam", L"  (Empty)\n"));
			}
		}

	private:
		int m_nTeamId = 0;
		Color m_AccentCol;
		Label* m_pHeaderLabel = nullptr;
		RichText* m_pPlayersText = nullptr;
		CInvisibleTeamJoinButton* m_pJoinOverlayBtn = nullptr;
	};

	class CInGameDashboardPanel : public EditablePanel
	{
		DECLARE_CLASS_SIMPLE(CInGameDashboardPanel, EditablePanel);

	public:
		CInGameDashboardPanel(Panel* parent) : BaseClass(parent, "InGameDashboardPanel")
		{
			SetPaintBackgroundEnabled(true);
			SetPaintBorderEnabled(false);
			SetKeyBoardInputEnabled(true);
			SetMouseInputEnabled(true);

			m_pScoreboard = new CCSClientScoreBoardDialog(nullptr, true);
			m_pScoreboard->SetParent(GetVPanel());
			m_pScoreboard->SetEmbeddedDashboardMode(true);
			m_pScoreboard->SetVisible(true);

			m_pBtnTeamSpec = new CTouchButton(this, "BtnTeamSpec", LocalizeOrFallback("#AndroidUI_IG_TeamSpec", L"SPECTATORS"), "JoinSpec");
			m_pBtnTeamAuto = new CTouchButton(this, "BtnTeamAuto", LocalizeOrFallback("#AndroidUI_IG_TeamAuto", L"AUTO ASSIGN"), "JoinAuto");
			m_pBtnTeamSpec->SetAccentColor(Color(160, 165, 175, 255));
			m_pBtnTeamAuto->SetAccentColor(Color(85, 195, 120, 255));
			m_pBtnTeamSpec->SetContentAlignment(Label::a_center);
			m_pBtnTeamAuto->SetContentAlignment(Label::a_center);

			m_pChatTitle = new Label(this, "ChatTitle", LocalizeOrFallback("#AndroidUI_IG_QuickChat", L"GAME CHAT"));
			m_pChatHistory = new RichText(this, "ChatHistory");
			m_pChatHistory->SetVerticalScrollbar(true);

			m_pChatInput = new TextEntry(this, "ChatInput");
			m_pChatInput->SetEditable(true);
			m_pChatInput->SetEnabled(true);
			m_pChatInput->SendNewLine(true);
			m_pChatInput->SetAllowNonAsciiCharacters(true);

			m_pBtnChatSend = new CTouchButton(this, "BtnChatSend", LocalizeOrFallback("#AndroidUI_IG_ChatSend", L"SEND"), "SendChat");
			m_pBtnChatSend->SetAccentColor(Color(85, 195, 120, 255));
			m_pBtnChatSend->SetContentAlignment(Label::a_center);

			m_pHudMenuPanel = new CCommandForwardPanel(this, "ServerHudMenuBox");
			m_pHudMenuPanel->SetPaintBackgroundEnabled(true);
			m_pHudMenuPanel->SetVisible(false);

			m_pHudMenuTitle = new Label(m_pHudMenuPanel, "HudMenuTitle", LocalizeOrFallback("#AndroidUI_IG_ServerHudMenu", L"SERVER MENU (HUD)"));
			m_pHudMenuText = new RichText(m_pHudMenuPanel, "HudMenuText");
			m_pHudMenuText->SetVerticalScrollbar(true);

			for (int i = 0; i < 10; ++i)
			{
				int slot = (i + 1) % 10;
				wchar_t wszLabel[16];
				V_swprintf_safe(wszLabel, L"%d", slot);
				char szCmd[32];
				Q_snprintf(szCmd, sizeof(szCmd), "HudMenuSlot_%d", slot);

				m_pHudMenuBtns[i] = new CTouchButton(m_pHudMenuPanel, szCmd, wszLabel, szCmd);
				m_pHudMenuBtns[i]->SetContentAlignment(Label::a_center);
			}
		}

		void ApplySchemeSettings(IScheme* pScheme) override
		{
			BaseClass::ApplySchemeSettings(pScheme);

			HFont hHeader = pScheme->GetFont("Trebuchet18", true);
			if (hHeader == INVALID_FONT)
				hHeader = pScheme->GetFont("Default", true);

			HFont hMono = pScheme->GetFont("DefaultFixed", true);
			if (hMono == INVALID_FONT)
				hMono = hHeader;

			m_pChatTitle->SetFont(hHeader);
			m_pChatTitle->SetFgColor(Color(130, 185, 255, 255));

			m_pHudMenuTitle->SetFont(hHeader);
			m_pHudMenuTitle->SetFgColor(Color(255, 200, 90, 255));

			m_pChatHistory->SetFont(hHeader);
			m_pChatHistory->SetBgColor(Color(11, 14, 21, 240));
			m_pChatHistory->SetFgColor(Color(235, 240, 248, 255));

			m_pHudMenuText->SetFont(hMono);
			m_pHudMenuText->SetBgColor(Color(11, 14, 21, 240));
			m_pHudMenuText->SetFgColor(Color(235, 240, 248, 255));

			m_pChatInput->SetFont(hHeader);
			m_pChatInput->SetBgColor(Color(12, 15, 22, 255));
			m_pChatInput->SetFgColor(Color(255, 255, 255, 255));

			m_pHudMenuPanel->SetBgColor(Color(18, 23, 33, 240));
		}

		void SyncChatHistory()
		{
			if (!g_bChatDirty)
				return;

			m_pChatHistory->SetText(L"");
			for (int i = 0; i < g_ChatSegments.Count(); ++i)
			{
				m_pChatHistory->InsertColorChange(g_ChatSegments[i].clr);
				m_pChatHistory->InsertString(g_ChatSegments[i].text.Base());
			}
			m_pChatHistory->GotoTextEnd();
			g_bChatDirty = false;
		}


		void UpdateLiveData()
		{
			if (!IsVisible())
				return;

			m_pScoreboard->Update();
			SyncChatHistory();
			RefreshHudMenuVisibility();
		}

		void PerformLayout() override
		{
			BaseClass::PerformLayout();

			int w, h;
			GetSize(w, h);
			int pad = PropScale(12);
			int gap = PropScale(8);

			int rightW = clamp((w * 42) / 100, PropScale(260), PropScale(460));
			int leftW = max(200, w - pad * 2 - gap - rightW);
			int rightX = pad + leftW + gap;

			int auxBtnH = PropScale(38);
			int zonesTotalH = max(120, h - pad * 2 - auxBtnH - gap);
			int zoneH = (zonesTotalH - gap) / 2;

			m_pScoreboard->SetVisible(true);
			m_pScoreboard->SetBounds(pad, pad, leftW, zonesTotalH);
			m_pScoreboard->RescaleEmbeddedLayout(leftW, zonesTotalH);
			m_pScoreboard->MoveToFront();

			int auxY = pad + zonesTotalH + gap;
			int halfAuxW = (leftW - gap) / 2;
			m_pBtnTeamSpec->SetBounds(pad, auxY, halfAuxW, auxBtnH);
			m_pBtnTeamAuto->SetBounds(pad + halfAuxW + gap, auxY, leftW - halfAuxW - gap, auxBtnH);

			int hudMenuH = 0;
			if (m_pHudMenuPanel->IsVisible())
			{
				hudMenuH = clamp(h / 2, PropScale(180), PropScale(300));
				int hmY = h - pad - hudMenuH;
				m_pHudMenuPanel->SetBounds(rightX, hmY, rightW, hudMenuH);

				int hmPad = PropScale(8);
				int hmTitleH = PropScale(22);
				int slotH = PropScale(36);
				int slotRowsH = slotH * 2 + PropScale(4);

				m_pHudMenuTitle->SetBounds(hmPad, hmPad, rightW - hmPad * 2, hmTitleH);
				int hmTextY = hmPad + hmTitleH + PropScale(4);
				int hmTextH = max(40, hudMenuH - hmTextY - slotRowsH - hmPad * 2);
				m_pHudMenuText->SetBounds(hmPad, hmTextY, rightW - hmPad * 2, hmTextH);

				int slotStartY = hudMenuH - hmPad - slotRowsH;
				int slotGap = PropScale(4);
				int slotW = (rightW - hmPad * 2 - slotGap * 4) / 5;
				for (int i = 0; i < 10; ++i)
				{
					int r = i / 5;
					int c = i % 5;
					m_pHudMenuBtns[i]->SetBounds(
						hmPad + c * (slotW + slotGap),
						slotStartY + r * (slotH + slotGap),
						slotW,
						slotH);
				}
				hudMenuH += gap;
			}

			int chatAreaH = max(100, h - pad * 2 - hudMenuH);
			int chatTitleH = PropScale(22);
			int chatInputH = PropScale(42);
			int chatHistH = max(40, chatAreaH - chatTitleH - chatInputH - gap * 2);

			m_pChatTitle->SetBounds(rightX, pad, rightW, chatTitleH);
			m_pChatHistory->SetBounds(rightX, pad + chatTitleH + PropScale(4), rightW, chatHistH);

			int inputY = pad + chatTitleH + PropScale(4) + chatHistH + gap;
			int sendW = PropScale(95);
			int editW = max(80, rightW - sendW - gap);

			m_pChatInput->SetBounds(rightX, inputY, editW, chatInputH);
			m_pBtnChatSend->SetBounds(rightX + editW + gap, inputY, sendW, chatInputH);
		}

		void FocusChatInput(bool bTeamChat)
		{
			m_bTeamChat = bTeamChat;
			m_pChatInput->RequestFocus();
		}

		void OnThink() override
		{
			BaseClass::OnThink();

			if (m_bPendingChatSend && Plat_FloatTime() >= m_flPendingChatDeadline)
			{
				FlushPendingChat(false);
			}
		}

		void PaintBackground() override
		{
			int w, h;
			GetSize(w, h);

			surface()->DrawSetColor(16, 20, 28, 225);
			surface()->DrawFilledRect(0, 0, w, h);

			surface()->DrawSetColor(55, 115, 200, 170);
			surface()->DrawOutlinedRect(0, 0, w, h);
		}

		void OnCommand(const char* command) override
		{
			if (!Q_stricmp(command, "JoinT"))
			{
				engine->ClientCmd_Unrestricted("jointeam 2; gameui_hide\n");
				return;
			}
			if (!Q_stricmp(command, "JoinCT"))
			{
				engine->ClientCmd_Unrestricted("jointeam 3; gameui_hide\n");
				return;
			}
			if (!Q_stricmp(command, "JoinSpec"))
			{
				engine->ClientCmd_Unrestricted("jointeam 1; gameui_hide\n");
				return;
			}
			if (!Q_stricmp(command, "JoinAuto"))
			{
				engine->ClientCmd_Unrestricted("jointeam 0; gameui_hide\n");
				return;
			}
			if (!Q_stricmp(command, "ToggleChatMode"))
			{
				m_bTeamChat = !m_bTeamChat;
				return;
			}
			if (!Q_stricmp(command, "SendChat"))
			{
				HandleSendButtonPress();
				return;
			}

			if (!Q_strnicmp(command, "HudMenuSlot_", 12))
			{
				int slot = atoi(command + 12);
				char cmd[64];
				Q_snprintf(cmd, sizeof(cmd), "menuselect %d\n", slot);
				engine->ClientCmd_Unrestricted(cmd);
				return;
			}

			BaseClass::OnCommand(command);
		}

		MESSAGE_FUNC(OnTextNewLine, "TextNewLine")
		{
			SendChatMessage();
		}

	private:
		void HandleSendButtonPress()
		{
			const double flDoubleTapWindow = 0.30;

			if (m_bPendingChatSend && Plat_FloatTime() < m_flPendingChatDeadline)
			{
				FlushPendingChat(true);
				return;
			}

			char szText[256];
			m_pChatInput->GetText(szText, sizeof(szText));
			if (szText[0] == '\0')
				return;

			Q_strncpy(m_szPendingChatText, szText, sizeof(m_szPendingChatText));
			m_pChatInput->SetText("");
			m_bPendingChatSend = true;
			m_flPendingChatDeadline = Plat_FloatTime() + flDoubleTapWindow;
		}

		void FlushPendingChat(bool bForceTeam)
		{
			m_bPendingChatSend = false;
			if (m_szPendingChatText[0] == '\0')
				return;

			bool bUseTeam = bForceTeam || m_bTeamChat;
			char szCmd[300];
			Q_snprintf(szCmd, sizeof(szCmd), "%s \"%s\"\n", bUseTeam ? "say_team" : "say", m_szPendingChatText);
			engine->ClientCmd_Unrestricted(szCmd);

			m_szPendingChatText[0] = '\0';
			m_bTeamChat = false;
		}

		void SendChatMessage()
		{
			char szText[256];
			m_pChatInput->GetText(szText, sizeof(szText));
			if (szText[0] != '\0')
			{
				char szCmd[300];
				Q_snprintf(szCmd, sizeof(szCmd), "%s \"%s\"\n", m_bTeamChat ? "say_team" : "say", szText);
				engine->ClientCmd_Unrestricted(szCmd);
				m_pChatInput->SetText("");
				m_bTeamChat = false;
			}
		}

		bool m_bTeamChat = false;
		bool m_bPendingChatSend = false;
		double m_flPendingChatDeadline = 0.0;
		char m_szPendingChatText[256] = { 0 };

		void RefreshHudMenuVisibility()
		{
			bool bActive = g_bHudMenuActive;
			if (m_pHudMenuPanel->IsVisible() != bActive)
			{
				m_pHudMenuPanel->SetVisible(bActive);
				InvalidateLayout();
			}

			if (bActive)
			{
				m_pHudMenuText->SetText(g_wszHudMenuRaw);
				for (int i = 0; i < 10; ++i)
				{
					int slot = (i + 1) % 10;
					int bit = (slot == 0) ? (1 << 9) : (1 << (slot - 1));
					m_pHudMenuBtns[i]->SetEnabled((g_nHudMenuSlotsMask & bit) != 0);
				}
			}
		}

		int m_nLastChatCount = -1;

		CCSClientScoreBoardDialog* m_pScoreboard = nullptr;
		CTouchButton* m_pBtnTeamSpec = nullptr;
		CTouchButton* m_pBtnTeamAuto = nullptr;

		Label* m_pChatTitle = nullptr;
		RichText* m_pChatHistory = nullptr;
		TextEntry* m_pChatInput = nullptr;
		CTouchButton* m_pBtnChatSend = nullptr;

		CCommandForwardPanel* m_pHudMenuPanel = nullptr;
		Label* m_pHudMenuTitle = nullptr;
		RichText* m_pHudMenuText = nullptr;
		CTouchButton* m_pHudMenuBtns[10] = {};
	};

	class CSidebarPanel : public CCommandForwardPanel
	{
		DECLARE_CLASS_SIMPLE(CSidebarPanel, CCommandForwardPanel);

	public:
		CSidebarPanel(Panel* parent) : BaseClass(parent, "SidebarPanel")
		{
			SetPaintBackgroundEnabled(true);
			SetPaintBorderEnabled(false);
		}

		void PaintBackground() override
		{
			int w, h;
			GetSize(w, h);

			surface()->DrawSetColor(15, 19, 27, 255);
			surface()->DrawFilledRect(0, 0, w, h);

			surface()->DrawSetColor(50, 95, 165, 220);
			surface()->DrawFilledRect(w - PropScale(2), 0, w, h);
		}
	};

	class CAndroidMainMenu : public EditablePanel
	{
		DECLARE_CLASS_SIMPLE(CAndroidMainMenu, EditablePanel);

	public:
		CAndroidMainMenu(VPANEL parent) : BaseClass(nullptr, "AndroidMainMenu")
		{
			SetParent(parent);
			SetProportional(false);
			SetKeyBoardInputEnabled(true);
			SetMouseInputEnabled(true);
			SetPaintBackgroundEnabled(true);
			MakePopup(false, true);

			m_pInGamePanel = new CInGameDashboardPanel(this);

			m_pDrawer = new CSlideDrawerPanel(this);
			m_pDrawer->SetVisible(false);

			m_pServersContent = new CServersDrawerContent(m_pDrawer);
			m_pCreateContent = new CCreateDrawerContent(m_pDrawer);
			m_pOptionsContent = new COptionsDrawerContent(m_pDrawer);
			m_pConsoleContent = new CConsoleDrawerContent(m_pDrawer);

			m_pServersContent->SetVisible(false);
			m_pCreateContent->SetVisible(false);
			m_pOptionsContent->SetVisible(false);
			m_pConsoleContent->SetVisible(false);

			m_pSidebar = new CSidebarPanel(this);

			m_pTitleLabel = new Label(m_pSidebar, "TitleLabel", L"cssv34-client");
			m_pSubtitleLabel = new Label(m_pSidebar, "SubtitleLabel", L"STEAM_ID_PENDING");
			UpdateUserSteamIDLabel();

			m_pBtnResume = new CTouchButton(m_pSidebar, "BtnResume", LocalizeOrFallback("#AndroidUI_Menu_Resume", L"RESUME"), "ResumeGame");
			m_pBtnDisconnect = new CTouchButton(m_pSidebar, "BtnDisconnect", LocalizeOrFallback("#AndroidUI_Menu_Disconnect", L"DISCONNECT"), "Disconnect");
			m_pBtnServers = new CTouchButton(m_pSidebar, "BtnServers", LocalizeOrFallback("#AndroidUI_Menu_Servers", L"SERVERS"), "ToggleDrawer_Servers");
			m_pBtnCreate = new CTouchButton(m_pSidebar, "BtnCreate", LocalizeOrFallback("#AndroidUI_Menu_Create", L"CREATE"), "ToggleDrawer_Create");
			m_pBtnOptions = new CTouchButton(m_pSidebar, "BtnOptions", LocalizeOrFallback("#AndroidUI_Menu_Options", L"OPTIONS"), "ToggleDrawer_Options");
			m_pBtnConsole = new CTouchButton(m_pSidebar, "BtnConsole", LocalizeOrFallback("#AndroidUI_Menu_Console", L"CONSOLE"), "ToggleDrawer_Console");
			m_pBtnQuit = new CTouchButton(m_pSidebar, "BtnQuit", LocalizeOrFallback("#AndroidUI_Menu_Quit", L"QUIT"), "Quit");

			bool bConnected = IsConnectedToServer();
			bool bShowDash = ShouldShowDashboard();
			m_pInGamePanel->SetVisible(bShowDash);
			m_pBtnResume->SetVisible(bConnected);
			m_pBtnDisconnect->SetVisible(bConnected);

			ivgui()->AddTickSignal(GetVPanel(), 100);
		}

		~CAndroidMainMenu() override
		{
			ivgui()->RemoveTickSignal(GetVPanel());
		}

		void OpenChatWithFocus(bool bTeamChat)
		{
			if (!ShouldShowDashboard())
				return;

			CloseDrawer();
			m_pInGamePanel->SetVisible(true);
			m_pInGamePanel->FocusChatInput(bTeamChat);
		}

		void UpdateUserSteamIDLabel()
		{
			if (!m_pSubtitleLabel)
				return;

			uint64 ulSteamID = 0;
			if (steamapicontext && steamapicontext->SteamUser())
			{
				CSteamID sid = steamapicontext->SteamUser()->GetSteamID();
				if (sid.IsValid())
				{
					ulSteamID = sid.ConvertToUint64();
				}
			}

			if (ulSteamID == m_ulLastDisplayedSteamID && ulSteamID != 0)
				return;

			m_ulLastDisplayedSteamID = ulSteamID;

			if (ulSteamID != 0)
			{
				uint32 accountID = static_cast<uint32>(ulSteamID & 0xFFFFFFFFULL);
				uint32 y = accountID & 1;
				uint32 z = accountID >> 1;

				wchar_t wszSteamID[64];
				V_swprintf_safe(wszSteamID, L"STEAM_0:%u:%u", y, z);
				m_pSubtitleLabel->SetText(wszSteamID);
			}
			else
			{
				m_pSubtitleLabel->SetText(L"STEAM_ID_PENDING");
			}
		}

		void ApplySchemeSettings(IScheme* pScheme) override
		{
			BaseClass::ApplySchemeSettings(pScheme);

			HFont titleFont = pScheme->GetFont("Trebuchet18", true);
			if (titleFont == INVALID_FONT)
				titleFont = pScheme->GetFont("Default", true);

			HFont subFont = pScheme->GetFont("DefaultSmall", true);
			if (subFont == INVALID_FONT)
				subFont = pScheme->GetFont("Default", true);

			m_pTitleLabel->SetFont(titleFont);
			m_pTitleLabel->SetFgColor(Color(255, 255, 255, 255));

			m_pSubtitleLabel->SetFont(subFont);
			m_pSubtitleLabel->SetFgColor(Color(130, 185, 255, 255));
		}


		void OnTick() override
		{
			BaseClass::OnTick();

			int w, h;
			surface()->GetScreenSize(w, h);
			if (w > 0 && h > 0 && (GetWide() != w || GetTall() != h))
			{
				SetSize(w, h);
				InvalidateLayout(true);
				if (m_pDrawer) m_pDrawer->InvalidateLayout(true);
				if (m_pSidebar) m_pSidebar->InvalidateLayout(true);
				if (m_pInGamePanel) m_pInGamePanel->InvalidateLayout(true);
			}

			UpdateContextPanels();

			UpdateUserSteamIDLabel();

			if (m_pInGamePanel->IsVisible())
			{
				m_pInGamePanel->UpdateLiveData();
			}
		}

		void OnThink() override
		{
			BaseClass::OnThink();

			float speed = 10.0f * gpGlobals->frametime;
			if (speed > 0.35f)
				speed = 0.35f;

			if (fabsf(m_flDrawerProgress - m_flDrawerTarget) > 0.001f)
			{
				m_flDrawerProgress += (m_flDrawerTarget - m_flDrawerProgress) * speed;
				if (fabsf(m_flDrawerProgress - m_flDrawerTarget) < 0.01f)
				{
					m_flDrawerProgress = m_flDrawerTarget;
				}
				UpdateDrawerBounds();
			}
		}

		void PerformLayout() override
		{
			BaseClass::PerformLayout();

			int w, h;
			surface()->GetScreenSize(w, h);
			SetBounds(0, 0, w, h);

			UpdateContextPanels();
			UpdateUserSteamIDLabel();

			int sidebarW = GetSidebarWidth();
			m_pSidebar->SetBounds(0, 0, sidebarW, h);

			int padLeft = PropScale(20);
			int btnW = sidebarW - padLeft * 2;
			int btnH = PropScale(52);
			int btnGap = PropScale(10);

			int curY = PropScale(24);

			CTouchButton* buttons[] = {
				m_pBtnResume,
				m_pBtnDisconnect,
				m_pBtnServers,
				m_pBtnCreate,
				m_pBtnOptions,
				m_pBtnConsole,
				m_pBtnQuit
			};

			for (CTouchButton* pBtn : buttons)
			{
				if (pBtn && pBtn->IsVisible())
				{
					pBtn->SetBounds(padLeft, curY, btnW, btnH);
					curY += btnH + btnGap;
				}
			}

			int bottomPad = PropScale(20);
			int subH = PropScale(20);
			int titleH = PropScale(30);
			int subY = h - bottomPad - subH;
			int titleY = subY - PropScale(2) - titleH;

			m_pTitleLabel->SetBounds(padLeft, titleY, btnW, titleH);
			m_pSubtitleLabel->SetBounds(padLeft, subY, btnW, subH);

			int contentMargin = PropScale(16);
			int contentX = sidebarW + contentMargin;
			int contentY = contentMargin;
			int contentW = max(200, w - contentX - contentMargin);
			int contentH = max(200, h - contentY * 2);

			m_pInGamePanel->SetBounds(contentX, contentY, contentW, contentH);

			UpdateDrawerBounds();
			m_pSidebar->MoveToFront();
		}

		void PaintBackground() override
		{
			int w, h;
			GetSize(w, h);

			bool bConnected = IsConnectedToServer();
			surface()->DrawSetColor(10, 13, 18, bConnected ? 155 : 230);
			surface()->DrawFilledRect(0, 0, w, h);
		}

		void OnCommand(const char* command) override
		{
			if (!Q_stricmp(command, "ResumeGame"))
			{
				CloseDrawer();
				engine->ClientCmd_Unrestricted("gameui_hide\n");
				return;
			}
			if (!Q_stricmp(command, "Disconnect"))
			{
				CloseDrawer();
				engine->ClientCmd_Unrestricted("disconnect\n");
				return;
			}
			if (!Q_stricmp(command, "ToggleDrawer_Servers"))
			{
				ToggleDrawer(DRAWER_SERVERS);
				return;
			}
			if (!Q_stricmp(command, "ToggleDrawer_Create"))
			{
				ToggleDrawer(DRAWER_CREATE);
				return;
			}
			if (!Q_stricmp(command, "ToggleDrawer_Options"))
			{
				ToggleDrawer(DRAWER_OPTIONS);
				return;
			}
			if (!Q_stricmp(command, "ToggleDrawer_Console"))
			{
				ToggleDrawer(DRAWER_CONSOLE);
				return;
			}
			if (!Q_stricmp(command, "CloseDrawer"))
			{
				CloseDrawer();
				return;
			}
			if (!Q_stricmp(command, "Quit"))
			{
				engine->ClientCmd_Unrestricted("quit\n");
				return;
			}

			BaseClass::OnCommand(command);
		}

	private:
		int GetSidebarWidth() const
		{
			int w, h;
			surface()->GetScreenSize(w, h);
			return clamp(PropScale(250), 190, w / 3);
		}

		int GetDrawerWidth() const
		{
			int w, h;
			surface()->GetScreenSize(w, h);
			return max(100, w - GetSidebarWidth());
		}

		void ToggleDrawer(DrawerSection_t section)
		{
			if (m_flDrawerTarget > 0.5f && m_pDrawer->GetSection() == section)
			{
				CloseDrawer();
				return;
			}

			switch (section)
			{
			case DRAWER_SERVERS:
				m_pDrawer->SetContent(DRAWER_SERVERS, LocalizeOrFallback("#AndroidUI_Drawer_Servers", L"FIND SERVERS"), m_pServersContent);
				break;
			case DRAWER_CREATE:
				m_pDrawer->SetContent(DRAWER_CREATE, LocalizeOrFallback("#AndroidUI_Drawer_Create", L"CREATE SERVER"), m_pCreateContent);
				break;
			case DRAWER_OPTIONS:
				m_pDrawer->SetContent(DRAWER_OPTIONS, LocalizeOrFallback("#AndroidUI_Drawer_Options", L"GAME OPTIONS"), m_pOptionsContent);
				break;
			case DRAWER_CONSOLE:
				m_pDrawer->SetContent(DRAWER_CONSOLE, LocalizeOrFallback("#AndroidUI_Drawer_Console", L"DEVELOPER CONSOLE"), m_pConsoleContent);
				break;
			default:
				return;
			}

			m_pDrawer->SetVisible(true);
			m_pDrawer->MoveToFront();
			m_pSidebar->MoveToFront();
			m_flDrawerTarget = 1.0f;
			UpdateTabHighlights(section);
		}

		void CloseDrawer()
		{
			m_flDrawerTarget = 0.0f;
			UpdateTabHighlights(DRAWER_NONE);
		}

		void UpdateTabHighlights(DrawerSection_t active)
		{
			m_pBtnServers->SetActiveState(active == DRAWER_SERVERS);
			m_pBtnCreate->SetActiveState(active == DRAWER_CREATE);
			m_pBtnOptions->SetActiveState(active == DRAWER_OPTIONS);
			m_pBtnConsole->SetActiveState(active == DRAWER_CONSOLE);
		}

		void UpdateDrawerBounds()
		{
			if (m_flDrawerProgress <= 0.001f && m_flDrawerTarget <= 0.0f)
			{
				m_pDrawer->SetVisible(false);
				return;
			}

			int w, h;
			surface()->GetScreenSize(w, h);

			int sidebarW = GetSidebarWidth();
			int drawerW = GetDrawerWidth();

			int curX = sidebarW - drawerW + static_cast<int>(drawerW * m_flDrawerProgress);
			m_pDrawer->SetVisible(true);
			m_pDrawer->SetBounds(curX, 0, drawerW, h);
		}

		bool IsConnectedToServer() const
		{
			return engine && engine->IsInGame() && !engine->IsLevelMainMenuBackground();
		}

		bool ShouldShowDashboard() const
		{
			return NeedsAndroidUI() && IsConnectedToServer();
		}

		void UpdateContextPanels()
		{
			bool bConnected = IsConnectedToServer();
			bool bShowDash = ShouldShowDashboard();
			bool bLayoutDirty = false;

			if (m_pBtnResume->IsVisible() != bConnected)
			{
				m_pBtnResume->SetVisible(bConnected);
				bLayoutDirty = true;
			}

			if (m_pBtnDisconnect->IsVisible() != bConnected)
			{
				m_pBtnDisconnect->SetVisible(bConnected);
				bLayoutDirty = true;
			}

			if (m_pInGamePanel->IsVisible() != bShowDash)
			{
				m_pInGamePanel->SetVisible(bShowDash);
				if (bShowDash)
				{
					m_pInGamePanel->UpdateLiveData();
				}
				bLayoutDirty = true;
			}

			if (bLayoutDirty)
			{
				InvalidateLayout();
			}
		}

		uint64 m_ulLastDisplayedSteamID = 0;

		Label* m_pTitleLabel = nullptr;
		Label* m_pSubtitleLabel = nullptr;

		CTouchButton* m_pBtnResume = nullptr;
		CTouchButton* m_pBtnDisconnect = nullptr;
		CTouchButton* m_pBtnServers = nullptr;
		CTouchButton* m_pBtnCreate = nullptr;
		CTouchButton* m_pBtnOptions = nullptr;
		CTouchButton* m_pBtnConsole = nullptr;
		CTouchButton* m_pBtnQuit = nullptr;

		CInGameDashboardPanel* m_pInGamePanel = nullptr;
		CSlideDrawerPanel* m_pDrawer = nullptr;
		CSidebarPanel* m_pSidebar = nullptr;

		CServersDrawerContent* m_pServersContent = nullptr;
		CCreateDrawerContent* m_pCreateContent = nullptr;
		COptionsDrawerContent* m_pOptionsContent = nullptr;
		CConsoleDrawerContent* m_pConsoleContent = nullptr;

		float m_flDrawerProgress = 0.0f;
		float m_flDrawerTarget = 0.0f;
	};

	CSysModule* g_hGameUIModule = nullptr;
	CreateInterfaceFn g_GameUIFactory = nullptr;
	IGameUI* g_pGameUI = nullptr;
	CAndroidMainMenu* g_pAndroidMainMenu = nullptr;
}

bool AndroidUI::NeedsAndroidUI()
{
#ifdef ANDROID
	return true;
#else
	return CommandLine() && (CommandLine()->CheckParm("-androidui") != NULL);
#endif
}

void AndroidUI::PushChatLine(Color clr, const wchar_t* pwszText)
{
	if (!pwszText || !pwszText[0])
		return;

	int len = wcslen(pwszText);
	int idx = g_ChatSegments.AddToTail();
	g_ChatSegments[idx].clr = clr;
	g_ChatSegments[idx].text.CopyArray(pwszText, len + 1);

	while (g_ChatSegments.Count() > 300)
	{
		g_ChatSegments.Remove(0);
	}

	g_bChatDirty = true;
	if (g_pAndroidMainMenu)
	{
		g_pAndroidMainMenu->OnTick();
	}
}

void AndroidUI::PushChatNewLine()
{
	PushChatLine(Color(235, 240, 248, 255), L"\n");
}

void AndroidUI::FocusDashboardChat(bool bTeamChat)
{
	if (!NeedsAndroidUI())
		return;

	engine->ClientCmd_Unrestricted("gameui_activate\n");
	if (g_pAndroidMainMenu)
	{
		g_pAndroidMainMenu->OpenChatWithFocus(bTeamChat);
	}
}

void AndroidUI::SetServerHudMenu(const wchar_t* pwszText, int validSlotsMask, bool bActive)
{
	g_bHudMenuActive = bActive;
	g_nHudMenuSlotsMask = validSlotsMask;
	if (bActive && pwszText)
	{
		V_wcsncpy(g_wszHudMenuRaw, pwszText, sizeof(g_wszHudMenuRaw));
	}
	else
	{
		g_wszHudMenuRaw[0] = L'\0';
	}

	if (g_pAndroidMainMenu)
	{
		g_pAndroidMainMenu->OnTick();
	}
}

void AndroidUI::Init()
{
	if (g_pAndroidMainMenu)
		return;

	if (!g_pFullFileSystem)
	{
		Warning("AndroidUI: g_pFullFileSystem is null\n");
		return;
	}

	const char* szDllName = "GameUI";
	g_hGameUIModule = g_pFullFileSystem->LoadModule(szDllName, "EXECUTABLE_PATH", true);
	if (!g_hGameUIModule)
	{
		Warning("AndroidUI: Failed to load %s module\n", szDllName);
		return;
	}

	g_GameUIFactory = Sys_GetFactory(g_hGameUIModule);
	if (!g_GameUIFactory)
	{
		Warning("AndroidUI: Failed to get factory from %s\n", szDllName);
		g_pFullFileSystem->UnloadModule(g_hGameUIModule);
		g_hGameUIModule = nullptr;
		return;
	}

	g_pGameUI = static_cast<IGameUI*>(g_GameUIFactory(GAMEUI_INTERFACE_VERSION, nullptr));
	if (!g_pGameUI)
	{
		Warning("AndroidUI: Failed to acquire %s\n", GAMEUI_INTERFACE_VERSION);
		g_pFullFileSystem->UnloadModule(g_hGameUIModule);
		g_hGameUIModule = nullptr;
		g_GameUIFactory = nullptr;
		return;
	}

	VPANEL rootPanel = enginevgui ? enginevgui->GetPanel(PANEL_GAMEUIDLL) : INVALID_PANEL;
	if (rootPanel == INVALID_PANEL)
	{
		Warning("AndroidUI: PANEL_GAMEUIDLL is invalid\n");
		g_pGameUI = nullptr;
		g_pFullFileSystem->UnloadModule(g_hGameUIModule);
		g_hGameUIModule = nullptr;
		g_GameUIFactory = nullptr;
		return;
	}

	if (g_pVGuiLocalize)
	{
		g_pVGuiLocalize->AddFile("resource/androidui_%language%.txt", "MOD", true);
	}

	g_pAndroidMainMenu = new CAndroidMainMenu(rootPanel);
	g_pGameUI->SetMainMenuOverride(g_pAndroidMainMenu->GetVPanel());
}

void AndroidUI::Shutdown()
{
	if (g_pGameUI)
	{
		g_pGameUI->SetMainMenuOverride(0);
		g_pGameUI = nullptr;
	}

	if (g_pAndroidMainMenu)
	{
		g_pAndroidMainMenu->MarkForDeletion();
		g_pAndroidMainMenu = nullptr;
	}

	g_GameUIFactory = nullptr;

	if (g_hGameUIModule && g_pFullFileSystem)
	{
		g_pFullFileSystem->UnloadModule(g_hGameUIModule);
		g_hGameUIModule = nullptr;
	}
}
