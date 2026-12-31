#ifndef ANDROIDUI_CONTROLS_H
#define ANDROIDUI_CONTROLS_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/ISurface.h>
#include <vgui/IScheme.h>
#include <vgui/ILocalize.h>
#include <vgui/ISystem.h>
#include <vgui/IInput.h>
#include <vgui_controls/EditablePanel.h>
#include <vgui_controls/Button.h>
#include <vgui_controls/Label.h>
#include <vgui_controls/TextEntry.h>

namespace AndroidUI
{
	int PropScale( int val );

	const wchar_t *LocalizeOrFallback( const char *pszToken, const wchar_t *pwszFallback );

	class CTouchButton : public vgui::Button
	{
		DECLARE_CLASS_SIMPLE( CTouchButton, vgui::Button );

	public:
		CTouchButton( vgui::Panel *parent, const char *panelName, const wchar_t *text, const char *command );

		void SetContentAlignment( vgui::Label::Alignment alignment ) override;
		void SetActiveState( bool bActive );
		void SetAccentColor( Color col );

		void ApplySchemeSettings( vgui::IScheme *pScheme ) override;
		void PaintBackground() override;
		void Paint() override;

	private:
		vgui::Label::Alignment m_Alignment = vgui::Label::a_west;
		bool m_bActiveTab = false;
		bool m_bCustomAccent = false;
		Color m_AccentColor = Color( 80, 155, 255, 255 );
	};

	class CTouchCheckRow : public vgui::EditablePanel
	{
		DECLARE_CLASS_SIMPLE( CTouchCheckRow, vgui::EditablePanel );

	public:
		CTouchCheckRow( vgui::Panel *parent, const char *name, const wchar_t *labelText, const char *cvarName, bool bDefault );

		void SetChecked( bool bChecked );
		bool IsChecked() const { return m_bChecked; }
		const char *GetCvarName() const { return m_szCvar; }

		void ApplySchemeSettings( vgui::IScheme *pScheme ) override;
		void PerformLayout() override;
		void PaintBackground() override;
		void OnCommand( const char *command ) override;

	private:
		void UpdateVisual();

		char m_szCvar[64];
		bool m_bChecked = false;
		vgui::Label *m_pLabel = nullptr;
		CTouchButton *m_pBtnToggle = nullptr;
	};

	class CTouchEditRow : public vgui::EditablePanel
	{
		DECLARE_CLASS_SIMPLE( CTouchEditRow, vgui::EditablePanel );

	public:
		CTouchEditRow( vgui::Panel *parent, const char *name, const wchar_t *labelText, const char *cvarName, const char *defVal );

		void SetValue( const char *val );
		void GetValue( char *buf, int bufSize ) const;
		const char *GetCvarName() const { return m_szCvar; }

		void ApplySchemeSettings( vgui::IScheme *pScheme ) override;
		void PerformLayout() override;
		void PaintBackground() override;
		void OnMousePressed( vgui::MouseCode code ) override;

	private:
		char m_szCvar[64];
		vgui::Label *m_pLabel = nullptr;
		vgui::TextEntry *m_pEntry = nullptr;
	};

	class CCommandForwardPanel : public vgui::EditablePanel
	{
		DECLARE_CLASS_SIMPLE( CCommandForwardPanel, vgui::EditablePanel );

	public:
		CCommandForwardPanel( vgui::Panel *parent, const char *name );
		void OnCommand( const char *command ) override;
	};

	class CDrawerContentBase : public vgui::EditablePanel
	{
		DECLARE_CLASS_SIMPLE( CDrawerContentBase, vgui::EditablePanel );

	public:
		CDrawerContentBase( vgui::Panel *parent, const char *panelName );
		virtual void OnDrawerOpened() {}
	};

	class CTouchSliderRow : public vgui::EditablePanel
	{
		DECLARE_CLASS_SIMPLE( CTouchSliderRow, vgui::EditablePanel );

	public:
		CTouchSliderRow( vgui::Panel *parent, const char *name, const wchar_t *labelText,
			float minVal, float maxVal, float step, bool bInteger = false );

		void SetValue( float val );
		float GetValue() const { return m_flValue; }

		void ApplySchemeSettings( vgui::IScheme *pScheme ) override;
		void PerformLayout() override;
		void PaintBackground() override;
		void Paint() override;

		void OnMousePressed( vgui::MouseCode code ) override;
		void OnMouseReleased( vgui::MouseCode code ) override;
		void OnCursorMoved( int x, int y ) override;

	private:
		void UpdateValueFromMouse( int x );
		void UpdateValueLabel();

		wchar_t m_wszBaseLabel[96];
		float m_flMin = 0.0f;
		float m_flMax = 1.0f;
		float m_flStep = 0.1f;
		float m_flValue = 0.0f;
		bool m_bInteger = false;
		bool m_bDragging = false;

		vgui::Label *m_pLabel = nullptr;
		vgui::Label *m_pValLabel = nullptr;
	};

	class CColorSelectionPanel : public vgui::EditablePanel
	{
		DECLARE_CLASS_SIMPLE(CColorSelectionPanel, vgui::EditablePanel);

	public:
		CColorSelectionPanel(vgui::Panel* parent, const char* name);
		~CColorSelectionPanel() override;

		void SetColor(int r, int g, int b, int a = 255);
		void SetAlpha(int a);
		void SetMinimalAlpha(int minAlpha);
		Color GetSelectedColor() const;

		void ApplySchemeSettings(vgui::IScheme* pScheme) override;
		void PerformLayout() override;
		void OnSizeChanged(int newWide, int newTall) override;
		void PaintBackground() override;
		void Paint() override;

		void OnMousePressed(vgui::MouseCode code) override;
		void OnMouseReleased(vgui::MouseCode code) override;
		void OnCursorMoved(int x, int y) override;
		void OnMouseCaptureLost() override;
		void OnCommand(const char* command) override;

		MESSAGE_FUNC_PTR(OnTextChanged, "TextChanged", panel);

	private:
		enum DragTarget_t
		{
			DRAG_NONE = 0,
			DRAG_SV_BOX,
			DRAG_HUE_BAR,
			DRAG_ALPHA_BAR
		};

		enum FormatRow_t
		{
			FMT_COLOR_FUNC = 0, // Color( r, g, b, a )
			FMT_HEX,            // #RRGGBB / #RRGGBBAA
			FMT_HSL,            // hsl( h, s%, l% )
			FMT_RGB,            // rgb( r, g, b )
			FMT_FLOAT,          // 0.20f, 0.98f, 0.20f, 1.00f
			FMT_COUNT
		};

		void GetSubRects(int& svX, int& svY, int& svSize, int& hueX, int& hueW, int& alphaX, int& alphaW, int& infoX, int& infoW);
		void EnsureTextures();
		void RebuildSVTexture(int svSize);
		void RebuildHueTexture(int hueW, int svSize);
		void RebuildCheckerTexture(int alphaW, int svSize);
		void DestroyTextures();

		void UpdateFromMouse(int mx, int my);
		void SyncTextFields(vgui::Panel* pSkipField = nullptr);
		void CopyFieldToClipboard(int idx);
		void NotifyParentChanged();

		enum { NUM_PRESETS = 6 };
		Color m_Presets[NUM_PRESETS];

		vgui::TextEntry* m_pFmtEdits[FMT_COUNT];
		CTouchButton* m_pFmtCopyBtns[FMT_COUNT];

		int m_nTexSV = -1;
		int m_nTexHue = -1;
		int m_nTexChecker = -1;

		int m_nCachedSVSize = 0;
		int m_nCachedHueW = 0;
		int m_nCachedAlphaW = 0;
		int m_nCachedCheckerTile = 0;
		float m_flCachedHue = -1.0f;

		bool m_bDirtyStaticTextures = true;
		bool m_bDirtySVTexture = true;

		float m_flHue = 0.33f;   // 0.0 .. 1.0
		float m_flSat = 0.80f;   // 0.0 .. 1.0
		float m_flVal = 0.98f;   // 0.0 .. 1.0
		int m_nAlpha = 255;      // m_nMinAlpha .. 255
		int m_nMinAlpha = 0;

		bool m_bUpdatingText = false;
		DragTarget_t m_DragTarget = DRAG_NONE;
	};


	class CTouchSegmentRow : public vgui::EditablePanel
	{
		DECLARE_CLASS_SIMPLE( CTouchSegmentRow, vgui::EditablePanel );

	public:
		CTouchSegmentRow( vgui::Panel *parent, const char *name, const wchar_t *labelText,
			const wchar_t **options, int numOptions, int defaultIdx = 0 );

		void SetSelectedIndex( int idx );
		int GetSelectedIndex() const { return m_nSelected; }
		void SetOptionText( int idx, const wchar_t *text );

		void ApplySchemeSettings( vgui::IScheme *pScheme ) override;
		void PerformLayout() override;
		void PaintBackground() override;
		void Paint() override;
		void OnMousePressed( vgui::MouseCode code ) override;

	private:
		enum { MAX_SEGMENTS = 4 };
		vgui::Label *m_pLabel = nullptr;
		wchar_t m_wszOptions[MAX_SEGMENTS][48];
		int m_nCount = 0;
		int m_nSelected = 0;
	};

	class CTouchStepperRow : public vgui::EditablePanel
	{
		DECLARE_CLASS_SIMPLE( CTouchStepperRow, vgui::EditablePanel );

	public:
		CTouchStepperRow( vgui::Panel *parent, const char *name, const wchar_t *labelText, const char *commandPrefix );

		void SetValueText( const wchar_t *text );

		void ApplySchemeSettings( vgui::IScheme *pScheme ) override;
		void PerformLayout() override;
		void PaintBackground() override;
		void Paint() override;
		void OnMousePressed( vgui::MouseCode code ) override;

	private:
		char m_szCmdPrefix[64];
		vgui::Label *m_pLabel = nullptr;
		vgui::Label *m_pValueLabel = nullptr;
	};
}

#endif // ANDROIDUI_CONTROLS_H
