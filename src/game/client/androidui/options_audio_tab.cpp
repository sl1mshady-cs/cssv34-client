#include "cbase.h"
#include "options_audio_tab.h"
#include <vgui_controls/ScrollBar.h>
#include <tier1/convar.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

namespace AndroidUI
{
	COptionsTabAudio::COptionsTabAudio( Panel *parent )
		: BaseClass( parent, "OptionsTabAudio" )
	{
		m_pScrollBar = new ScrollBar( this, "AudioScrollBar", true );
		m_pScrollBar->AddActionSignalTarget( this );

		const wchar_t* qualOpts[3] = {
			LocalizeOrFallback("#AndroidUI_Low",    L"LOW"),
			LocalizeOrFallback("#AndroidUI_Medium", L"MEDIUM"),
			LocalizeOrFallback("#AndroidUI_High",   L"HIGH")
		};
		const wchar_t* capOpts[3] = {
			LocalizeOrFallback("#AndroidUI_DisableCaptions", L"NONE"),
			LocalizeOrFallback("#AndroidUI_AllCaptions",     L"SFX + SUBS"),
			LocalizeOrFallback("#AndroidUI_OnlyDialogues",   L"SUBTITLES")
		};
		const wchar_t* toggleOpts[2] = {
			LocalizeOrFallback("#AndroidUI_Off", L"OFF"),
			LocalizeOrFallback("#AndroidUI_On",  L"ON")
		};

		m_pSliderSfxVolume = new CTouchSliderRow(this, "SfxVol", LocalizeOrFallback("#AndroidUI_SoundVolume", L"GAME VOLUME"), 0.0f, 1.0f, 0.05f, false);
		m_pSliderMusicVolume = new CTouchSliderRow(this, "MusicVol", LocalizeOrFallback("#AndroidUI_MusicVolume", L"MUSIC VOLUME"), 0.0f, 1.0f, 0.05f, false);
		m_pSegSoundQuality = new CTouchSegmentRow(this, "SegQuality", LocalizeOrFallback("#AndroidUI_SoundQuality", L"SOUND QUALITY"), qualOpts, 3, 2);
		m_pStepSpeakers = new CTouchStepperRow(this, "StepSpeakers", LocalizeOrFallback("#AndroidUI_SpeakerType", L"SPEAKER CONFIGURATION"), "Speakers");
		m_pSegCaptions = new CTouchSegmentRow(this, "SegCaptions", LocalizeOrFallback("#AndroidUI_ClosedCaptions", L"CLOSED CAPTIONS"), capOpts, 3, 0);
		m_pSegMuteLoseFocus = new CTouchSegmentRow(this, "SegMuteFocus", LocalizeOrFallback("#AndroidUI_MuteLoseFocus", L"MUTE SOUND WHEN MINIMIZED"), toggleOpts, 2, 1);

		OnTabOpened();
	}

	void COptionsTabAudio::OnTabOpened()
	{
		ConVarRef cvVol( "volume" );
		if ( cvVol.IsValid() ) m_pSliderSfxVolume->SetValue( cvVol.GetFloat() );

		ConVarRef cvMus( "Snd_MusicVolume" );
		if ( cvMus.IsValid() ) m_pSliderMusicVolume->SetValue( cvMus.GetFloat() );

		ConVarRef cvPitch( "Snd_PitchQuality" );
		ConVarRef cvSlow( "dsp_slow_cpu" );
		if ( cvPitch.IsValid() && cvPitch.GetBool() )
			m_pSegSoundQuality->SetSelectedIndex( 2 );
		else if ( cvSlow.IsValid() && !cvSlow.GetBool() )
			m_pSegSoundQuality->SetSelectedIndex( 1 );
		else
			m_pSegSoundQuality->SetSelectedIndex( 0 );

		ConVarRef cvSpk( "Snd_Surround_Speakers" );
		int spk = cvSpk.IsValid() ? cvSpk.GetInt() : 2;
		if ( spk == 0 ) m_nSpeakersIdx = 0;
		else if ( spk == 4 ) m_nSpeakersIdx = 2;
		else if ( spk == 5 ) m_nSpeakersIdx = 3;
		else if ( spk == 7 ) m_nSpeakersIdx = 4;
		else m_nSpeakersIdx = 1;

		ConVarRef cvCC( "closecaption" );
		ConVarRef cvSub( "cc_subtitles" );
		if ( cvCC.IsValid() && cvCC.GetBool() )
			m_pSegCaptions->SetSelectedIndex( ( cvSub.IsValid() && cvSub.GetBool() ) ? 2 : 1 );
		else
			m_pSegCaptions->SetSelectedIndex( 0 );

		ConVarRef cvMute( "snd_mute_losefocus" );
		if ( cvMute.IsValid() ) m_pSegMuteLoseFocus->SetSelectedIndex( cvMute.GetBool() ? 1 : 0 );

		UpdateStepperLabels();
	}

	void COptionsTabAudio::ApplyChanges()
	{
		ConVarRef cvVol( "volume" );
		if ( cvVol.IsValid() ) cvVol.SetValue( m_pSliderSfxVolume->GetValue() );

		ConVarRef cvMus( "Snd_MusicVolume" );
		if ( cvMus.IsValid() ) cvMus.SetValue( m_pSliderMusicVolume->GetValue() );

		int qualIdx = m_pSegSoundQuality->GetSelectedIndex();
		ConVarRef cvPitch( "Snd_PitchQuality" );
		ConVarRef cvSlow( "dsp_slow_cpu" );
		if ( cvPitch.IsValid() && cvSlow.IsValid() )
		{
			cvSlow.SetValue( qualIdx == 0 ? 1 : 0 );
			cvPitch.SetValue( qualIdx == 2 ? 1 : 0 );
		}

		const int spkValues[5] = { 0, 2, 4, 5, 7 };
		ConVarRef cvSpk( "Snd_Surround_Speakers" );
		if ( cvSpk.IsValid() ) cvSpk.SetValue( spkValues[m_nSpeakersIdx] );

		ConVarRef cvEnhance( "dsp_enhance_stereo" );
		if ( cvEnhance.IsValid() )
			cvEnhance.SetValue( ( m_nSpeakersIdx == 0 && qualIdx == 2 ) ? 1 : 0 );

		int capIdx = m_pSegCaptions->GetSelectedIndex();
		ConVarRef cvSub( "cc_subtitles" );
		if ( cvSub.IsValid() ) cvSub.SetValue( capIdx == 2 ? 1 : 0 );
		char cmd[64];
		Q_snprintf( cmd, sizeof( cmd ), "closecaption %d\n", ( capIdx > 0 ) ? 1 : 0 );
		engine->ClientCmd_Unrestricted( cmd );

		ConVarRef cvMute( "snd_mute_losefocus" );
		if ( cvMute.IsValid() ) cvMute.SetValue( m_pSegMuteLoseFocus->GetSelectedIndex() );
	}

	void COptionsTabAudio::PerformLayout()
	{
		BaseClass::PerformLayout();
		LayoutScrollContent();
	}

	void COptionsTabAudio::LayoutScrollContent()
	{
		int w, h;
		GetSize( w, h );

		int sbW = PropScale( 20 );
		int contentW = w - sbW - PropScale( 6 );
		int rowH = PropScale( 44 );
		int gapY = PropScale( 4 );

		Panel *rows[] = {
			m_pSliderSfxVolume,
			m_pSliderMusicVolume,
			m_pSegSoundQuality,
			m_pStepSpeakers,
			m_pSegCaptions,
			m_pSegMuteLoseFocus
		};

		int totalH = ARRAYSIZE( rows ) * rowH + MAX( 0, ARRAYSIZE( rows ) - 1 ) * gapY;
		int maxScroll = max( 0, totalH - h );
		m_nScrollOffset = clamp( m_nScrollOffset, 0, maxScroll );

		m_pScrollBar->SetBounds( w - sbW, 0, sbW, h );
		m_pScrollBar->SetRange( 0, totalH );
		m_pScrollBar->SetRangeWindow( h );
		m_pScrollBar->SetButtonPressedScrollValue( rowH + gapY );
		m_pScrollBar->SetVisible( maxScroll > 0 );

		for ( int i = 0; i < ARRAYSIZE( rows ); ++i )
		{
			int y = i * ( rowH + gapY ) - m_nScrollOffset;
			rows[i]->SetBounds( 0, y, contentW, rowH );
		}
	}

	void COptionsTabAudio::OnMouseWheeled( int delta )
	{
		if ( m_pScrollBar && m_pScrollBar->IsVisible() )
		{
			int step = PropScale( 48 );
			m_pScrollBar->SetValue( m_pScrollBar->GetValue() - delta * step );
			return;
		}
		BaseClass::OnMouseWheeled( delta );
	}

	void COptionsTabAudio::OnSliderMoved()
	{
		if ( m_pScrollBar )
		{
			m_nScrollOffset = m_pScrollBar->GetValue();
			LayoutScrollContent();
		}
	}

	void COptionsTabAudio::OnCommand( const char *command )
	{
		if ( !Q_stricmp( command, "Speakers_Next" ) )
		{
			m_nSpeakersIdx = ( m_nSpeakersIdx + 1 ) % 5;
			UpdateStepperLabels();
			return;
		}
		if ( !Q_stricmp( command, "Speakers_Prev" ) )
		{
			m_nSpeakersIdx = ( m_nSpeakersIdx + 4 ) % 5;
			UpdateStepperLabels();
			return;
		}
		BaseClass::OnCommand( command );
	}

	void COptionsTabAudio::UpdateStepperLabels()
	{
		const wchar_t* spkLabels[5] = {
			LocalizeOrFallback("#AndroidUI_Headphones", L"HEADPHONES"),
			LocalizeOrFallback("#AndroidUI_2Speakers",  L"2 SPEAKERS"),
			LocalizeOrFallback("#AndroidUI_4Speakers",  L"4 SPEAKERS"),
			LocalizeOrFallback("#AndroidUI_5Speakers",  L"5.1 SURROUND"),
			LocalizeOrFallback("#AndroidUI_7Speakers",  L"7.1 SURROUND")
		};

		m_pStepSpeakers->SetValueText(spkLabels[m_nSpeakersIdx]);
	}
}
