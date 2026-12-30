#ifndef ANDROIDUI_H
#define ANDROIDUI_H
#ifdef _WIN32
#pragma once
#endif

#include "interface.h"

namespace AndroidUI
{
	bool NeedsAndroidUI();

	void PushChatLine(Color clr, const wchar_t* pwszText);
	void PushChatNewLine();
	void FocusDashboardChat(bool bTeamChat);

	void SetServerHudMenu(const wchar_t* pwszText, int validSlotsMask, bool bActive);

	void Init();

	void Shutdown();
}

#endif // ANDROIDUI_H
