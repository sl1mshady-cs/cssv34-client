#ifndef DRAWER_CONSOLE_H
#define DRAWER_CONSOLE_H
#ifdef _WIN32
#pragma once
#endif

#include "androidui_controls.h"
#include <icvar.h>
#include <utlvector.h>
#include <utlstring.h>

namespace vgui
{
	class RichText;
	class TextEntry;
}

namespace AndroidUI
{
	class CConsoleDrawerContent : public CDrawerContentBase, public IConsoleDisplayFunc
	{
		DECLARE_CLASS_SIMPLE( CConsoleDrawerContent, CDrawerContentBase );

	public:
		CConsoleDrawerContent( vgui::Panel *parent );
		~CConsoleDrawerContent() override;

		void OnDrawerOpened() override;

		void ApplySchemeSettings( vgui::IScheme *pScheme ) override;
		void PerformLayout() override;
		void OnCommand( const char *command ) override;
		void OnKeyCodeTyped( vgui::KeyCode code ) override;

		void ColorPrint(const Color& clr, const char* msg) override;
		void Print(const char* msg) override;
		void DPrint(const char* msg) override;

		MESSAGE_FUNC_PTR( OnTextChanged, "TextChanged", panel );
		MESSAGE_FUNC( OnTextNewLine, "TextNewLine" );
	private:

		struct SuggestionItem_t
		{
			CUtlString displayText;
			CUtlString insertText;
			bool isCommand = true;
		};

		enum { MAX_SUGGESTION_BUTTONS = 6, MAX_HISTORY_ITEMS = 32 };

		void GetConsoleText(char* pchText, size_t bufSize) const;
		void SubmitCommand();
		void RebuildSuggestions( const char *text );
		void UpdateSuggestionButtons();
		void AddToHistory( const char *commandText );
		void DumpConsoleTextToFile();
		void CycleHistory( bool reverse );

		vgui::RichText *m_pHistory = nullptr;
		vgui::TextEntry *m_pCmdInput = nullptr;

		CTouchButton *m_pBtnSubmit = nullptr;
		CTouchButton *m_pBtnClear = nullptr;
		CTouchButton *m_pBtnCondump = nullptr;

		vgui::EditablePanel *m_pSuggestBox = nullptr;
		CTouchButton *m_pSuggestBtns[MAX_SUGGESTION_BUTTONS] = {};

		CUtlVector<SuggestionItem_t> m_Suggestions;
		CUtlVector<CUtlString> m_CommandHistory;
		int m_iHistoryCursor = -1;

		Color m_PrintColor;
		Color m_DPrintColor;
		bool m_bIgnoreTextChange = false;
	};
}

#endif // DRAWER_CONSOLE_H
