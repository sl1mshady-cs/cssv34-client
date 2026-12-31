//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#include "androidui.h"
#include "drawer_console.h"

#include <vgui/IInput.h>
#include <vgui/IScheme.h>
#include <vgui/ISurface.h>
#include <vgui/ILocalize.h>
#include <vgui/KeyCode.h>
#include <vgui_controls/RichText.h>
#include <vgui_controls/TextEntry.h>
#include <tier1/convar.h>
#include <tier1/convar_serverbounded.h>
#include <filesystem.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

namespace
{
	class CConsoleTouchEntry : public TextEntry
	{
		DECLARE_CLASS_SIMPLE(CConsoleTouchEntry, TextEntry);

	public:
		CConsoleTouchEntry(Panel* parent, const char* name) : BaseClass(parent, name)
		{
			SetAllowNonAsciiCharacters(true);
			SetEditable(true);
			SetEnabled(true);
			SetKeyBoardInputEnabled(true);
			SetMouseInputEnabled(true);
		}

		void OnKeyCodeTyped(KeyCode code) override
		{
			if (code == KEY_TAB || code == KEY_UP || code == KEY_DOWN)
			{
				if (GetParent())
					GetParent()->OnKeyCodeTyped(code);
				return;
			}
			if (code == KEY_ENTER)
			{
				if (AndroidUI::NeedsAndroidUI())
				{
					return;
				}
			}
			BaseClass::OnKeyCodeTyped(code);
		}
	};

	ConCommand* FindAutoCompleteCommandFromPartial(const char* partial)
	{
		char command[256];
		Q_strncpy(command, partial, sizeof(command));

		char* space = Q_strstr(command, " ");
		if (space)
			*space = '\0';

		ConCommand* cmd = g_pCVar ? g_pCVar->FindCommand(command) : nullptr;
		if (!cmd || !cmd->CanAutoComplete())
			return nullptr;

		return cmd;
	}
}

namespace AndroidUI
{
	CConsoleDrawerContent::CConsoleDrawerContent(Panel* parent)
		: BaseClass(parent, "ConsoleDrawerContent")
	{
		SetKeyBoardInputEnabled(true);
		SetMouseInputEnabled(true);
		SetProportional(true);

		m_PrintColor = Color(225, 232, 240, 255);
		m_DPrintColor = Color(215, 195, 95, 255);

		m_pHistory = new RichText(this, "ConsoleHistory");
		m_pHistory->SetVerticalScrollbar(true);
		m_pHistory->GotoTextEnd();

		m_pSuggestBox = new CCommandForwardPanel(this, "SuggestBox");
		m_pSuggestBox->SetVisible(false);

		for (int i = 0; i < MAX_SUGGESTION_BUTTONS; ++i)
		{
			char btnName[32], btnCmd[32];
			Q_snprintf(btnName, sizeof(btnName), "SuggestBtn_%d", i);
			Q_snprintf(btnCmd, sizeof(btnCmd), "PickSuggest_%d", i);

			m_pSuggestBtns[i] = new CTouchButton(m_pSuggestBox, btnName, L"", btnCmd);
			m_pSuggestBtns[i]->SetAccentColor(Color(95, 175, 255, 255));
			m_pSuggestBtns[i]->SetVisible(false);
		}

		m_pCmdInput = new CConsoleTouchEntry(this, "ConsoleEntry");
		m_pCmdInput->AddActionSignalTarget(this);
		m_pCmdInput->SendNewLine(true);

		bool bAndroidUI = NeedsAndroidUI();
		const wchar_t* pSubmitLabel = bAndroidUI
			? LocalizeOrFallback("#AndroidUI_Console_Submit", L"SUBMIT")
			: L">";

		m_pBtnSubmit = new CTouchButton(this, "BtnSubmit", pSubmitLabel, "SubmitCmd");
		m_pBtnClear = new CTouchButton(this, "BtnClear", LocalizeOrFallback("#AndroidUI_Console_Clear", L"CLEAR"), "ClearLog");
		m_pBtnCondump = new CTouchButton(this, "BtnCondump", LocalizeOrFallback("#AndroidUI_Console_Dump", L"DUMP"), "DumpLog");

		m_pBtnSubmit->SetAccentColor(Color(85, 195, 120, 255));
		m_pBtnSubmit->SetContentAlignment(Label::a_center);
		m_pBtnClear->SetContentAlignment(Label::a_center);
		m_pBtnCondump->SetContentAlignment(Label::a_center);

		if (g_pCVar)
		{
			g_pCVar->InstallConsoleDisplayFunc(this);
		}
	}

	CConsoleDrawerContent::~CConsoleDrawerContent()
	{
		if (g_pCVar)
		{
			g_pCVar->RemoveConsoleDisplayFunc(this);
		}
		m_Suggestions.Purge();
		m_CommandHistory.Purge();
	}

	void CConsoleDrawerContent::OnDrawerOpened()
	{
		m_pHistory->GotoTextEnd();
		m_pCmdInput->RequestFocus();
	}

	void CConsoleDrawerContent::ApplySchemeSettings(IScheme* pScheme)
	{
		BaseClass::ApplySchemeSettings(pScheme);

		HFont logFont = pScheme->GetFont("DefaultFixed", true);
		if (logFont == INVALID_FONT)
			logFont = pScheme->GetFont("Default", true);

		HFont inputFont = pScheme->GetFont("Trebuchet18", true);
		if (inputFont == INVALID_FONT)
			inputFont = logFont;

		m_pHistory->SetFont(logFont);
		m_pHistory->SetBgColor(Color(10, 13, 19, 245));
		m_pHistory->SetFgColor(m_PrintColor);

		m_pCmdInput->SetFont(inputFont);
		m_pCmdInput->SetBgColor(Color(12, 16, 24, 255));
		m_pCmdInput->SetFgColor(Color(255, 255, 255, 255));
	}

	void CConsoleDrawerContent::PerformLayout()
	{
		BaseClass::PerformLayout();

		int w, h;
		GetSize(w, h);

		int gap = PropScale(8);
		int inputH = PropScale(48);
		int toolbarH = PropScale(42);
		int btnGap = PropScale(6);

		int toolY = h - toolbarH;
		int halfBtnW = (w - btnGap) / 2;
		m_pBtnClear->SetBounds(0, toolY, halfBtnW, toolbarH);
		m_pBtnCondump->SetBounds(halfBtnW + btnGap, toolY, w - halfBtnW - btnGap, toolbarH);

		int inputY = toolY - gap - inputH;
		bool bAndroidUI = NeedsAndroidUI();
		int submitW = bAndroidUI ? PropScale(110) : inputH;
		int inputW = max(60, w - submitW - btnGap);

		m_pCmdInput->SetBounds(0, inputY, inputW, inputH);
		m_pBtnSubmit->SetBounds(inputW + btnGap, inputY, submitW, inputH);

		int suggestH = 0;
		if (m_pSuggestBox->IsVisible() && m_Suggestions.Count() > 0)
		{
			int visibleCount = min(m_Suggestions.Count(), (int)MAX_SUGGESTION_BUTTONS);
			int cols = (w >= PropScale(480)) ? 2 : 1;
			int rows = (visibleCount + cols - 1) / cols;
			int rowH = PropScale(38);
			int sGap = PropScale(4);

			suggestH = rows * rowH + max(0, rows - 1) * sGap + gap;
			int suggestY = inputY - suggestH;
			m_pSuggestBox->SetBounds(0, suggestY, w, suggestH - gap);

			int colW = (cols == 2) ? (w - sGap) / 2 : w;
			for (int i = 0; i < MAX_SUGGESTION_BUTTONS; ++i)
			{
				if (i < visibleCount)
				{
					int c = i % cols;
					int r = i / cols;
					m_pSuggestBtns[i]->SetVisible(true);
					m_pSuggestBtns[i]->SetBounds(c * (colW + sGap), r * (rowH + sGap), colW, rowH);
				}
				else
				{
					m_pSuggestBtns[i]->SetVisible(false);
				}
			}
		}

		int logH = max(PropScale(80), inputY - gap - suggestH);
		m_pHistory->SetBounds(0, 0, w, logH);
	}

	void CConsoleDrawerContent::ColorPrint(const Color& clr, const char* msg)
	{
		if (!m_pHistory || !msg)
			return;

		m_pHistory->InsertColorChange(clr);
		m_pHistory->InsertString(msg);
	}

	void CConsoleDrawerContent::Print(const char* msg)
	{
		ColorPrint(m_PrintColor, msg);
	}

	void CConsoleDrawerContent::DPrint(const char* msg)
	{
		ColorPrint(m_DPrintColor, msg);
	}

	void CConsoleDrawerContent::GetConsoleText(char* pchText, size_t bufSize) const
	{
		if (!pchText || bufSize == 0)
			return;

		wchar_t* temp = new wchar_t[bufSize];
		m_pHistory->GetText(0, temp, bufSize * sizeof(wchar_t));
		g_pVGuiLocalize->ConvertUnicodeToANSI(temp, pchText, bufSize);
		delete[] temp;
	}

	void CConsoleDrawerContent::OnTextChanged(Panel* panel)
	{
		if (panel != m_pCmdInput || m_bIgnoreTextChange)
			return;

		char szText[256];
		m_pCmdInput->GetText(szText, sizeof(szText));

		RebuildSuggestions(szText);
		UpdateSuggestionButtons();
	}

	void CConsoleDrawerContent::OnTextNewLine()
	{
		SubmitCommand();
	}

	void CConsoleDrawerContent::OnKeyCodeTyped(KeyCode code)
	{
		if (code == KEY_TAB)
		{
			if (m_Suggestions.Count() > 0)
			{
				char cmd[32];
				Q_snprintf(cmd, sizeof(cmd), "PickSuggest_0");
				OnCommand(cmd);
			}
			return;
		}
		if (code == KEY_UP)
		{
			CycleHistory(false);
			return;
		}
		if (code == KEY_DOWN)
		{
			CycleHistory(true);
			return;
		}

		BaseClass::OnKeyCodeTyped(code);
	}

	void CConsoleDrawerContent::OnCommand(const char* command)
	{
		if (!Q_stricmp(command, "SubmitCmd"))
		{
			SubmitCommand();
			return;
		}
		if (!Q_stricmp(command, "ClearLog"))
		{
			m_pHistory->SetText("");
			m_pHistory->GotoTextEnd();
			return;
		}
		if (!Q_stricmp(command, "DumpLog"))
		{
			DumpConsoleTextToFile();
			return;
		}
		if (!Q_strnicmp(command, "PickSuggest_", 12))
		{
			int idx = atoi(command + 12);
			if (m_Suggestions.IsValidIndex(idx))
			{
				char completed[256];
				Q_strncpy(completed, m_Suggestions[idx].insertText.String(), sizeof(completed) - 2);
				if (!Q_strstr(completed, " "))
				{
					Q_strncat(completed, " ", sizeof(completed), COPY_ALL_CHARACTERS);
				}

				m_bIgnoreTextChange = true;
				m_pCmdInput->SetText(completed);
				m_pCmdInput->GotoTextEnd();
				m_pCmdInput->SelectNone();
				m_bIgnoreTextChange = false;

				RebuildSuggestions(completed);
				UpdateSuggestionButtons();
				m_pCmdInput->RequestFocus();
			}
			return;
		}

		BaseClass::OnCommand(command);
	}

	void CConsoleDrawerContent::SubmitCommand()
	{
		char szCommand[256];
		m_pCmdInput->GetText(szCommand, sizeof(szCommand));
		if (szCommand[0] == '\0')
			return;

		Print("] ");
		Print(szCommand);
		Print("\n");

		char fullCmd[264];
		Q_snprintf(fullCmd, sizeof(fullCmd), "%s\n", szCommand);
		engine->ClientCmd_Unrestricted(fullCmd);

		AddToHistory(szCommand);
		m_iHistoryCursor = -1;

		m_bIgnoreTextChange = true;
		m_pCmdInput->SetText("");
		m_bIgnoreTextChange = false;

		m_Suggestions.Purge();
		UpdateSuggestionButtons();
		m_pHistory->GotoTextEnd();
		m_pCmdInput->RequestFocus();
	}

	void CConsoleDrawerContent::RebuildSuggestions(const char* text)
	{
		m_Suggestions.Purge();

		if (!text || text[0] == '\0')
			return;

		int len = Q_strlen(text);

		const char* space = Q_strstr(text, " ");
		if (space)
		{
			ConCommand* pCommand = FindAutoCompleteCommandFromPartial(text);
			if (!pCommand)
				return;

			CUtlVector<CUtlString> commands;
			int count = pCommand->AutoCompleteSuggest(text, commands);
			for (int i = 0; i < count && m_Suggestions.Count() < MAX_SUGGESTION_BUTTONS; ++i)
			{
				SuggestionItem_t item;
				item.displayText = commands[i];
				item.insertText = commands[i];
				item.isCommand = true;
				m_Suggestions.AddToTail(item);
			}
			return;
		}

		if (!g_pCVar)
			return;

		const ConCommandBase* cmd = g_pCVar->GetCommands();
		while (cmd)
		{
			if (cmd->IsFlagSet(FCVAR_DEVELOPMENTONLY) || cmd->IsFlagSet(FCVAR_HIDDEN))
			{
				cmd = cmd->GetNext();
				continue;
			}

			if (!Q_strnicmp(text, cmd->GetName(), len))
			{
				SuggestionItem_t item;
				item.insertText = cmd->GetName();

				if (!cmd->IsCommand())
				{
					item.isCommand = false;
					const ConVar* var = static_cast<const ConVar*>(cmd);
					const ConVar_ServerBounded* pBounded = dynamic_cast<const ConVar_ServerBounded*>(var);

					char valBuf[128];
					if (pBounded || var->IsFlagSet(FCVAR_NEVER_AS_STRING))
					{
						int intVal = pBounded ? pBounded->GetInt() : var->GetInt();
						float floatVal = pBounded ? pBounded->GetFloat() : var->GetFloat();
						if (floatVal == intVal)
							Q_snprintf(valBuf, sizeof(valBuf), "%d", intVal);
						else
							Q_snprintf(valBuf, sizeof(valBuf), "%.2f", floatVal);
					}
					else
					{
						Q_strncpy(valBuf, var->GetString(), sizeof(valBuf));
					}

					char disp[256];
					Q_snprintf(disp, sizeof(disp), "%s = \"%s\"", var->GetName(), valBuf);
					item.displayText = disp;
				}
				else
				{
					item.isCommand = true;
					item.displayText = cmd->GetName();
				}

				m_Suggestions.AddToTail(item);
			}

			cmd = cmd->GetNext();
		}

		for (int i = 0; i < m_Suggestions.Count(); ++i)
		{
			for (int j = i + 1; j < m_Suggestions.Count(); ++j)
			{
				if (Q_stricmp(m_Suggestions[i].insertText.String(), m_Suggestions[j].insertText.String()) > 0)
				{
					SuggestionItem_t tmp = m_Suggestions[i];
					m_Suggestions[i] = m_Suggestions[j];
					m_Suggestions[j] = tmp;
				}
			}
		}
	}

	void CConsoleDrawerContent::UpdateSuggestionButtons()
	{
		int count = min(m_Suggestions.Count(), (int)MAX_SUGGESTION_BUTTONS);
		bool bShow = (count > 0);

		for (int i = 0; i < MAX_SUGGESTION_BUTTONS; ++i)
		{
			if (i < count)
			{
				wchar_t wszText[256];
				g_pVGuiLocalize->ConvertANSIToUnicode(m_Suggestions[i].displayText.String(), wszText, sizeof(wszText));
				m_pSuggestBtns[i]->SetText(wszText);
				m_pSuggestBtns[i]->SetVisible(true);
			}
			else
			{
				m_pSuggestBtns[i]->SetVisible(false);
			}
		}

		if (m_pSuggestBox->IsVisible() != bShow || bShow)
		{
			m_pSuggestBox->SetVisible(bShow);
			InvalidateLayout();
		}
	}

	void CConsoleDrawerContent::AddToHistory(const char* commandText)
	{
		if (!commandText || !commandText[0])
			return;

		for (int i = m_CommandHistory.Count() - 1; i >= 0; --i)
		{
			if (!Q_stricmp(m_CommandHistory[i].String(), commandText))
			{
				m_CommandHistory.Remove(i);
			}
		}

		while (m_CommandHistory.Count() >= MAX_HISTORY_ITEMS)
		{
			m_CommandHistory.Remove(0);
		}

		m_CommandHistory.AddToTail(CUtlString(commandText));
	}

	void CConsoleDrawerContent::CycleHistory(bool reverse)
	{
		int count = m_CommandHistory.Count();
		if (count <= 0)
			return;

		if (!reverse)
		{
			if (m_iHistoryCursor < 0)
				m_iHistoryCursor = count - 1;
			else
				m_iHistoryCursor = max(0, m_iHistoryCursor - 1);
		}
		else
		{
			if (m_iHistoryCursor < 0)
				return;
			m_iHistoryCursor++;
			if (m_iHistoryCursor >= count)
			{
				m_iHistoryCursor = -1;
				m_bIgnoreTextChange = true;
				m_pCmdInput->SetText("");
				m_bIgnoreTextChange = false;
				return;
			}
		}

		m_bIgnoreTextChange = true;
		m_pCmdInput->SetText(m_CommandHistory[m_iHistoryCursor].String());
		m_pCmdInput->GotoTextEnd();
		m_bIgnoreTextChange = false;

		m_Suggestions.Purge();
		UpdateSuggestionButtons();
		m_pCmdInput->RequestFocus();
	}

	void CConsoleDrawerContent::DumpConsoleTextToFile()
	{
		if (!g_pFullFileSystem)
			return;

		char szFile[64];
		bool bFound = false;
		for (int i = 0; i < 1000; ++i)
		{
			Q_snprintf(szFile, sizeof(szFile), "condump%03d.txt", i);
			if (!g_pFullFileSystem->FileExists(szFile, "GAME"))
			{
				bFound = true;
				break;
			}
		}

		if (!bFound)
		{
			char szMsg[256];
			g_pVGuiLocalize->ConvertUnicodeToANSI(
				LocalizeOrFallback("#AndroidUI_Console_DumpTooMany", L"Can't condump! Too many existing condump files.\n"),
				szMsg, sizeof(szMsg));
			Print(szMsg);
			return;
		}

		FileHandle_t handle = g_pFullFileSystem->Open(szFile, "wb", "GAME");
		if (handle == FILESYSTEM_INVALID_HANDLE)
		{
			char szMsg[256];
			g_pVGuiLocalize->ConvertUnicodeToANSI(
				LocalizeOrFallback("#AndroidUI_Console_DumpOpenError", L"Unable to open condump file for writing.\n"),
				szMsg, sizeof(szMsg));
			Print(szMsg);
			return;
		}

		int pos = 0;
		while (true)
		{
			wchar_t buf[512];
			m_pHistory->GetText(pos, buf, sizeof(buf));
			pos += sizeof(buf) / sizeof(wchar_t);

			if (buf[0] == 0)
				break;

			char ansi[512];
			g_pVGuiLocalize->ConvertUnicodeToANSI(buf, ansi, sizeof(ansi));
			int len = Q_strlen(ansi);
			for (int i = 0; i < len; ++i)
			{
				if (ansi[i] == '\n')
				{
					char ret = '\r';
					g_pFullFileSystem->Write(&ret, 1, handle);
				}
				g_pFullFileSystem->Write(ansi + i, 1, handle);
			}
		}

		g_pFullFileSystem->Close(handle);
		Print("Console dumped to ");
		Print(szFile);
		Print("\n");
	}
}
