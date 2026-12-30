#include "cbase.h"
#include "androidui_filebrowser.h"

#include <vgui/ISurface.h>
#include <vgui/IScheme.h>
#include <vgui/ISystem.h>
#include <vgui/ILocalize.h>
#include <vgui_controls/ScrollBar.h>
#include <filesystem.h>
#include <KeyValues.h>
#include <stdlib.h>
#include <sys/stat.h>

#ifdef POSIX
#include <dirent.h>
#include <unistd.h>
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

namespace
{
	void GetDefaultStorageDir(char* outBuf, int bufSize)
	{
#ifdef ANDROID
		const char* pszExt = getenv("EXTERNAL_STORAGE");
		if (pszExt && pszExt[0])
		{
			Q_strncpy(outBuf, pszExt, bufSize);
			return;
		}
		struct stat st;
		if (stat("/storage/emulated/0", &st) == 0 && S_ISDIR(st.st_mode))
		{
			Q_strncpy(outBuf, "/storage/emulated/0", bufSize);
			return;
		}
		if (stat("/sdcard", &st) == 0 && S_ISDIR(st.st_mode))
		{
			Q_strncpy(outBuf, "/sdcard", bufSize);
			return;
		}
		Q_strncpy(outBuf, "/", bufSize);
#elif defined( POSIX )
		const char* pszHome = getenv("HOME");
		Q_strncpy(outBuf, (pszHome && pszHome[0]) ? pszHome : "/", bufSize);
#else
		const char* pszProfile = getenv("USERPROFILE");
		if (pszProfile && pszProfile[0])
		{
			Q_strncpy(outBuf, pszProfile, bufSize);
			return;
		}
		Q_strncpy(outBuf, "C:\\", bufSize);
#endif
	}

	int EntrySortFunc(const void* a, const void* b)
	{
		return 0;
	}
}

namespace AndroidUI
{
	CTouchFileBrowserModal::CTouchFileBrowserModal(Panel* parent, const char* pTitleToken, const wchar_t* pwszFallbackTitle)
		: BaseClass(parent, "TouchFileBrowserDrawer")
	{
		SetProportional(false);
		SetPaintBackgroundEnabled(true);
		SetKeyBoardInputEnabled(true);
		SetMouseInputEnabled(true);

		m_pTitleLabel = new Label(this, "TitleLabel", LocalizeOrFallback(pTitleToken, pwszFallbackTitle));
		m_pBtnClose = new CTouchButton(this, "BtnClose", L"X", "FB_Cancel");
		m_pBtnClose->SetAccentColor(Color(215, 75, 75, 255));
		m_pBtnClose->SetContentAlignment(Label::a_center);

		m_pPathLabel = new Label(this, "PathLabel", L"");
		m_pBtnUp = new CTouchButton(this, "BtnUp", LocalizeOrFallback("#AndroidUI_FB_Up", L"UP"), "FB_Up");
		m_pBtnGameDir = new CTouchButton(this, "BtnGameDir", LocalizeOrFallback("#AndroidUI_FB_GameDir", L"GAME"), "FB_Game");
		m_pBtnHomeDir = new CTouchButton(this, "BtnHomeDir", LocalizeOrFallback("#AndroidUI_FB_HomeDir", L"STORAGE"), "FB_Home");

		m_pBtnUp->SetContentAlignment(Label::a_center);
		m_pBtnGameDir->SetContentAlignment(Label::a_center);
		m_pBtnHomeDir->SetContentAlignment(Label::a_center);

		m_pListViewport = new CCommandForwardPanel(this, "ListViewport");
		m_pListViewport->SetPaintBackgroundEnabled(true);

		m_pScrollBar = new ScrollBar(this, "FBScrollBar", true);
		m_pScrollBar->AddActionSignalTarget(this);

		m_pBtnCancel = new CTouchButton(this, "BtnCancel", LocalizeOrFallback("#AndroidUI_FB_Cancel", L"CANCEL"), "FB_Cancel");
		m_pBtnCancel->SetAccentColor(Color(215, 75, 75, 255));
		m_pBtnCancel->SetContentAlignment(Label::a_center);

		m_pBtnSelect = new CTouchButton(this, "BtnSelect", LocalizeOrFallback("#AndroidUI_FB_Select", L"SELECT"), "FB_Select");
		m_pBtnSelect->SetAccentColor(Color(85, 195, 120, 255));
		m_pBtnSelect->SetContentAlignment(Label::a_center);

		char szInitDir[MAX_PATH] = { 0 };
#ifdef ANDROID
		GetDefaultStorageDir(szInitDir, sizeof(szInitDir));
#else
		if (g_pFullFileSystem)
		{
			g_pFullFileSystem->GetCurrentDirectory(szInitDir, sizeof(szInitDir));
		}
		if (!szInitDir[0])
		{
			GetDefaultStorageDir(szInitDir, sizeof(szInitDir));
		}
#endif

		SetStartDirectory(szInitDir);
		SetVisible(false);
	}

	int CTouchFileBrowserModal::GetSidebarWidth() const
	{
		int w, h;
		surface()->GetScreenSize(w, h);
		return clamp(PropScale(250), 190, w / 3);
	}

	void CTouchFileBrowserModal::SetTitleText(const char* pTitleToken, const wchar_t* pwszFallbackTitle)
	{
		if (m_pTitleLabel)
		{
			m_pTitleLabel->SetText(LocalizeOrFallback(pTitleToken, pwszFallbackTitle));
		}
	}

	void CTouchFileBrowserModal::SetFilters(const char* pszFilters)
	{
		m_Filters.Purge();
		if (!pszFilters || !pszFilters[0])
			return;

		char buf[512];
		Q_strncpy(buf, pszFilters, sizeof(buf));

		char* p = buf;
		while (*p)
		{
			while (*p == ',' || *p == ';' || *p == ' ')
				++p;
			if (!*p)
				break;

			char* start = p;
			while (*p && *p != ',' && *p != ';' && *p != ' ')
				++p;

			char saved = *p;
			*p = '\0';

			const char* ext = start;
			if (ext[0] == '*' && ext[1] == '.')
				ext += 2;
			else if (ext[0] == '.')
				ext += 1;

			if (ext[0] && Q_stricmp(ext, "*") != 0)
			{
				m_Filters.AddToTail(CUtlString(ext));
			}

			if (!saved)
				break;
			++p;
		}

		if (m_bShowingDrives)
			PopulateDrives();
		else
			PopulateDirectory();
	}

	void CTouchFileBrowserModal::SetStartDirectory(const char* pszDir)
	{
		if (!pszDir || !pszDir[0])
			return;

		m_bShowingDrives = false;
		Q_strncpy(m_szCurrentDir, pszDir, sizeof(m_szCurrentDir));
		Q_FixSlashes(m_szCurrentDir);
		Q_AppendSlash(m_szCurrentDir, sizeof(m_szCurrentDir));

		m_nSelectedIdx = -1;
		m_nScrollOffset = 0;
		PopulateDirectory();
	}

	void CTouchFileBrowserModal::OpenDrawer()
	{
		if (m_bShowingDrives)
			PopulateDrives();
		else
			PopulateDirectory();

		SetVisible(true);
		MoveToFront();
		RequestFocus();
		m_flLastThinkTime = Plat_FloatTime();
		m_flSlideTarget = 1.0f;
		UpdateSlideBounds();
		InvalidateLayout(true);
	}

	void CTouchFileBrowserModal::CloseDrawer()
	{
		m_flLastThinkTime = Plat_FloatTime();
		m_flSlideTarget = 0.0f;
	}

	void CTouchFileBrowserModal::OnThink()
	{
		BaseClass::OnThink();

		double now = Plat_FloatTime();
		float dt = (m_flLastThinkTime > 0.0) ? static_cast<float>(now - m_flLastThinkTime) : 0.016f;
		m_flLastThinkTime = now;
		dt = clamp(dt, 0.001f, 0.05f);

		if (fabsf(m_flSlideProgress - m_flSlideTarget) > 0.0001f)
		{
			float step = (m_flSlideTarget - m_flSlideProgress) * clamp(14.0f * dt, 0.05f, 0.45f);
			if (fabsf(step) < 2.5f * dt)
			{
				step = (m_flSlideTarget > m_flSlideProgress) ? (2.5f * dt) : (-2.5f * dt);
			}

			m_flSlideProgress += step;

			if ((m_flSlideTarget > 0.5f && m_flSlideProgress >= m_flSlideTarget) ||
				(m_flSlideTarget < 0.5f && m_flSlideProgress <= m_flSlideTarget))
			{
				m_flSlideProgress = m_flSlideTarget;
			}

			UpdateSlideBounds();
		}
	}

	void CTouchFileBrowserModal::UpdateSlideBounds()
	{
		if (m_flSlideProgress <= 0.001f && m_flSlideTarget <= 0.0f)
		{
			SetVisible(false);
			return;
		}

		int sw, sh;
		surface()->GetScreenSize(sw, sh);

		int sidebarW = GetSidebarWidth();
		int drawerW = max(100, sw - sidebarW);

		int curX = sw - static_cast<int>(drawerW * m_flSlideProgress);
		SetVisible(true);
		SetBounds(curX, 0, drawerW, sh);
	}

	bool CTouchFileBrowserModal::MatchesFilter(const char* pszFileName) const
	{
		if (m_Filters.Count() == 0)
			return true;

		char ext[64] = { 0 };
		Q_ExtractFileExtension(pszFileName, ext, sizeof(ext));
		if (!ext[0])
			return false;

		for (int i = 0; i < m_Filters.Count(); ++i)
		{
			if (!Q_stricmp(ext, m_Filters[i].String()))
				return true;
		}
		return false;
	}

	void CTouchFileBrowserModal::PopulateDrives()
	{
		m_bShowingDrives = true;
		m_Entries.Purge();
		m_nSelectedIdx = -1;
		m_nScrollOffset = 0;
		m_szCurrentDir[0] = '\0';

		m_pPathLabel->SetText(LocalizeOrFallback("#AndroidUI_FB_DrivesTitle", L"DRIVES / STORAGE"));

#ifdef WIN32
		char buf[512] = { 0 };
		int len = vgui::system()->GetAvailableDrives(buf, sizeof(buf));
		const char* pBuf = buf;
		for (int i = 0; i < len / 4; ++i)
		{
			if (pBuf[0])
			{
				FileEntry_t e;
				e.name = pBuf;
				e.fullPath = pBuf;
				e.sizeStr = "<DRIVE>";
				e.bIsDir = true;
				m_Entries.AddToTail(e);
			}
			pBuf += 4;
		}
#else
		FileEntry_t rootEntry;
		rootEntry.name = "/";
		rootEntry.fullPath = "/";
		rootEntry.sizeStr = "<ROOT>";
		rootEntry.bIsDir = true;
		m_Entries.AddToTail(rootEntry);

		char storageDir[MAX_PATH] = { 0 };
		GetDefaultStorageDir(storageDir, sizeof(storageDir));
		if (storageDir[0] && Q_strcmp(storageDir, "/") != 0)
		{
			FileEntry_t stEntry;
			stEntry.name = storageDir;
			stEntry.fullPath = storageDir;
			stEntry.sizeStr = "<STORAGE>";
			stEntry.bIsDir = true;
			m_Entries.AddToTail(stEntry);
		}
#endif

		m_pBtnSelect->SetEnabled(false);
		RebuildRowButtons();
		LayoutList();
	}

	void CTouchFileBrowserModal::PopulateDirectory()
	{
		m_bShowingDrives = false;
		m_Entries.Purge();
		m_nSelectedIdx = -1;
		m_nScrollOffset = 0;

		wchar_t wszPath[MAX_PATH * 2];
		g_pVGuiLocalize->ConvertANSIToUnicode(m_szCurrentDir, wszPath, sizeof(wszPath));
		m_pPathLabel->SetText(wszPath);

		CUtlVector<FileEntry_t> dirs;
		CUtlVector<FileEntry_t> files;

#ifdef POSIX
		char dirNoSlash[MAX_PATH * 2];
		Q_strncpy(dirNoSlash, m_szCurrentDir, sizeof(dirNoSlash));
		if (Q_strlen(dirNoSlash) > 1)
		{
			Q_StripTrailingSlash(dirNoSlash);
		}

		DIR* pDir = opendir(dirNoSlash);
		if (pDir)
		{
			struct dirent* pEnt = nullptr;
			while ((pEnt = readdir(pDir)) != nullptr)
			{
				if (Q_strcmp(pEnt->d_name, ".") == 0 || Q_strcmp(pEnt->d_name, "..") == 0)
					continue;

				char fullPath[MAX_PATH * 2];
				Q_snprintf(fullPath, sizeof(fullPath), "%s%s", m_szCurrentDir, pEnt->d_name);

				struct stat st;
				if (stat(fullPath, &st) != 0)
					continue;

				if (S_ISDIR(st.st_mode))
				{
					FileEntry_t e;
					e.name = pEnt->d_name;
					e.fullPath = fullPath;
					e.sizeStr = "<DIR>";
					e.bIsDir = true;
					dirs.AddToTail(e);
				}
				else if (S_ISREG(st.st_mode) && MatchesFilter(pEnt->d_name))
				{
					FileEntry_t e;
					e.name = pEnt->d_name;
					e.fullPath = fullPath;
					e.sizeStr = Q_pretifymem(static_cast<float>(st.st_size), 0, true);
					e.bIsDir = false;
					files.AddToTail(e);
				}
			}
			closedir(pDir);
		}
#else
		if (g_pFullFileSystem)
		{
			char searchMask[MAX_PATH * 2];
			Q_snprintf(searchMask, sizeof(searchMask), "%s*", m_szCurrentDir);

			FileFindHandle_t fh = FILESYSTEM_INVALID_FIND_HANDLE;
			const char* pszName = g_pFullFileSystem->FindFirst(searchMask, &fh);
			while (pszName)
			{
				if (Q_strcmp(pszName, ".") != 0 && Q_strcmp(pszName, "..") != 0)
				{
					char fullPath[MAX_PATH * 2];
					Q_snprintf(fullPath, sizeof(fullPath), "%s%s", m_szCurrentDir, pszName);

					bool bIsDir = g_pFullFileSystem->FindIsDirectory(fh);
					if (bIsDir)
					{
						FileEntry_t e;
						e.name = pszName;
						e.fullPath = fullPath;
						e.sizeStr = "<DIR>";
						e.bIsDir = true;
						dirs.AddToTail(e);
					}
					else if (MatchesFilter(pszName))
					{
						FileEntry_t e;
						e.name = pszName;
						e.fullPath = fullPath;
						e.sizeStr = Q_pretifymem(g_pFullFileSystem->Size(fullPath), 0, true);
						e.bIsDir = false;
						files.AddToTail(e);
					}
				}
				pszName = g_pFullFileSystem->FindNext(fh);
			}
			if (fh != FILESYSTEM_INVALID_FIND_HANDLE)
			{
				g_pFullFileSystem->FindClose(fh);
			}
		}
#endif

		auto sortEntries = [](CUtlVector<FileEntry_t>& vec)
			{
				for (int i = 0; i < vec.Count() - 1; ++i)
				{
					for (int j = i + 1; j < vec.Count(); ++j)
					{
						if (Q_stricmp(vec[i].name.String(), vec[j].name.String()) > 0)
						{
							FileEntry_t tmp = vec[i];
							vec[i] = vec[j];
							vec[j] = tmp;
						}
					}
				}
			};

		sortEntries(dirs);
		sortEntries(files);

		for (int i = 0; i < dirs.Count(); ++i)
			m_Entries.AddToTail(dirs[i]);
		for (int i = 0; i < files.Count(); ++i)
			m_Entries.AddToTail(files[i]);

		m_pBtnSelect->SetEnabled(false);
		RebuildRowButtons();
		LayoutList();
	}

	void CTouchFileBrowserModal::RebuildRowButtons()
	{
		for (int i = 0; i < m_RowButtons.Count(); ++i)
		{
			m_RowButtons[i]->MarkForDeletion();
		}
		m_RowButtons.Purge();

		for (int i = 0; i < m_Entries.Count(); ++i)
		{
			const FileEntry_t& e = m_Entries[i];

			char szLabel[MAX_PATH + 64];
			if (e.bIsDir)
				Q_snprintf(szLabel, sizeof(szLabel), "[DIR]  %s", e.name.String());
			else
				Q_snprintf(szLabel, sizeof(szLabel), "%s   (%s)", e.name.String(), e.sizeStr.String());

			wchar_t wszLabel[MAX_PATH + 64];
			g_pVGuiLocalize->ConvertANSIToUnicode(szLabel, wszLabel, sizeof(wszLabel));

			char szCmd[32];
			Q_snprintf(szCmd, sizeof(szCmd), "FB_Row_%d", i);

			CTouchButton* pBtn = new CTouchButton(m_pListViewport, szCmd, wszLabel, szCmd);
			pBtn->SetContentAlignment(Label::a_west);
			if (e.bIsDir)
			{
				pBtn->SetAccentColor(Color(110, 175, 255, 255));
			}
			m_RowButtons.AddToTail(pBtn);
		}
	}

	void CTouchFileBrowserModal::ApplySchemeSettings(IScheme* pScheme)
	{
		BaseClass::ApplySchemeSettings(pScheme);

		HFont fTitle = pScheme->GetFont("Trebuchet24", true);
		HFont fPath = pScheme->GetFont("Default", true);
		if (fTitle == INVALID_FONT) fTitle = pScheme->GetFont("Trebuchet18", true);

		m_pTitleLabel->SetFont(fTitle);
		m_pTitleLabel->SetFgColor(Color(255, 255, 255, 255));

		m_pPathLabel->SetFont(fPath);
		m_pPathLabel->SetFgColor(Color(130, 185, 255, 255));

		m_pListViewport->SetBgColor(Color(11, 14, 21, 245));
	}

	void CTouchFileBrowserModal::PaintBackground()
	{
		int w, h;
		GetSize(w, h);

		surface()->DrawSetColor(16, 20, 29, 250);
		surface()->DrawFilledRect(0, 0, w, h);

		surface()->DrawSetColor(50, 95, 165, 220);
		surface()->DrawFilledRect(0, 0, PropScale(2), h);
	}

	void CTouchFileBrowserModal::PerformLayout()
	{
		BaseClass::PerformLayout();

		int w, h;
		GetSize(w, h);
		if (w <= 0 || h <= 0)
			return;

		int pad = PropScale(18);
		int gap = PropScale(8);
		int innerW = w - pad * 2;

		int headerH = PropScale(42);
		int closeW = PropScale(48);
		m_pTitleLabel->SetBounds(pad, pad, max(100, innerW - closeW - gap), headerH);
		m_pBtnClose->SetBounds(w - pad - closeW, pad, closeW, headerH);

		int pathY = pad + headerH + gap;
		int pathH = PropScale(24);
		m_pPathLabel->SetBounds(pad, pathY, innerW, pathH);

		int navY = pathY + pathH + PropScale(4);
		int navH = PropScale(40);
		int navBtnW = (innerW - gap * 2) / 3;
		m_pBtnUp->SetBounds(pad, navY, navBtnW, navH);
		m_pBtnGameDir->SetBounds(pad + navBtnW + gap, navY, navBtnW, navH);
		m_pBtnHomeDir->SetBounds(pad + (navBtnW + gap) * 2, navY, innerW - (navBtnW + gap) * 2, navH);

		int footerH = PropScale(50);
		int footerY = h - pad - footerH;
		int halfFooterW = (innerW - gap) / 2;
		m_pBtnCancel->SetBounds(pad, footerY, halfFooterW, footerH);
		m_pBtnSelect->SetBounds(pad + halfFooterW + gap, footerY, innerW - halfFooterW - gap, footerH);

		int listY = navY + navH + gap;
		int listH = max(60, footerY - gap - listY);
		int sbW = PropScale(20);

		m_pListViewport->SetBounds(pad, listY, innerW - sbW - PropScale(6), listH);
		m_pScrollBar->SetBounds(w - pad - sbW, listY, sbW, listH);

		LayoutList();
	}

	void CTouchFileBrowserModal::LayoutList()
	{
		int vw, vh;
		m_pListViewport->GetSize(vw, vh);

		int rowH = PropScale(44);
		int gapY = PropScale(4);
		int totalH = m_RowButtons.Count() * rowH + max(0, m_RowButtons.Count() - 1) * gapY;

		int maxScroll = max(0, totalH - vh);
		m_nScrollOffset = clamp(m_nScrollOffset, 0, maxScroll);

		m_pScrollBar->SetRange(0, totalH);
		m_pScrollBar->SetRangeWindow(vh);
		m_pScrollBar->SetButtonPressedScrollValue(rowH + gapY);
		m_pScrollBar->SetVisible(maxScroll > 0);

		for (int i = 0; i < m_RowButtons.Count(); ++i)
		{
			int y = i * (rowH + gapY) - m_nScrollOffset;
			m_RowButtons[i]->SetBounds(PropScale(4), y, vw - PropScale(8), rowH);
			m_RowButtons[i]->SetActiveState(i == m_nSelectedIdx);
		}
	}

	void CTouchFileBrowserModal::GoToParentDirectory()
	{
		if (m_bShowingDrives)
			return;

		char path[MAX_PATH * 2];
		Q_strncpy(path, m_szCurrentDir, sizeof(path));
		Q_FixSlashes(path);

#ifdef WIN32
		if (Q_strlen(path) <= 3 && path[1] == ':')
		{
			PopulateDrives();
			return;
		}
#else
		if (Q_strcmp(path, "/") == 0)
		{
			PopulateDrives();
			return;
		}
#endif

		Q_StripTrailingSlash(path);
		Q_StripLastDir(path, sizeof(path));

		if (!path[0])
		{
#ifdef WIN32
			PopulateDrives();
#else
			SetStartDirectory("/");
#endif
			return;
		}

		SetStartDirectory(path);
	}

	void CTouchFileBrowserModal::ConfirmSelection(int itemIdx)
	{
		if (!m_Entries.IsValidIndex(itemIdx))
			return;

		const FileEntry_t& e = m_Entries[itemIdx];
		if (e.bIsDir)
		{
			SetStartDirectory(e.fullPath.String());
			return;
		}

		PostActionSignal(new KeyValues("FileSelected", "fullpath", e.fullPath.String()));
		CloseDrawer();
	}

	void CTouchFileBrowserModal::OnMouseWheeled(int delta)
	{
		if (m_pScrollBar && m_pScrollBar->IsVisible())
		{
			int step = PropScale(48);
			m_pScrollBar->SetValue(m_pScrollBar->GetValue() - delta * step);
			return;
		}
		BaseClass::OnMouseWheeled(delta);
	}

	void CTouchFileBrowserModal::OnSliderMoved()
	{
		if (m_pScrollBar)
		{
			m_nScrollOffset = m_pScrollBar->GetValue();
			LayoutList();
		}
	}

	void CTouchFileBrowserModal::OnCommand(const char* command)
	{
		if (!Q_stricmp(command, "FB_Up"))
		{
			GoToParentDirectory();
			return;
		}
		if (!Q_stricmp(command, "FB_Game"))
		{
			char szGameDir[MAX_PATH] = { 0 };
			if (g_pFullFileSystem)
				g_pFullFileSystem->GetCurrentDirectory(szGameDir, sizeof(szGameDir));
			if (szGameDir[0])
				SetStartDirectory(szGameDir);
			return;
		}
		if (!Q_stricmp(command, "FB_Home"))
		{
			char szHomeDir[MAX_PATH] = { 0 };
			GetDefaultStorageDir(szHomeDir, sizeof(szHomeDir));
			SetStartDirectory(szHomeDir);
			return;
		}
		if (!Q_stricmp(command, "FB_Select"))
		{
			if (m_Entries.IsValidIndex(m_nSelectedIdx))
			{
				ConfirmSelection(m_nSelectedIdx);
			}
			return;
		}
		if (!Q_stricmp(command, "FB_Cancel"))
		{
			CloseDrawer();
			return;
		}
		if (!Q_strnicmp(command, "FB_Row_", 7))
		{
			int idx = atoi(command + 7);
			if (m_Entries.IsValidIndex(idx))
			{
				if (m_Entries[idx].bIsDir)
				{
					SetStartDirectory(m_Entries[idx].fullPath.String());
				}
				else if (m_nSelectedIdx == idx)
				{
					ConfirmSelection(idx);
				}
				else
				{
					m_nSelectedIdx = idx;
					m_pBtnSelect->SetEnabled(true);
					LayoutList();
				}
			}
			return;
		}

		BaseClass::OnCommand(command);
	}
}
