#include "cbase.h"
#include "androidui.h"
#include "androidui_controls.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

namespace AndroidUI
{
	int PropScale(int val)
	{
		int sw, sh;
		surface()->GetScreenSize(sw, sh);
		float scale = (sh > 0) ? (static_cast<float>(sh) / 720.0f) : 1.0f;

		if (!NeedsAndroidUI())
		{
			scale *= 0.85f;
		}

		int scaled = static_cast<int>(val * scale + 0.5f);
		return (val > 0 && scaled < 1) ? 1 : scaled;
	}

	const wchar_t *LocalizeOrFallback( const char *pszToken, const wchar_t *pwszFallback )
	{
		if ( pszToken && pszToken[0] == '#' && g_pVGuiLocalize )
		{
			const wchar_t *pFound = g_pVGuiLocalize->Find( pszToken );
			if ( pFound && pFound[0] != L'\0' )
				return pFound;
		}
		return pwszFallback ? pwszFallback : L"";
	}

	// =========================================================================
	// CTouchButton
	// =========================================================================
	CTouchButton::CTouchButton( Panel *parent, const char *panelName, const wchar_t *text, const char *command )
		: BaseClass( parent, panelName, text )
	{
		SetCommand( command );
		SetPaintBackgroundEnabled( true );
		SetPaintBorderEnabled( false );
		SetContentAlignment( Label::a_west );
	}

	void CTouchButton::SetContentAlignment( Label::Alignment alignment )
	{
		m_Alignment = alignment;
		BaseClass::SetContentAlignment( alignment );
	}

	void CTouchButton::SetActiveState( bool bActive )
	{
		m_bActiveTab = bActive;
	}

	void CTouchButton::SetAccentColor( Color col )
	{
		m_AccentColor = col;
		m_bCustomAccent = true;
	}

	void CTouchButton::ApplySchemeSettings( IScheme *pScheme )
	{
		BaseClass::ApplySchemeSettings( pScheme );

		HFont hFont = pScheme->GetFont( "Trebuchet24", true );
		if ( hFont == INVALID_FONT )
			hFont = pScheme->GetFont( "DefaultLarge", true );
		SetFont( hFont );

		SetDefaultColor( Color( 240, 242, 248, 255 ), Color( 24, 28, 36, 225 ) );
		SetArmedColor( Color( 255, 255, 255, 255 ), Color( 46, 105, 190, 245 ) );
		SetDepressedColor( Color( 255, 255, 255, 255 ), Color( 32, 80, 150, 255 ) );
		SetDisabledFgColor1( Color( 100, 105, 115, 180 ) );
		SetDisabledFgColor2( Color( 100, 105, 115, 180 ) );
	}

	void CTouchButton::PaintBackground()
	{
		int w, h;
		GetSize( w, h );

		if ( !IsEnabled() )
		{
			surface()->DrawSetColor( 18, 20, 26, 150 );
			surface()->DrawFilledRect( 0, 0, w, h );

			surface()->DrawSetColor( 70, 75, 85, 110 );
			surface()->DrawFilledRect( 0, 0, PropScale( 6 ), h );
			return;
		}

		Color bg = m_bActiveTab ? Color( 42, 95, 175, 245 ) : GetButtonBgColor();
		surface()->DrawSetColor( bg );
		surface()->DrawFilledRect( 0, 0, w, h );

		Color accent = m_bCustomAccent ? m_AccentColor : Color( 80, 155, 255, 255 );
		if ( !m_bActiveTab && !IsArmed() && !IsDepressed() )
		{
			accent[3] = 170;
		}

		surface()->DrawSetColor( accent );
		surface()->DrawFilledRect( 0, 0, PropScale( 6 ), h );
	}

	void CTouchButton::Paint()
	{
		if ( m_Alignment == Label::a_west )
			SetTextInset( PropScale( 18 ), 0 );
		else
			SetTextInset( 0, 0 );

		BaseClass::Paint();
	}

	// =========================================================================
	// CTouchCheckRow
	// =========================================================================
	CTouchCheckRow::CTouchCheckRow(Panel* parent, const char* name, const wchar_t* labelText, const char* cvarName, bool bDefault)
		: BaseClass(parent, name), m_bChecked(bDefault)
	{
		Q_strncpy(m_szCvar, cvarName ? cvarName : "", sizeof(m_szCvar));
		SetPaintBackgroundEnabled(true);
		SetPaintBorderEnabled(false);

		m_pLabel = new Label(this, "RowLabel", labelText);
		m_pBtnToggle = new CTouchButton(this, "RowToggle",
			bDefault ? LocalizeOrFallback("#AndroidUI_On", L"ON") : LocalizeOrFallback("#AndroidUI_Off", L"OFF"),
			"Toggle");
		m_pBtnToggle->SetContentAlignment(Label::a_center);
		UpdateVisual();
	}

	void CTouchCheckRow::SetChecked( bool bChecked )
	{
		m_bChecked = bChecked;
		UpdateVisual();
	}

	void CTouchCheckRow::ApplySchemeSettings( IScheme *pScheme )
	{
		BaseClass::ApplySchemeSettings( pScheme );
		HFont f = pScheme->GetFont( "Trebuchet18", true );
		if ( f == INVALID_FONT )
			f = pScheme->GetFont( "Default", true );
		m_pLabel->SetFont( f );
		m_pLabel->SetFgColor( Color( 230, 235, 245, 255 ) );
	}

	void CTouchCheckRow::PerformLayout()
	{
		BaseClass::PerformLayout();
		int w, h;
		GetSize( w, h );
		int btnW = PropScale( 78 );
		int pad = PropScale( 8 );
		m_pLabel->SetBounds( pad, 0, max( 40, w - btnW - pad * 2 ), h );
		m_pBtnToggle->SetBounds( w - btnW - PropScale( 4 ), PropScale( 4 ), btnW, h - PropScale( 8 ) );
	}

	void CTouchCheckRow::PaintBackground()
	{
		int w, h;
		GetSize( w, h );
		surface()->DrawSetColor( 14, 18, 26, 210 );
		surface()->DrawFilledRect( 0, 0, w, h );
	}

	void CTouchCheckRow::OnCommand( const char *command )
	{
		if ( !Q_stricmp( command, "Toggle" ) )
		{
			SetChecked( !m_bChecked );
			if ( GetParent() )
			{
				GetParent()->OnCommand( "OptionChanged" );
			}
			return;
		}
		BaseClass::OnCommand( command );
	}
	//a
	void CTouchCheckRow::UpdateVisual()
	{
		m_pBtnToggle->SetText(m_bChecked
			? LocalizeOrFallback("#AndroidUI_On", L"ON")
			: LocalizeOrFallback("#AndroidUI_Off", L"OFF"));
		m_pBtnToggle->SetAccentColor(m_bChecked ? Color(85, 195, 120, 255) : Color(130, 135, 145, 255));
		m_pBtnToggle->SetActiveState(m_bChecked);
	}

	// =========================================================================
	// CTouchEditRow
	// =========================================================================
	CTouchEditRow::CTouchEditRow( Panel *parent, const char *name, const wchar_t *labelText, const char *cvarName, const char *defVal )
		: BaseClass( parent, name )
	{
		Q_strncpy( m_szCvar, cvarName ? cvarName : "", sizeof( m_szCvar ) );
		SetPaintBackgroundEnabled( true );
		SetPaintBorderEnabled( false );
		SetKeyBoardInputEnabled( true );
		SetMouseInputEnabled( true );

		m_pLabel = new Label( this, "RowLabel", labelText );
		m_pEntry = new TextEntry( this, "RowEntry" );
		m_pEntry->SetEditable( true );
		m_pEntry->SetEnabled( true );
		m_pEntry->SetKeyBoardInputEnabled( true );
		m_pEntry->SetMouseInputEnabled( true );
		m_pEntry->SetText( defVal ? defVal : "" );
		m_pEntry->SetAllowNonAsciiCharacters(true);
	}

	void CTouchEditRow::SetValue( const char *val )
	{
		m_pEntry->SetText( val ? val : "" );
	}

	void CTouchEditRow::GetValue( char *buf, int bufSize ) const
	{
		m_pEntry->GetText( buf, bufSize );
	}

	void CTouchEditRow::ApplySchemeSettings( IScheme *pScheme )
	{
		BaseClass::ApplySchemeSettings( pScheme );
		HFont f = pScheme->GetFont( "Trebuchet18", true );
		if ( f == INVALID_FONT )
			f = pScheme->GetFont( "Default", true );
		m_pLabel->SetFont( f );
		m_pLabel->SetFgColor( Color( 230, 235, 245, 255 ) );

		m_pEntry->SetFont( f );
		m_pEntry->SetBgColor( Color( 10, 13, 19, 255 ) );
		m_pEntry->SetFgColor( Color( 255, 255, 255, 255 ) );
	}

	void CTouchEditRow::PerformLayout()
	{
		BaseClass::PerformLayout();
		int w, h;
		GetSize( w, h );
		int editW = clamp( w / 2, PropScale( 110 ), PropScale( 210 ) );
		int pad = PropScale( 8 );
		m_pLabel->SetBounds( pad, 0, max( 40, w - editW - pad * 2 ), h );
		m_pEntry->SetBounds( w - editW - PropScale( 4 ), PropScale( 4 ), editW, h - PropScale( 8 ) );
	}

	void CTouchEditRow::PaintBackground()
	{
		int w, h;
		GetSize( w, h );
		surface()->DrawSetColor( 14, 18, 26, 210 );
		surface()->DrawFilledRect( 0, 0, w, h );
	}

	void CTouchEditRow::OnMousePressed( MouseCode code )
	{
		BaseClass::OnMousePressed( code );
		if ( m_pEntry && m_pEntry->IsEnabled() )
		{
			m_pEntry->RequestFocus();
		}
	}

	// =========================================================================
	// CCommandForwardPanel
	// =========================================================================
	CCommandForwardPanel::CCommandForwardPanel( Panel *parent, const char *name )
		: BaseClass( parent, name )
	{
		SetPaintBackgroundEnabled( false );
		SetPaintBorderEnabled( false );
	}

	void CCommandForwardPanel::OnCommand( const char *command )
	{
		if ( GetParent() )
		{
			GetParent()->OnCommand( command );
			return;
		}
		BaseClass::OnCommand( command );
	}

	// =========================================================================
	// CDrawerContentBase
	// =========================================================================
	CDrawerContentBase::CDrawerContentBase( Panel *parent, const char *panelName )
		: BaseClass( parent, panelName )
	{
		SetPaintBackgroundEnabled( false );
		SetPaintBorderEnabled( false );
	}

	// =========================================================================
	// CTouchSliderRow
	// =========================================================================
	CTouchSliderRow::CTouchSliderRow( Panel *parent, const char *name, const wchar_t *labelText,
		float minVal, float maxVal, float step, bool bInteger )
		: BaseClass( parent, name ), m_flMin( minVal ), m_flMax( maxVal ), m_flStep( step ), m_bInteger( bInteger )
	{
		V_wcsncpy( m_wszBaseLabel, labelText ? labelText : L"", sizeof( m_wszBaseLabel ) );
		m_flValue = minVal;

		SetPaintBackgroundEnabled( true );
		SetPaintBorderEnabled( false );
		SetMouseInputEnabled( true );

		m_pLabel = new Label( this, "SliderLabel", m_wszBaseLabel );
		m_pLabel->SetMouseInputEnabled( false );

		m_pValLabel = new Label( this, "SliderVal", L"" );
		m_pValLabel->SetContentAlignment( Label::a_east );
		m_pValLabel->SetMouseInputEnabled( false );

		UpdateValueLabel();
	}

	void CTouchSliderRow::SetValue( float val )
	{
		val = clamp( val, m_flMin, m_flMax );
		if ( m_flStep > 0.0f )
		{
			val = m_flMin + roundf( ( val - m_flMin ) / m_flStep ) * m_flStep;
			val = clamp( val, m_flMin, m_flMax );
		}
		m_flValue = val;
		UpdateValueLabel();
		Repaint();
	}

	void CTouchSliderRow::ApplySchemeSettings( IScheme *pScheme )
	{
		BaseClass::ApplySchemeSettings( pScheme );
		HFont f = pScheme->GetFont( "Trebuchet18", true );
		if ( f == INVALID_FONT )
			f = pScheme->GetFont( "Default", true );

		m_pLabel->SetFont( f );
		m_pLabel->SetFgColor( Color( 230, 235, 245, 255 ) );

		m_pValLabel->SetFont( f );
		m_pValLabel->SetFgColor( Color( 130, 185, 255, 255 ) );
	}

	void CTouchSliderRow::PerformLayout()
	{
		BaseClass::PerformLayout();
		int w, h;
		GetSize( w, h );
		int pad = PropScale( 8 );
		int valW = PropScale( 64 );
		int topH = h / 2;

		m_pLabel->SetBounds( pad, PropScale( 2 ), max( 40, w - valW - pad * 2 ), topH );
		m_pValLabel->SetBounds( w - valW - pad, PropScale( 2 ), valW, topH );
	}

	void CTouchSliderRow::PaintBackground()
	{
		int w, h;
		GetSize( w, h );
		surface()->DrawSetColor( 14, 18, 26, 215 );
		surface()->DrawFilledRect( 0, 0, w, h );
	}

	void CTouchSliderRow::Paint()
	{
		BaseClass::Paint();

		int w, h;
		GetSize( w, h );
		int pad = PropScale( 8 );
		int trackW = max( 20, w - pad * 2 );
		int trackH = PropScale( 6 );
		int trackY = h - PropScale( 10 );

		surface()->DrawSetColor( 32, 38, 50, 255 );
		surface()->DrawFilledRect( pad, trackY, pad + trackW, trackY + trackH );

		float frac = ( m_flMax > m_flMin ) ? ( ( m_flValue - m_flMin ) / ( m_flMax - m_flMin ) ) : 0.0f;
		frac = clamp( frac, 0.0f, 1.0f );
		int fillW = static_cast<int>( trackW * frac );

		surface()->DrawSetColor( 80, 155, 255, 255 );
		surface()->DrawFilledRect( pad, trackY, pad + fillW, trackY + trackH );

		int thumbR = PropScale( 7 );
		int thumbX = pad + fillW;
		int thumbY = trackY + trackH / 2;
		surface()->DrawSetColor( 245, 248, 255, 255 );
		surface()->DrawFilledRect( thumbX - thumbR, thumbY - thumbR, thumbX + thumbR, thumbY + thumbR );
	}

	void CTouchSliderRow::OnMousePressed( MouseCode code )
	{
		if ( code == MOUSE_LEFT && IsEnabled() )
		{
			m_bDragging = true;
			vgui::input()->SetMouseCapture( GetVPanel() );
			int mx, my;
			vgui::input()->GetCursorPos( mx, my );
			ScreenToLocal( mx, my );
			UpdateValueFromMouse( mx );
		}
		BaseClass::OnMousePressed( code );
	}

	void CTouchSliderRow::OnMouseReleased(MouseCode code)
	{
		if (code == MOUSE_LEFT && m_bDragging)
		{
			m_bDragging = false;
			vgui::input()->SetMouseCapture(NULL);
		}
		BaseClass::OnMouseReleased(code);
	}

	void CTouchSliderRow::OnCursorMoved( int x, int y )
	{
		if ( m_bDragging )
		{
			UpdateValueFromMouse( x );
		}
		BaseClass::OnCursorMoved( x, y );
	}

	void CTouchSliderRow::UpdateValueFromMouse( int x )
	{
		int w, h;
		GetSize( w, h );
		int pad = PropScale( 8 );
		int trackW = max( 1, w - pad * 2 );
		float frac = clamp( static_cast<float>( x - pad ) / static_cast<float>( trackW ), 0.0f, 1.0f );

		float oldVal = m_flValue;
		SetValue( m_flMin + frac * ( m_flMax - m_flMin ) );

		if ( fabsf( m_flValue - oldVal ) > 0.0001f && GetParent() )
		{
			GetParent()->OnCommand( "OptionChanged" );
		}
	}

	void CTouchSliderRow::UpdateValueLabel()
	{
		wchar_t wszVal[32];
		if ( m_bInteger )
			V_swprintf_safe( wszVal, L"%d", static_cast<int>( roundf( m_flValue ) ) );
		else
			V_swprintf_safe( wszVal, L"%.1f", m_flValue );

		m_pValLabel->SetText( wszVal );
	}

	namespace
	{
		Color HSVtoRGBColor(float h, float s, float v, int a = 255)
		{
			h = clamp(h, 0.0f, 1.0f);
			s = clamp(s, 0.0f, 1.0f);
			v = clamp(v, 0.0f, 1.0f);

			if (s <= 0.0001f)
			{
				int c = (int)roundf(v * 255.0f);
				return Color(c, c, c, clamp(a, 0, 255));
			}

			float hh = h * 6.0f;
			if (hh >= 6.0f) hh = 0.0f;
			int i = (int)hh;
			float ff = hh - i;
			float p = v * (1.0f - s);
			float q = v * (1.0f - (s * ff));
			float t = v * (1.0f - (s * (1.0f - ff)));

			float r = 0.0f, g = 0.0f, b = 0.0f;
			switch (i)
			{
			case 0:  r = v; g = t; b = p; break;
			case 1:  r = q; g = v; b = p; break;
			case 2:  r = p; g = v; b = t; break;
			case 3:  r = p; g = q; b = v; break;
			case 4:  r = t; g = p; b = v; break;
			default: r = v; g = p; b = q; break;
			}

			return Color(
				clamp((int)roundf(r * 255.0f), 0, 255),
				clamp((int)roundf(g * 255.0f), 0, 255),
				clamp((int)roundf(b * 255.0f), 0, 255),
				clamp(a, 0, 255)
			);
		}

		void RGBtoHSV(int r, int g, int b, float& outH, float& outS, float& outV)
		{
			float fr = clamp(r / 255.0f, 0.0f, 1.0f);
			float fg = clamp(g / 255.0f, 0.0f, 1.0f);
			float fb = clamp(b / 255.0f, 0.0f, 1.0f);

			float cmax = max(fr, max(fg, fb));
			float cmin = min(fr, min(fg, fb));
			float delta = cmax - cmin;

			outV = cmax;
			outS = (cmax > 0.0001f) ? (delta / cmax) : 0.0f;

			if (delta <= 0.0001f)
			{
				outH = 0.0f;
			}
			else if (cmax == fr)
			{
				outH = fmodf(((fg - fb) / delta), 6.0f) / 6.0f;
				if (outH < 0.0f) outH += 1.0f;
			}
			else if (cmax == fg)
			{
				outH = (((fb - fr) / delta) + 2.0f) / 6.0f;
			}
			else
			{
				outH = (((fr - fg) / delta) + 4.0f) / 6.0f;
			}
		}

		void RGBtoHSL(int r, int g, int b, int& outH, int& outS, int& outL)
		{
			float fr = clamp(r / 255.0f, 0.0f, 1.0f);
			float fg = clamp(g / 255.0f, 0.0f, 1.0f);
			float fb = clamp(b / 255.0f, 0.0f, 1.0f);

			float cmax = max(fr, max(fg, fb));
			float cmin = min(fr, min(fg, fb));
			float l = (cmax + cmin) * 0.5f;
			float delta = cmax - cmin;

			float h = 0.0f, s = 0.0f;
			if (delta > 0.0001f)
			{
				s = delta / (1.0f - fabsf(2.0f * l - 1.0f));
				if (cmax == fr)
				{
					h = fmodf(((fg - fb) / delta), 6.0f);
					if (h < 0.0f) h += 6.0f;
				}
				else if (cmax == fg)
				{
					h = ((fb - fr) / delta) + 2.0f;
				}
				else
				{
					h = ((fr - fg) / delta) + 4.0f;
				}
				h *= 60.0f;
			}

			outH = clamp((int)roundf(h), 0, 360);
			outS = clamp((int)roundf(s * 100.0f), 0, 100);
			outL = clamp((int)roundf(l * 100.0f), 0, 100);
		}

		void HSLtoRGB(float hDeg, float sPct, float lPct, int& outR, int& outG, int& outB)
		{
			float h = fmodf(hDeg, 360.0f);
			if (h < 0.0f) h += 360.0f;
			float s = clamp(sPct / 100.0f, 0.0f, 1.0f);
			float l = clamp(lPct / 100.0f, 0.0f, 1.0f);

			float c = (1.0f - fabsf(2.0f * l - 1.0f)) * s;
			float x = c * (1.0f - fabsf(fmodf(h / 60.0f, 2.0f) - 1.0f));
			float m = l - c * 0.5f;

			float r = 0.0f, g = 0.0f, b = 0.0f;
			if (h < 60.0f) { r = c; g = x; b = 0; }
			else if (h < 120.0f) { r = x; g = c; b = 0; }
			else if (h < 180.0f) { r = 0; g = c; b = x; }
			else if (h < 240.0f) { r = 0; g = x; b = c; }
			else if (h < 300.0f) { r = x; g = 0; b = c; }
			else { r = c; g = 0; b = x; }

			outR = clamp((int)roundf((r + m) * 255.0f), 0, 255);
			outG = clamp((int)roundf((g + m) * 255.0f), 0, 255);
			outB = clamp((int)roundf((b + m) * 255.0f), 0, 255);
		}

		int ExtractNumbers(const char* pszText, float* pOut, int maxCount)
		{
			int count = 0;
			const char* p = pszText;
			while (p && *p && count < maxCount)
			{
				if ((*p >= '0' && *p <= '9') || *p == '.' || (*p == '-' && (p[1] >= '0' && p[1] <= '9')))
				{
					char* endPtr = nullptr;
					pOut[count++] = strtof(p, &endPtr);
					p = endPtr;
				}
				else
				{
					++p;
				}
			}
			return count;
		}
	}

	CColorSelectionPanel::CColorSelectionPanel(Panel* parent, const char* name)
		: BaseClass(parent, name)
	{
		SetPaintBackgroundEnabled(true);
		SetMouseInputEnabled(true);

		m_Presets[0] = Color(50, 250, 50, 255);   // Green
		m_Presets[1] = Color(250, 50, 50, 255);   // Red
		m_Presets[2] = Color(50, 150, 255, 255);  // Blue
		m_Presets[3] = Color(250, 235, 50, 255);  // Yellow
		m_Presets[4] = Color(50, 250, 250, 255);  // Cyan
		m_Presets[5] = Color(255, 255, 255, 255); // White

		const char* copyCmds[FMT_COUNT] = {
			"CopyFmt_0",
			"CopyFmt_1",
			"CopyFmt_2",
			"CopyFmt_3",
			"CopyFmt_4"
		};

		for (int i = 0; i < FMT_COUNT; ++i)
		{
			m_pFmtEdits[i] = new TextEntry(this, "FmtEdit");
			m_pFmtEdits[i]->AddActionSignalTarget(this);
			m_pFmtEdits[i]->SetMaximumCharCount(48);

			m_pFmtCopyBtns[i] = new CTouchButton(this, "FmtCopy", LocalizeOrFallback("#AndroidUI_Copy", L"COPY"), copyCmds[i]);
			m_pFmtCopyBtns[i]->SetContentAlignment(Label::a_center);
		}

		SetColor(50, 250, 50, 255);
	}

	CColorSelectionPanel::~CColorSelectionPanel()
	{
		DestroyTextures();
	}

	void CColorSelectionPanel::DestroyTextures()
	{
		if (!surface())
			return;

		if (m_nTexSV != -1)
		{
			surface()->DestroyTextureID(m_nTexSV);
			m_nTexSV = -1;
		}
		if (m_nTexHue != -1)
		{
			surface()->DestroyTextureID(m_nTexHue);
			m_nTexHue = -1;
		}
		if (m_nTexChecker != -1)
		{
			surface()->DestroyTextureID(m_nTexChecker);
			m_nTexChecker = -1;
		}

		m_nCachedSVSize = 0;
		m_nCachedHueW = 0;
		m_nCachedAlphaW = 0;
		m_flCachedHue = -1.0f;
		m_bDirtyStaticTextures = true;
		m_bDirtySVTexture = true;
	}

	void CColorSelectionPanel::RebuildSVTexture(int /*svSize*/)
	{
		if (m_nTexSV == -1 || !surface()->IsTextureIDValid(m_nTexSV))
		{
			m_nTexSV = surface()->CreateNewTextureID(true);
		}

		// Используем степень двойки (256x256), чтобы MatSystemSurface не дополнял края шахматкой
		const int texSize = 256;
		CUtlMemory<unsigned char> rgba(0, texSize * texSize * 4);
		unsigned char* dst = rgba.Base();
		const float invSize = 1.0f / (float)(texSize - 1);

		for (int y = 0; y < texSize; ++y)
		{
			float v = 1.0f - (float)y * invSize;
			for (int x = 0; x < texSize; ++x)
			{
				float s = (float)x * invSize;
				Color c = HSVtoRGBColor(m_flHue, s, v, 255);
				*dst++ = c.r();
				*dst++ = c.g();
				*dst++ = c.b();
				*dst++ = 255;
			}
		}

		// hardwareFilter = 1 включает плавную билинейную интерполяцию при любом размере виджета
		surface()->DrawSetTextureRGBA(m_nTexSV, rgba.Base(), texSize, texSize, 1, true);
		m_flCachedHue = m_flHue;
		m_bDirtySVTexture = false;
	}

	void CColorSelectionPanel::RebuildHueTexture(int /*hueW*/, int /*svSize*/)
	{
		if (m_nTexHue == -1 || !surface()->IsTextureIDValid(m_nTexHue))
		{
			m_nTexHue = surface()->CreateNewTextureID(true);
		}

		const int texW = 8;
		const int texH = 256;
		CUtlMemory<unsigned char> rgba(0, texW * texH * 4);
		unsigned char* dst = rgba.Base();
		const float invH = 1.0f / (float)(texH - 1);

		for (int y = 0; y < texH; ++y)
		{
			float hFrac = (float)y * invH;
			Color c = HSVtoRGBColor(hFrac, 1.0f, 1.0f, 255);
			for (int x = 0; x < texW; ++x)
			{
				*dst++ = c.r();
				*dst++ = c.g();
				*dst++ = c.b();
				*dst++ = 255;
			}
		}

		surface()->DrawSetTextureRGBA(m_nTexHue, rgba.Base(), texW, texH, 1, true);
	}

	void CColorSelectionPanel::RebuildCheckerTexture(int alphaW, int svSize)
	{
		if (m_nTexChecker == -1 || !surface()->IsTextureIDValid(m_nTexChecker))
		{
			m_nTexChecker = surface()->CreateNewTextureID(true);
		}

		// Генерируем тайл 32x128 (степень двойки), пропорциональный количеству клеток
		const int texW = 32;
		const int texH = 128;
		int cols = max(2, alphaW / max(1, PropScale(5)));
		int rows = max(2, svSize / max(1, PropScale(5)));
		int cellW = max(1, texW / cols);
		int cellH = max(1, texH / rows);

		CUtlMemory<unsigned char> rgba(0, texW * texH * 4);
		unsigned char* dst = rgba.Base();

		for (int y = 0; y < texH; ++y)
		{
			int rowIdx = y / cellH;
			for (int x = 0; x < texW; ++x)
			{
				int colIdx = x / cellW;
				bool bLight = ((rowIdx + colIdx) & 1) == 0;
				unsigned char lum = bLight ? 190 : 98;
				*dst++ = lum;
				*dst++ = lum + (bLight ? 0 : 2);
				*dst++ = lum + (bLight ? 10 : 12);
				*dst++ = 255;
			}
		}

		// hardwareFilter = 0 сохраняет чёткие границы клеток шахматки
		surface()->DrawSetTextureRGBA(m_nTexChecker, rgba.Base(), texW, texH, 0, true);
		m_nCachedAlphaW = alphaW;
		m_nCachedSVSize = svSize;
		m_nCachedCheckerTile = max(1, PropScale(5));
	}

	void CColorSelectionPanel::EnsureTextures()
	{
		int svX, svY, svSize, hueX, hueW, alphaX, alphaW, infoX, infoW;
		GetSubRects(svX, svY, svSize, hueX, hueW, alphaX, alphaW, infoX, infoW);

		int checkerTile = max(1, PropScale(5));

		bool bNeedStatic = m_bDirtyStaticTextures
			|| m_nTexHue == -1 || !surface()->IsTextureIDValid(m_nTexHue)
			|| m_nTexChecker == -1 || !surface()->IsTextureIDValid(m_nTexChecker)
			|| m_nCachedSVSize != svSize
			|| m_nCachedAlphaW != alphaW
			|| m_nCachedCheckerTile != checkerTile;

		if (bNeedStatic)
		{
			RebuildHueTexture(hueW, svSize);
			RebuildCheckerTexture(alphaW, svSize);
			m_bDirtyStaticTextures = false;
		}

		bool bNeedSV = m_bDirtySVTexture
			|| m_nTexSV == -1 || !surface()->IsTextureIDValid(m_nTexSV)
			|| fabsf(m_flCachedHue - m_flHue) > 0.0001f;

		if (bNeedSV)
		{
			RebuildSVTexture(svSize);
		}
	}

	void CColorSelectionPanel::SetColor(int r, int g, int b, int a)
	{
		float prevHue = m_flHue;
		RGBtoHSV(r, g, b, m_flHue, m_flSat, m_flVal);
		if (fabsf(m_flHue - prevHue) > 0.0001f)
		{
			m_bDirtySVTexture = true;
		}
		m_nAlpha = clamp(a, m_nMinAlpha, 255);
		SyncTextFields(nullptr);
		Repaint();
	}

	void CColorSelectionPanel::SetAlpha(int a)
	{
		int clamped = clamp(a, m_nMinAlpha, 255);
		if (m_nAlpha != clamped)
		{
			m_nAlpha = clamped;
			SyncTextFields(nullptr);
			Repaint();
		}
	}

	void CColorSelectionPanel::SetMinimalAlpha(int minAlpha)
	{
		m_nMinAlpha = clamp(minAlpha, 0, 255);
		if (m_nAlpha < m_nMinAlpha)
		{
			m_nAlpha = m_nMinAlpha;
			SyncTextFields(nullptr);
			Repaint();
		}
	}

	Color CColorSelectionPanel::GetSelectedColor() const
	{
		return HSVtoRGBColor(m_flHue, m_flSat, m_flVal, clamp(m_nAlpha, m_nMinAlpha, 255));
	}

	void CColorSelectionPanel::ApplySchemeSettings(IScheme* pScheme)
	{
		BaseClass::ApplySchemeSettings(pScheme);

		HFont fSmall = pScheme->GetFont("DefaultSmall", true);
		if (fSmall == INVALID_FONT)
			fSmall = pScheme->GetFont("Default", true);

		for (int i = 0; i < FMT_COUNT; ++i)
		{
			m_pFmtEdits[i]->SetFont(fSmall);
			m_pFmtEdits[i]->SetBgColor(Color(11, 15, 22, 245));
			m_pFmtEdits[i]->SetFgColor(Color(240, 244, 252, 255));

			m_pFmtCopyBtns[i]->SetFont(fSmall);
			m_pFmtCopyBtns[i]->SetTextInset(0, 0);
		}

		// При смене схемы/разрешения перестраиваем текстуры
		m_bDirtyStaticTextures = true;
		m_bDirtySVTexture = true;
	}

	void CColorSelectionPanel::OnSizeChanged(int newWide, int newTall)
	{
		BaseClass::OnSizeChanged(newWide, newTall);
		m_bDirtyStaticTextures = true;
		m_bDirtySVTexture = true;
	}

	void CColorSelectionPanel::GetSubRects(int& svX, int& svY, int& svSize, int& hueX, int& hueW, int& alphaX, int& alphaW, int& infoX, int& infoW)
	{
		int w, h;
		GetSize(w, h);

		int pad = PropScale(8);
		int gap = PropScale(6);

		int presetRowH = PropScale(20);
		svSize = max(56, h - pad * 2 - presetRowH - PropScale(6));
		svX = pad;
		svY = pad;

		hueW = PropScale(18);
		hueX = svX + svSize + gap;

		alphaW = PropScale(18);
		alphaX = hueX + hueW + gap;

		infoX = alphaX + alphaW + PropScale(8);
		infoW = max(120, w - infoX - pad);
	}

	void CColorSelectionPanel::PerformLayout()
	{
		BaseClass::PerformLayout();

		int w, h;
		GetSize(w, h);

		int svX, svY, svSize, hueX, hueW, alphaX, alphaW, infoX, infoW;
		GetSubRects(svX, svY, svSize, hueX, hueW, alphaX, alphaW, infoX, infoW);

		int pad = PropScale(8);
		int availH = h - pad * 2;
		int rowGap = PropScale(3);
		int rowH = max(PropScale(22), (availH - rowGap * (FMT_COUNT - 1)) / FMT_COUNT);

		int copyW = PropScale(58);
		int gap = PropScale(4);
		int editW = max(70, infoW - copyW - gap);

		for (int i = 0; i < FMT_COUNT; ++i)
		{
			int ry = pad + i * (rowH + rowGap);
			m_pFmtEdits[i]->SetBounds(infoX, ry, editW, rowH);
			m_pFmtCopyBtns[i]->SetBounds(infoX + editW + gap, ry, copyW, rowH);
		}

		EnsureTextures();
	}

	void CColorSelectionPanel::PaintBackground()
	{
		int w, h;
		GetSize(w, h);

		surface()->DrawSetColor(18, 23, 33, 235);
		surface()->DrawFilledRect(0, 0, w, h);

		surface()->DrawSetColor(55, 95, 160, 160);
		surface()->DrawOutlinedRect(0, 0, w, h);
	}

	void CColorSelectionPanel::Paint()
	{
		BaseClass::Paint();

		int svX, svY, svSize, hueX, hueW, alphaX, alphaW, infoX, infoW;
		GetSubRects(svX, svY, svSize, hueX, hueW, alphaX, alphaW, infoX, infoW);

		EnsureTextures();

		// 1. SV-квадрат из кэшированной текстуры (1 draw call вместо тысяч)
		surface()->DrawSetColor(255, 255, 255, 255);
		surface()->DrawSetTexture(m_nTexSV);
		surface()->DrawTexturedRect(svX, svY, svX + svSize, svY + svSize);

		surface()->DrawSetColor(90, 110, 140, 220);
		surface()->DrawOutlinedRect(svX, svY, svX + svSize, svY + svSize);

		int curX = svX + (int)roundf(m_flSat * (svSize - 1));
		int curY = svY + (int)roundf((1.0f - m_flVal) * (svSize - 1));
		int rOut = PropScale(5);
		surface()->DrawSetColor(0, 0, 0, 255);
		surface()->DrawOutlinedRect(curX - rOut - 1, curY - rOut - 1, curX + rOut + 1, curY + rOut + 1);
		surface()->DrawSetColor(255, 255, 255, 255);
		surface()->DrawOutlinedRect(curX - rOut, curY - rOut, curX + rOut, curY + rOut);

		// 2. Полоса оттенков Hue из кэшированной текстуры
		surface()->DrawSetColor(255, 255, 255, 255);
		surface()->DrawSetTexture(m_nTexHue);
		surface()->DrawTexturedRect(hueX, svY, hueX + hueW, svY + svSize);

		surface()->DrawSetColor(90, 110, 140, 220);
		surface()->DrawOutlinedRect(hueX, svY, hueX + hueW, svY + svSize);

		int hueY = svY + (int)roundf(m_flHue * (svSize - 1));
		surface()->DrawSetColor(255, 255, 255, 255);
		surface()->DrawFilledRect(hueX - 2, hueY - 2, hueX + hueW + 2, hueY + 2);
		surface()->DrawSetColor(0, 0, 0, 255);
		surface()->DrawOutlinedRect(hueX - 2, hueY - 2, hueX + hueW + 2, hueY + 2);

		// 3. Шахматка Alpha из кэшированной текстуры + аппаратный вертикальный градиент
		surface()->DrawSetColor(255, 255, 255, 255);
		surface()->DrawSetTexture(m_nTexChecker);
		surface()->DrawTexturedRect(alphaX, svY, alphaX + alphaW, svY + svSize);

		Color solidCol = HSVtoRGBColor(m_flHue, m_flSat, m_flVal, 255);
		surface()->DrawSetColor(solidCol.r(), solidCol.g(), solidCol.b(), 255);
		surface()->DrawFilledRectFade(alphaX, svY, alphaX + alphaW, svY + svSize, 255, m_nMinAlpha, false);

		surface()->DrawSetColor(90, 110, 140, 220);
		surface()->DrawOutlinedRect(alphaX, svY, alphaX + alphaW, svY + svSize);

		float alphaFrac = (255 > m_nMinAlpha)
			? (float)(m_nAlpha - m_nMinAlpha) / (float)(255 - m_nMinAlpha)
			: 1.0f;
		int alphaY = svY + (int)roundf((1.0f - clamp(alphaFrac, 0.0f, 1.0f)) * (svSize - 1));
		surface()->DrawSetColor(255, 255, 255, 255);
		surface()->DrawFilledRect(alphaX - 2, alphaY - 2, alphaX + alphaW + 2, alphaY + 2);
		surface()->DrawSetColor(0, 0, 0, 255);
		surface()->DrawOutlinedRect(alphaX - 2, alphaY - 2, alphaX + alphaW + 2, alphaY + 2);

		// 4. Пресеты снизу
		int totalLeftW = (alphaX + alphaW) - svX;
		int swGap = PropScale(3);
		int swW = max(12, (totalLeftW - swGap * (NUM_PRESETS - 1)) / NUM_PRESETS);
		int swH = PropScale(20);
		int swY = svY + svSize + PropScale(6);

		for (int i = 0; i < NUM_PRESETS; ++i)
		{
			int sx = svX + i * (swW + swGap);
			int curW = (i == NUM_PRESETS - 1) ? (svX + totalLeftW - sx) : swW;

			surface()->DrawSetColor(m_Presets[i]);
			surface()->DrawFilledRect(sx, swY, sx + curW, swY + swH);
			surface()->DrawSetColor(220, 230, 245, 190);
			surface()->DrawOutlinedRect(sx, swY, sx + curW, swY + swH);
		}
	}

	void CColorSelectionPanel::SyncTextFields(Panel* pSkipField)
	{
		m_bUpdatingText = true;

		Color c = GetSelectedColor();
		char buf[64];

		if (pSkipField != m_pFmtEdits[FMT_COLOR_FUNC])
		{
			if (m_nAlpha < 255)
				Q_snprintf(buf, sizeof(buf), "Color( %d, %d, %d, %d )", c.r(), c.g(), c.b(), m_nAlpha);
			else
				Q_snprintf(buf, sizeof(buf), "Color( %d, %d, %d )", c.r(), c.g(), c.b());
			m_pFmtEdits[FMT_COLOR_FUNC]->SetText(buf);
		}

		if (pSkipField != m_pFmtEdits[FMT_HEX])
		{
			if (m_nAlpha < 255)
				Q_snprintf(buf, sizeof(buf), "#%02X%02X%02X%02X", c.r(), c.g(), c.b(), m_nAlpha);
			else
				Q_snprintf(buf, sizeof(buf), "#%02X%02X%02X", c.r(), c.g(), c.b());
			m_pFmtEdits[FMT_HEX]->SetText(buf);
		}

		if (pSkipField != m_pFmtEdits[FMT_HSL])
		{
			int hDeg = 0, sPct = 0, lPct = 0;
			RGBtoHSL(c.r(), c.g(), c.b(), hDeg, sPct, lPct);
			Q_snprintf(buf, sizeof(buf), "hsl( %d, %d%%, %d%% )", hDeg, sPct, lPct);
			m_pFmtEdits[FMT_HSL]->SetText(buf);
		}

		if (pSkipField != m_pFmtEdits[FMT_RGB])
		{
			Q_snprintf(buf, sizeof(buf), "rgb( %d, %d, %d )", c.r(), c.g(), c.b());
			m_pFmtEdits[FMT_RGB]->SetText(buf);
		}

		if (pSkipField != m_pFmtEdits[FMT_FLOAT])
		{
			if (m_nAlpha < 255)
				Q_snprintf(buf, sizeof(buf), "%.2ff, %.2ff, %.2ff, %.2ff", c.r() / 255.0f, c.g() / 255.0f, c.b() / 255.0f, m_nAlpha / 255.0f);
			else
				Q_snprintf(buf, sizeof(buf), "%.2ff, %.2ff, %.2ff", c.r() / 255.0f, c.g() / 255.0f, c.b() / 255.0f);
			m_pFmtEdits[FMT_FLOAT]->SetText(buf);
		}

		m_bUpdatingText = false;
	}

	void CColorSelectionPanel::OnTextChanged(Panel* panel)
	{
		if (m_bUpdatingText || !panel)
			return;

		int editedIdx = -1;
		for (int i = 0; i < FMT_COUNT; ++i)
		{
			if (panel == m_pFmtEdits[i])
			{
				editedIdx = i;
				break;
			}
		}
		if (editedIdx < 0)
			return;

		char szText[64];
		m_pFmtEdits[editedIdx]->GetText(szText, sizeof(szText));

		int r = 0, g = 0, b = 0, a = m_nAlpha;
		bool bParsed = false;

		if (editedIdx == FMT_COLOR_FUNC || editedIdx == FMT_RGB)
		{
			float nums[4] = { 0 };
			int cnt = ExtractNumbers(szText, nums, 4);
			if (cnt >= 3)
			{
				r = clamp((int)roundf(nums[0]), 0, 255);
				g = clamp((int)roundf(nums[1]), 0, 255);
				b = clamp((int)roundf(nums[2]), 0, 255);
				if (editedIdx == FMT_COLOR_FUNC && cnt >= 4)
					a = clamp((int)roundf(nums[3]), m_nMinAlpha, 255);
				bParsed = true;
			}
		}
		else if (editedIdx == FMT_HEX)
		{
			const char* pHex = szText;
			while (*pHex == ' ' || *pHex == '#')
				++pHex;

			int len = Q_strlen(pHex);
			if (len == 6 || len == 8)
			{
				unsigned int hexVal = 0;
				if (sscanf(pHex, "%x", &hexVal) == 1)
				{
					if (len == 6)
					{
						r = (hexVal >> 16) & 0xFF;
						g = (hexVal >> 8) & 0xFF;
						b = hexVal & 0xFF;
					}
					else
					{
						r = (hexVal >> 24) & 0xFF;
						g = (hexVal >> 16) & 0xFF;
						b = (hexVal >> 8) & 0xFF;
						a = clamp((int)(hexVal & 0xFF), m_nMinAlpha, 255);
					}
					bParsed = true;
				}
			}
		}
		else if (editedIdx == FMT_HSL)
		{
			float nums[3] = { 0 };
			if (ExtractNumbers(szText, nums, 3) >= 3)
			{
				HSLtoRGB(nums[0], nums[1], nums[2], r, g, b);
				bParsed = true;
			}
		}
		else if (editedIdx == FMT_FLOAT)
		{
			float nums[4] = { 0 };
			int cnt = ExtractNumbers(szText, nums, 4);
			if (cnt >= 3)
			{
				r = clamp((int)roundf(nums[0] * 255.0f), 0, 255);
				g = clamp((int)roundf(nums[1] * 255.0f), 0, 255);
				b = clamp((int)roundf(nums[2] * 255.0f), 0, 255);
				if (cnt >= 4)
					a = clamp((int)roundf(nums[3] * 255.0f), m_nMinAlpha, 255);
				bParsed = true;
			}
		}

		if (bParsed)
		{
			float prevHue = m_flHue;
			RGBtoHSV(r, g, b, m_flHue, m_flSat, m_flVal);
			if (fabsf(m_flHue - prevHue) > 0.0001f)
			{
				m_bDirtySVTexture = true;
			}
			m_nAlpha = clamp(a, m_nMinAlpha, 255);
			SyncTextFields(m_pFmtEdits[editedIdx]);
			Repaint();
			NotifyParentChanged();
		}
	}

	void CColorSelectionPanel::CopyFieldToClipboard(int idx)
	{
		if (idx < 0 || idx >= FMT_COUNT)
			return;

		wchar_t wszText[64];
		m_pFmtEdits[idx]->GetText(wszText, sizeof(wszText));
		vgui::system()->SetClipboardText(wszText, wcslen(wszText));
	}

	void CColorSelectionPanel::OnCommand(const char* command)
	{
		if (!Q_strnicmp(command, "CopyFmt_", 8))
		{
			int idx = atoi(command + 8);
			CopyFieldToClipboard(idx);
			return;
		}
		BaseClass::OnCommand(command);
	}

	void CColorSelectionPanel::OnMousePressed(MouseCode code)
	{
		if (code == MOUSE_LEFT && IsEnabled())
		{
			int mx, my;
			vgui::input()->GetCursorPos(mx, my);
			ScreenToLocal(mx, my);

			int svX, svY, svSize, hueX, hueW, alphaX, alphaW, infoX, infoW;
			GetSubRects(svX, svY, svSize, hueX, hueW, alphaX, alphaW, infoX, infoW);

			if (mx >= svX && mx <= svX + svSize && my >= svY && my <= svY + svSize)
			{
				m_DragTarget = DRAG_SV_BOX;
				vgui::input()->SetMouseCapture(GetVPanel());
				UpdateFromMouse(mx, my);
				return;
			}

			if (mx >= hueX - 3 && mx <= hueX + hueW + 3 && my >= svY && my <= svY + svSize)
			{
				m_DragTarget = DRAG_HUE_BAR;
				vgui::input()->SetMouseCapture(GetVPanel());
				UpdateFromMouse(mx, my);
				return;
			}

			if (mx >= alphaX - 3 && mx <= alphaX + alphaW + 3 && my >= svY && my <= svY + svSize)
			{
				m_DragTarget = DRAG_ALPHA_BAR;
				vgui::input()->SetMouseCapture(GetVPanel());
				UpdateFromMouse(mx, my);
				return;
			}

			int totalLeftW = (alphaX + alphaW) - svX;
			int swGap = PropScale(3);
			int swW = max(12, (totalLeftW - swGap * (NUM_PRESETS - 1)) / NUM_PRESETS);
			int swH = PropScale(20);
			int swY = svY + svSize + PropScale(6);

			if (my >= swY && my <= swY + swH)
			{
				for (int i = 0; i < NUM_PRESETS; ++i)
				{
					int sx = svX + i * (swW + swGap);
					int curW = (i == NUM_PRESETS - 1) ? (svX + totalLeftW - sx) : swW;
					if (mx >= sx && mx <= sx + curW)
					{
						SetColor(m_Presets[i].r(), m_Presets[i].g(), m_Presets[i].b(), m_nAlpha);
						NotifyParentChanged();
						return;
					}
				}
			}
		}
		BaseClass::OnMousePressed(code);
	}

	void CColorSelectionPanel::OnMouseReleased(MouseCode code)
	{
		if (code == MOUSE_LEFT && m_DragTarget != DRAG_NONE)
		{
			m_DragTarget = DRAG_NONE;
			vgui::input()->SetMouseCapture(NULL);
		}
		BaseClass::OnMouseReleased(code);
	}

	void CColorSelectionPanel::OnCursorMoved(int x, int y)
	{
		if (m_DragTarget != DRAG_NONE)
		{
			UpdateFromMouse(x, y);
		}
		BaseClass::OnCursorMoved(x, y);
	}

	void CColorSelectionPanel::OnMouseCaptureLost()
	{
		m_DragTarget = DRAG_NONE;
		BaseClass::OnMouseCaptureLost();
	}

	void CColorSelectionPanel::UpdateFromMouse(int mx, int my)
	{
		int svX, svY, svSize, hueX, hueW, alphaX, alphaW, infoX, infoW;
		GetSubRects(svX, svY, svSize, hueX, hueW, alphaX, alphaW, infoX, infoW);

		if (m_DragTarget == DRAG_SV_BOX)
		{
			m_flSat = clamp((float)(mx - svX) / (float)max(1, svSize - 1), 0.0f, 1.0f);
			m_flVal = 1.0f - clamp((float)(my - svY) / (float)max(1, svSize - 1), 0.0f, 1.0f);
			SyncTextFields(nullptr);
			Repaint();
			NotifyParentChanged();
		}
		else if (m_DragTarget == DRAG_HUE_BAR)
		{
			float newHue = clamp((float)(my - svY) / (float)max(1, svSize - 1), 0.0f, 1.0f);
			if (fabsf(newHue - m_flHue) > 0.0001f)
			{
				m_flHue = newHue;
				m_bDirtySVTexture = true;
			}
			SyncTextFields(nullptr);
			Repaint();
			NotifyParentChanged();
		}
		else if (m_DragTarget == DRAG_ALPHA_BAR)
		{
			float t = 1.0f - clamp((float)(my - svY) / (float)max(1, svSize - 1), 0.0f, 1.0f);
			m_nAlpha = m_nMinAlpha + (int)roundf(t * (255 - m_nMinAlpha));
			SyncTextFields(nullptr);
			Repaint();
			NotifyParentChanged();
		}
	}

	void CColorSelectionPanel::NotifyParentChanged()
	{
		if (GetParent())
		{
			GetParent()->OnCommand("OptionChanged");
		}
	}

	// =========================================================================
	// CTouchSegmentRow
	// =========================================================================
	CTouchSegmentRow::CTouchSegmentRow( Panel *parent, const char *name, const wchar_t *labelText,
		const wchar_t **options, int numOptions, int defaultIdx )
		: BaseClass( parent, name )
	{
		SetPaintBackgroundEnabled( true );
		SetPaintBorderEnabled( false );
		SetMouseInputEnabled( true );

		m_pLabel = new Label( this, "SegLabel", labelText ? labelText : L"" );
		m_pLabel->SetMouseInputEnabled( false );

		m_nCount = clamp( numOptions, 1, (int)MAX_SEGMENTS );
		for ( int i = 0; i < m_nCount; ++i )
		{
			V_wcsncpy( m_wszOptions[i], ( options && options[i] ) ? options[i] : L"", sizeof( m_wszOptions[i] ) );
		}
		m_nSelected = clamp( defaultIdx, 0, m_nCount - 1 );
	}

	void CTouchSegmentRow::SetSelectedIndex( int idx )
	{
		m_nSelected = clamp( idx, 0, m_nCount - 1 );
		Repaint();
	}

	void CTouchSegmentRow::SetOptionText( int idx, const wchar_t *text )
	{
		if ( idx >= 0 && idx < m_nCount )
		{
			V_wcsncpy( m_wszOptions[idx], text ? text : L"", sizeof( m_wszOptions[idx] ) );
			Repaint();
		}
	}

	void CTouchSegmentRow::ApplySchemeSettings( IScheme *pScheme )
	{
		BaseClass::ApplySchemeSettings( pScheme );
		HFont f = pScheme->GetFont( "Trebuchet18", true );
		if ( f == INVALID_FONT )
			f = pScheme->GetFont( "Default", true );

		m_pLabel->SetFont( f );
		m_pLabel->SetFgColor( Color( 235, 240, 248, 255 ) );
	}

	void CTouchSegmentRow::PerformLayout()
	{
		BaseClass::PerformLayout();
		int w, h;
		GetSize( w, h );
		int pad = PropScale( 10 );
		int rightW = ( w * 56 ) / 100;
		m_pLabel->SetBounds( pad, 0, max( 60, w - rightW - pad * 2 ), h );
	}

	void CTouchSegmentRow::PaintBackground()
	{
		int w, h;
		GetSize( w, h );

		surface()->DrawSetColor( 18, 23, 33, 215 );
		surface()->DrawFilledRect( 0, 0, w, h );

		surface()->DrawSetColor( 45, 58, 80, 140 );
		surface()->DrawFilledRect( 0, h - 1, w, h );
	}

	void CTouchSegmentRow::Paint()
	{
		BaseClass::Paint();

		int w, h;
		GetSize( w, h );

		int padY = PropScale( 4 );
		int padR = PropScale( 6 );
		int gap = PropScale( 4 );
		int rightW = ( w * 56 ) / 100 - padR;
		int startX = w - padR - rightW;
		int segH = max( 16, h - padY * 2 );
		int segW = ( rightW - gap * ( m_nCount - 1 ) ) / m_nCount;

		IScheme *pScheme = scheme()->GetIScheme( GetScheme() );
		HFont hFont = pScheme ? pScheme->GetFont( "DefaultSmall", true ) : INVALID_FONT;
		if ( hFont == INVALID_FONT && pScheme )
			hFont = pScheme->GetFont( "Default", true );

		for ( int i = 0; i < m_nCount; ++i )
		{
			int sx = startX + i * ( segW + gap );
			int sw = ( i == m_nCount - 1 ) ? ( startX + rightW - sx ) : segW;
			bool bActive = ( i == m_nSelected );

			if ( !IsEnabled() )
			{
				surface()->DrawSetColor( 24, 28, 36, 150 );
			}
			else if ( bActive )
			{
				surface()->DrawSetColor( 125, 165, 215, 255 );
			}
			else
			{
				surface()->DrawSetColor( 34, 41, 54, 240 );
			}
			surface()->DrawFilledRect( sx, padY, sx + sw, padY + segH );

			if ( bActive && IsEnabled() )
			{
				surface()->DrawSetColor( 195, 220, 250, 255 );
				surface()->DrawOutlinedRect( sx, padY, sx + sw, padY + segH );
			}

			if ( hFont != INVALID_FONT )
			{
				int tw = 0, th = 0;
				surface()->GetTextSize( hFont, m_wszOptions[i], tw, th );
				int tx = sx + ( sw - tw ) / 2;
				int ty = padY + ( segH - th ) / 2;

				surface()->DrawSetTextFont( hFont );
				if ( !IsEnabled() )
					surface()->DrawSetTextColor( 110, 115, 125, 180 );
				else if ( bActive )
					surface()->DrawSetTextColor( 255, 255, 255, 255 );
				else
					surface()->DrawSetTextColor( 185, 195, 210, 255 );

				surface()->DrawSetTextPos( tx, ty );
				surface()->DrawPrintText( m_wszOptions[i], wcslen( m_wszOptions[i] ) );
			}
		}
	}

	void CTouchSegmentRow::OnMousePressed( MouseCode code )
	{
		if ( code == MOUSE_LEFT && IsEnabled() )
		{
			int mx, my;
			vgui::input()->GetCursorPos( mx, my );
			ScreenToLocal( mx, my );

			int w, h;
			GetSize( w, h );
			int padR = PropScale( 6 );
			int gap = PropScale( 4 );
			int rightW = ( w * 56 ) / 100 - padR;
			int startX = w - padR - rightW;
			int segW = ( rightW - gap * ( m_nCount - 1 ) ) / m_nCount;

			if ( mx >= startX && mx <= startX + rightW )
			{
				int clickedIdx = clamp( ( mx - startX ) / ( segW + gap ), 0, m_nCount - 1 );
				if ( clickedIdx != m_nSelected )
				{
					m_nSelected = clickedIdx;
					Repaint();
					if ( GetParent() )
						GetParent()->OnCommand( "OptionChanged" );
				}
				return;
			}
		}
		BaseClass::OnMousePressed( code );
	}

	// =========================================================================
	// CTouchStepperRow
	// =========================================================================
	CTouchStepperRow::CTouchStepperRow( Panel *parent, const char *name, const wchar_t *labelText, const char *commandPrefix )
		: BaseClass( parent, name )
	{
		Q_strncpy( m_szCmdPrefix, commandPrefix ? commandPrefix : "", sizeof( m_szCmdPrefix ) );
		SetPaintBackgroundEnabled( true );
		SetPaintBorderEnabled( false );
		SetMouseInputEnabled( true );

		m_pLabel = new Label( this, "StepLabel", labelText ? labelText : L"" );
		m_pLabel->SetMouseInputEnabled( false );

		m_pValueLabel = new Label( this, "StepValue", L"" );
		m_pValueLabel->SetContentAlignment( Label::a_center );
		m_pValueLabel->SetMouseInputEnabled( false );
	}

	void CTouchStepperRow::SetValueText( const wchar_t *text )
	{
		m_pValueLabel->SetText( text ? text : L"" );
		Repaint();
	}

	void CTouchStepperRow::ApplySchemeSettings( IScheme *pScheme )
	{
		BaseClass::ApplySchemeSettings( pScheme );
		HFont f = pScheme->GetFont( "Trebuchet18", true );
		if ( f == INVALID_FONT )
			f = pScheme->GetFont( "Default", true );

		m_pLabel->SetFont( f );
		m_pLabel->SetFgColor( Color( 235, 240, 248, 255 ) );

		m_pValueLabel->SetFont( f );
		m_pValueLabel->SetFgColor( Color( 245, 248, 255, 255 ) );
	}

	void CTouchStepperRow::PerformLayout()
	{
		BaseClass::PerformLayout();
		int w, h;
		GetSize( w, h );

		int pad = PropScale( 10 );
		int padR = PropScale( 6 );
		int rightW = ( w * 56 ) / 100 - padR;
		int startX = w - padR - rightW;
		int arrowW = PropScale( 42 );

		m_pLabel->SetBounds( pad, 0, max( 60, startX - pad * 2 ), h );
		m_pValueLabel->SetBounds( startX + arrowW, 0, max( 40, rightW - arrowW * 2 ), h );
	}

	void CTouchStepperRow::PaintBackground()
	{
		int w, h;
		GetSize( w, h );

		surface()->DrawSetColor( 18, 23, 33, 215 );
		surface()->DrawFilledRect( 0, 0, w, h );

		surface()->DrawSetColor( 45, 58, 80, 140 );
		surface()->DrawFilledRect( 0, h - 1, w, h );

		int padY = PropScale( 4 );
		int padR = PropScale( 6 );
		int rightW = ( w * 56 ) / 100 - padR;
		int startX = w - padR - rightW;

		surface()->DrawSetColor( 34, 41, 54, 245 );
		surface()->DrawFilledRect( startX, padY, startX + rightW, h - padY );
	}

	void CTouchStepperRow::Paint()
	{
		BaseClass::Paint();

		int w, h;
		GetSize( w, h );
		int padR = PropScale( 6 );
		int rightW = ( w * 56 ) / 100 - padR;
		int startX = w - padR - rightW;
		int arrowW = PropScale( 42 );

		IScheme *pScheme = scheme()->GetIScheme( GetScheme() );
		HFont hFont = pScheme ? pScheme->GetFont( "Trebuchet18", true ) : INVALID_FONT;
		if ( hFont != INVALID_FONT )
		{
			surface()->DrawSetTextFont( hFont );
			surface()->DrawSetTextColor( IsEnabled() ? Color( 180, 200, 230, 255 ) : Color( 90, 95, 105, 180 ) );

			int tw = 0, th = 0;
			surface()->GetTextSize( hFont, L"<", tw, th );
			surface()->DrawSetTextPos( startX + ( arrowW - tw ) / 2, ( h - th ) / 2 );
			surface()->DrawPrintText( L"<", 1 );

			surface()->GetTextSize( hFont, L">", tw, th );
			surface()->DrawSetTextPos( startX + rightW - arrowW + ( arrowW - tw ) / 2, ( h - th ) / 2 );
			surface()->DrawPrintText( L">", 1 );
		}
	}

	void CTouchStepperRow::OnMousePressed( MouseCode code )
	{
		if ( code == MOUSE_LEFT && IsEnabled() )
		{
			int mx, my;
			vgui::input()->GetCursorPos( mx, my );
			ScreenToLocal( mx, my );

			int w, h;
			GetSize( w, h );
			int padR = PropScale( 6 );
			int rightW = ( w * 56 ) / 100 - padR;
			int startX = w - padR - rightW;

			if ( mx >= startX && mx <= startX + rightW && GetParent() )
			{
				char cmd[96];
				if ( mx < startX + rightW / 2 )
					Q_snprintf( cmd, sizeof( cmd ), "%s_Prev", m_szCmdPrefix );
				else
					Q_snprintf( cmd, sizeof( cmd ), "%s_Next", m_szCmdPrefix );

				GetParent()->OnCommand( cmd );
				return;
			}
		}
		BaseClass::OnMousePressed( code );
	}

}
