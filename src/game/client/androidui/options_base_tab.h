#ifndef OPTIONS_BASE_TAB_H
#define OPTIONS_BASE_TAB_H
#ifdef _WIN32
#pragma once
#endif

#include "androidui_controls.h"

namespace AndroidUI
{
	class COptionsBaseTab : public CCommandForwardPanel
	{
		DECLARE_CLASS_SIMPLE( COptionsBaseTab, CCommandForwardPanel );

	public:
		COptionsBaseTab( vgui::Panel *parent, const char *panelName )
			: BaseClass( parent, panelName )
		{
			SetProportional(true);
		}

		virtual void OnTabOpened() {}
		virtual void ApplyChanges() = 0;
	};
}

#endif // OPTIONS_BASE_TAB_H
