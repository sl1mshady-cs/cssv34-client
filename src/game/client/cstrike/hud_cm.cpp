#include "cbase.h"
#include "hud.h"
#include "hudelement.h"
#include "hud_macros.h"
#include "cstrike/cs_hud_chat.h"
#include "iclientmode.h"
#include "bitbuf.h"
#include "usermessages.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"

#include <vgui/ISurface.h>
#include <vgui/ILocalize.h>
#include <vgui/IVGui.h>
#include <vgui_controls/Panel.h>

#include <array>
#include <string>
#include <vector>
#include <cstdlib>
#include <cstring>
#include <algorithm>

#include <Windows.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ISoundEmitterSystemBase* soundemitterbase;

namespace
{
    constexpr int CM_MAX_HUD_CHANNELS = 6;
    constexpr int CM_MAX_PARTS = 16;

    struct ColorSegment
    {
        Color color;
        std::wstring text;
    };

    struct HudChannelSlot
    {
        // Reassembly state
        int expectedParts = 0;
        int receivedParts = 0;
        std::string pendingBuffer;

        // Active display state
        bool active = false;
        float startTime = 0.0f;
        float posX = -1.0f;
        float posY = -1.0f;
        float fadeIn = 0.0f;
        float fadeOut = 0.0f;
        float holdTime = 0.0f;
        Color bgColor = Color(0, 0, 0, 0);
        float bgScale = 1.0f;

        // Multi-line parsed segments: lines -> segments
        std::vector<std::vector<ColorSegment>> lines;

        void ResetPending()
        {
            expectedParts = 0;
            receivedParts = 0;
            pendingBuffer.clear();
        }

        void ClearActive()
        {
            active = false;
            lines.clear();
        }
    };

    struct BigSayAssembler
    {
        int expectedParts = 0;
        int receivedParts = 0;
        int author = 0;
        std::string buffer;

        void Reset()
        {
            expectedParts = 0;
            receivedParts = 0;
            author = 0;
            buffer.clear();
        }
    };

    static bool ParseHexByte(const char* p, uint8& out)
    {
        char buf[3] = { p[0], p[1], '\0' };
        char* end = nullptr;
        unsigned long val = strtoul(buf, &end, 16);
        if (end != buf + 2)
            return false;
        out = static_cast<uint8>(val & 0xFF);
        return true;
    }

    static std::wstring Utf8ToWide(const std::string& utf8)
    {
        if (utf8.empty())
            return std::wstring();

        int needed = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), nullptr, 0);
        if (needed <= 0)
            return std::wstring();

        std::wstring out(needed, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), &out[0], needed);
        return out;
    }

    // Parses \x01 (default), \x07RRGGBB, \x08RRGGBBAA, and \n line breaks
    static std::vector<std::vector<ColorSegment>> ParseHudColoredLines(const std::string& raw, const Color& defaultColor)
    {
        std::vector<std::vector<ColorSegment>> result;
        result.emplace_back();

        Color currentColor = defaultColor;
        std::string currentUtf8;

        auto flushSegment = [&]()
            {
                if (!currentUtf8.empty())
                {
                    ColorSegment seg;
                    seg.color = currentColor;
                    seg.text = Utf8ToWide(currentUtf8);
                    result.back().push_back(std::move(seg));
                    currentUtf8.clear();
                }
            };

        const size_t len = raw.size();
        for (size_t i = 0; i < len; ++i)
        {
            unsigned char ch = static_cast<unsigned char>(raw[i]);

            if (ch == '\r')
            {
                continue;
            }
            if (ch == '\n')
            {
                flushSegment();
                result.emplace_back();
                continue;
            }
            if (ch == 0x01)
            {
                flushSegment();
                currentColor = defaultColor;
                continue;
            }
            if (ch == 0x07 && i + 6 < len)
            {
                uint8 r = 255, g = 255, b = 255;
                if (ParseHexByte(&raw[i + 1], r) &&
                    ParseHexByte(&raw[i + 3], g) &&
                    ParseHexByte(&raw[i + 5], b))
                {
                    flushSegment();
                    currentColor = Color(r, g, b, 255);
                    i += 6;
                    continue;
                }
            }
            if (ch == 0x08 && i + 8 < len)
            {
                uint8 r = 255, g = 255, b = 255, a = 255;
                if (ParseHexByte(&raw[i + 1], r) &&
                    ParseHexByte(&raw[i + 3], g) &&
                    ParseHexByte(&raw[i + 5], b) &&
                    ParseHexByte(&raw[i + 7], a))
                {
                    flushSegment();
                    currentColor = Color(r, g, b, a);
                    i += 8;
                    continue;
                }
            }
            if (ch < 0x20)
            {
                continue;
            }

            currentUtf8.push_back(raw[i]);
        }

        flushSegment();
        return result;
    }

    static float ComputeCoord(float pos, int screenSize, int blockSize)
    {
        if (pos == -1.0f)
        {
            return (screenSize - blockSize) * 0.5f;
        }
        if (pos < 0.0f)
        {
            float rightEdge = (1.0f + pos) * screenSize;
            return rightEdge - blockSize;
        }
        return pos * screenSize;
    }
}

class CHudClientMod : public CHudElement, public vgui::Panel
{
    DECLARE_CLASS_SIMPLE(CHudClientMod, vgui::Panel);

public:
    explicit CHudClientMod(const char* pElementName);

    virtual void Init() override;
    virtual void VidInit() override;
    virtual void Reset() override;
    virtual void ApplySchemeSettings(vgui::IScheme* pScheme) override;
    virtual void Paint() override;
    virtual bool ShouldDraw() override;

    void OnKeyHintText(bf_read& msg);
    void OnBigSayText(bf_read& msg);
    void OnBigHudMsg(bf_read& msg, bool withBg);
    void OnSoundOverrides(bf_read& msg);

private:
    void PaintHudChannels(int screenW, int screenH);
    void PaintKeyHint(int screenW, int screenH);
    void PrintToChatHud(int authorIndex, const std::string& text);

    std::array<HudChannelSlot, CM_MAX_HUD_CHANNELS> m_Channels;
    BigSayAssembler m_BigSay;

    bool m_bKeyHintActive = false;
    float m_flKeyHintEndTime = 0.0f;
    std::vector<std::wstring> m_KeyHintLines;

    vgui::HFont m_hHudFont = vgui::INVALID_FONT;
    vgui::HFont m_hHintFont = vgui::INVALID_FONT;
    Color m_DefaultTextColor = Color(255, 255, 255, 255);
};

DECLARE_HUDELEMENT(CHudClientMod);

static CHudClientMod* g_pHudClientMod = nullptr;

static void __MsgFunc_ClientMod_KeyHintText(bf_read& msg)
{
    if (g_pHudClientMod)
        g_pHudClientMod->OnKeyHintText(msg);
}

static void __MsgFunc_ClientMod_BigSayText(bf_read& msg)
{
    if (g_pHudClientMod)
        g_pHudClientMod->OnBigSayText(msg);
}

static void __MsgFunc_ClientMod_BigHudMsg(bf_read& msg)
{
    if (g_pHudClientMod)
        g_pHudClientMod->OnBigHudMsg(msg, false);
}

static void __MsgFunc_ClientMod_BigHudMsgBg(bf_read& msg)
{
    if (g_pHudClientMod)
        g_pHudClientMod->OnBigHudMsg(msg, true);
}

static void __MsgFunc_ClientMod_SoundOverrides(bf_read& msg)
{
    if (g_pHudClientMod)
        g_pHudClientMod->OnSoundOverrides(msg);
}

CHudClientMod::CHudClientMod(const char* pElementName)
    : CHudElement(pElementName), BaseClass(nullptr, "HudClientMod")
{
    g_pHudClientMod = this;
    SetParent(g_pClientMode->GetViewport());
    SetHiddenBits(0);
    SetPaintBackgroundEnabled(false);
    SetMouseInputEnabled(false);
    SetKeyBoardInputEnabled(false);
}

void CHudClientMod::Init()
{
    if (usermessages->LookupUserMessage("ClientMod_KeyHintText") == -1)
        usermessages->Register("ClientMod_KeyHintText", -1);
    if (usermessages->LookupUserMessage("ClientMod_BigSayText") == -1)
        usermessages->Register("ClientMod_BigSayText", -1);
    if (usermessages->LookupUserMessage("ClientMod_BigHudMsg") == -1)
        usermessages->Register("ClientMod_BigHudMsg", -1);
    if (usermessages->LookupUserMessage("ClientMod_SoundOverrides") == -1)
        usermessages->Register("ClientMod_SoundOverrides", -1);
    if (usermessages->LookupUserMessage("ClientMod_BigHudMsgBg") == -1)
        usermessages->Register("ClientMod_BigHudMsgBg", -1);

    usermessages->HookMessage("ClientMod_KeyHintText", __MsgFunc_ClientMod_KeyHintText);
    usermessages->HookMessage("ClientMod_BigSayText", __MsgFunc_ClientMod_BigSayText);
    usermessages->HookMessage("ClientMod_BigHudMsg", __MsgFunc_ClientMod_BigHudMsg);
    usermessages->HookMessage("ClientMod_SoundOverrides", __MsgFunc_ClientMod_SoundOverrides);
    usermessages->HookMessage("ClientMod_BigHudMsgBg", __MsgFunc_ClientMod_BigHudMsgBg);

    Reset();
}

void CHudClientMod::VidInit()
{
    int w = 0, h = 0;
    vgui::surface()->GetScreenSize(w, h);
    SetBounds(0, 0, w, h);
}

void CHudClientMod::Reset()
{
    for (auto& ch : m_Channels)
    {
        ch.ResetPending();
        ch.ClearActive();
    }
    m_BigSay.Reset();
    m_bKeyHintActive = false;
    m_KeyHintLines.clear();
}

void CHudClientMod::ApplySchemeSettings(vgui::IScheme* pScheme)
{
    BaseClass::ApplySchemeSettings(pScheme);

    m_hHudFont = pScheme->GetFont("ClientModHudFont", true);
    if (m_hHudFont == vgui::INVALID_FONT)
        m_hHudFont = pScheme->GetFont("Default", true);

    m_hHintFont = pScheme->GetFont("Default", true);
    m_DefaultTextColor = Color(255, 255, 255, 255);

    int screenW = 0, screenH = 0;
    vgui::surface()->GetScreenSize(screenW, screenH);
    SetBounds(0, 0, screenW, screenH);
}

bool CHudClientMod::ShouldDraw()
{
    if (!CHudElement::ShouldDraw())
        return false;

    if (m_bKeyHintActive)
        return true;

    for (const auto& ch : m_Channels)
    {
        if (ch.active)
            return true;
    }

    return false;
}

void CHudClientMod::OnKeyHintText(bf_read& msg)
{
    char text[256];
    msg.ReadString(text, sizeof(text));

    m_KeyHintLines.clear();
    if (text[0] == '\0')
    {
        m_bKeyHintActive = false;
        return;
    }

    std::wstring wide = Utf8ToWide(text);
    size_t start = 0;
    while (start <= wide.size())
    {
        size_t nl = wide.find(L'\n', start);
        if (nl == std::wstring::npos)
        {
            m_KeyHintLines.push_back(wide.substr(start));
            break;
        }
        m_KeyHintLines.push_back(wide.substr(start, nl - start));
        start = nl + 1;
    }

    m_bKeyHintActive = !m_KeyHintLines.empty();
    m_flKeyHintEndTime = gpGlobals->curtime + 5.0f;

    if (m_bKeyHintActive)
    {
        SetActive(true);
        SetVisible(true);
    }
}

void CHudClientMod::OnBigSayText(bf_read& msg)
{
    int part = msg.ReadByte();
    if (part == 0)
    {
        int totalParts = msg.ReadByte();
        int author = msg.ReadByte();

        m_BigSay.Reset();
        if (totalParts <= 0 || totalParts > CM_MAX_PARTS)
            return;

        m_BigSay.expectedParts = totalParts;
        m_BigSay.author = author;
    }

    if (m_BigSay.expectedParts <= 0 || part != m_BigSay.receivedParts)
    {
        m_BigSay.Reset();
        return;
    }

    char chunk[256];
    msg.ReadString(chunk, sizeof(chunk));
    m_BigSay.buffer += chunk;
    m_BigSay.receivedParts++;

    if (m_BigSay.receivedParts >= m_BigSay.expectedParts)
    {
        PrintToChatHud(m_BigSay.author, m_BigSay.buffer);
        m_BigSay.Reset();
    }
}

void CHudClientMod::PrintToChatHud(int authorIndex, const std::string& text)
{
    CHudChat* pChat = static_cast<CHudChat*>(GET_HUDELEMENT(CHudChat));
    if (!pChat)
        return;

    size_t start = 0;
    while (start <= text.size())
    {
        size_t nl = text.find('\n', start);
        std::string line = (nl == std::string::npos)
            ? text.substr(start)
            : text.substr(start, nl - start);

        if (!line.empty())
        {
            pChat->ChatPrintf(authorIndex, CHAT_FILTER_NONE, "%s", line.c_str());
        }

        if (nl == std::string::npos)
            break;
        start = nl + 1;
    }
}

void CHudClientMod::OnBigHudMsg(bf_read& msg, bool withBg)
{
    int rawChannel = msg.ReadByte();
    int part = msg.ReadByte();

    int channel = (rawChannel % CM_MAX_HUD_CHANNELS + CM_MAX_HUD_CHANNELS) % CM_MAX_HUD_CHANNELS;
    HudChannelSlot& slot = m_Channels[channel];

    if (part == 0)
    {
        int totalParts = msg.ReadByte();
        float posX = msg.ReadFloat();
        float posY = msg.ReadFloat();
        float fadeIn = msg.ReadFloat();
        float fadeOut = msg.ReadFloat();
        float holdTime = msg.ReadFloat();

        uint8 bgR = 0, bgG = 0, bgB = 0, bgA = 0;
        float bgScale = 1.0f;

        if (withBg)
        {
            bgR = static_cast<uint8>(msg.ReadByte());
            bgG = static_cast<uint8>(msg.ReadByte());
            bgB = static_cast<uint8>(msg.ReadByte());
            bgA = static_cast<uint8>(msg.ReadByte());
            bgScale = msg.ReadFloat();
            msg.ReadLong();
        }

        slot.ResetPending();
        if (totalParts <= 0 || totalParts > CM_MAX_PARTS)
            return;

        slot.expectedParts = totalParts;
        slot.posX = posX;
        slot.posY = posY;
        slot.fadeIn = Max(0.0f, fadeIn);
        slot.fadeOut = Max(0.0f, fadeOut);
        slot.holdTime = Max(0.0f, holdTime);
        slot.bgColor = Color(bgR, bgG, bgB, bgA);
        slot.bgScale = Max(0.0f, bgScale);
    }

    if (slot.expectedParts <= 0 || part != slot.receivedParts)
    {
        slot.ResetPending();
        return;
    }

    char chunk[256];
    msg.ReadString(chunk, sizeof(chunk));
    slot.pendingBuffer += chunk;
    slot.receivedParts++;

    if (slot.receivedParts >= slot.expectedParts)
    {
        slot.lines = ParseHudColoredLines(slot.pendingBuffer, m_DefaultTextColor);
        slot.startTime = gpGlobals->curtime;
        slot.active = !slot.lines.empty();

        if (slot.active)
        {
            SetActive(true);
            SetVisible(true);
        }

        slot.ResetPending();
    }
}

void CHudClientMod::OnSoundOverrides(bf_read& msg)
{
    int action = msg.ReadByte();
    if (!soundemitterbase)
        return;

    if (action == 0)
    {
        soundemitterbase->ClearSoundOverrides();
        return;
    }

    if (action == 1)
    {
        msg.ReadByte();
        char scriptPath[256];
        msg.ReadString(scriptPath, sizeof(scriptPath));

        if (scriptPath[0] != '\0')
        {
            soundemitterbase->AddSoundOverrides(scriptPath, false);
        }
    }
}

void CHudClientMod::Paint()
{
    int screenW = 0, screenH = 0;
    vgui::surface()->GetScreenSize(screenW, screenH);
    if (screenW <= 0 || screenH <= 0)
        return;

    if (GetWide() != screenW || GetTall() != screenH)
    {
        SetBounds(0, 0, screenW, screenH);
    }

    PaintHudChannels(screenW, screenH);
    PaintKeyHint(screenW, screenH);
}

void CHudClientMod::PaintHudChannels(int screenW, int screenH)
{
    if (m_hHudFont == vgui::INVALID_FONT)
        return;

    const int lineHeight = vgui::surface()->GetFontTall(m_hHudFont);
    const float now = gpGlobals->curtime;

    vgui::surface()->DrawSetTextFont(m_hHudFont);

    for (auto& slot : m_Channels)
    {
        if (!slot.active)
            continue;

        float elapsed = now - slot.startTime;
        float totalDuration = slot.fadeIn + slot.holdTime + slot.fadeOut;

        if (elapsed < 0.0f || elapsed >= totalDuration)
        {
            slot.ClearActive();
            continue;
        }

        float alphaScale = 1.0f;
        if (slot.fadeIn > 0.0f && elapsed < slot.fadeIn)
        {
            alphaScale = elapsed / slot.fadeIn;
        }
        else if (slot.fadeOut > 0.0f && elapsed > (slot.fadeIn + slot.holdTime))
        {
            float fadeElapsed = elapsed - (slot.fadeIn + slot.holdTime);
            alphaScale = 1.0f - (fadeElapsed / slot.fadeOut);
        }
        alphaScale = clamp(alphaScale, 0.0f, 1.0f);

        int maxLineWidth = 0;
        std::vector<int> lineWidths(slot.lines.size(), 0);

        for (size_t l = 0; l < slot.lines.size(); ++l)
        {
            int wAccum = 0;
            for (const auto& seg : slot.lines[l])
            {
                int segW = 0, segH = 0;
                vgui::surface()->GetTextSize(m_hHudFont, seg.text.c_str(), segW, segH);
                wAccum += segW;
            }
            lineWidths[l] = wAccum;
            maxLineWidth = Max(maxLineWidth, wAccum);
        }

        int totalHeight = static_cast<int>(slot.lines.size()) * lineHeight;

        const bool drawBg = (slot.bgColor.a() != 0);
        int padX = drawBg ? static_cast<int>(12.0f * slot.bgScale) : 0;
        int padY = drawBg ? static_cast<int>(8.0f * slot.bgScale) : 0;

        int boxW = maxLineWidth + padX * 2;
        int boxH = totalHeight + padY * 2;

        int boxX = static_cast<int>(ComputeCoord(slot.posX, screenW, boxW));
        int boxY = static_cast<int>(ComputeCoord(slot.posY, screenH, boxH));

        boxX = clamp(boxX, 0, Max(0, screenW - boxW));
        boxY = clamp(boxY, 0, Max(0, screenH - boxH));

        int baseX = boxX + padX;
        int baseY = boxY + padY;

        if (drawBg)
        {
            int bgA = static_cast<int>(slot.bgColor.a() * alphaScale);
            vgui::surface()->DrawSetColor(slot.bgColor.r(), slot.bgColor.g(), slot.bgColor.b(), bgA);
            vgui::surface()->DrawFilledRect(boxX, boxY, boxX + boxW, boxY + boxH);
        }

        for (size_t l = 0; l < slot.lines.size(); ++l)
        {
            int lineX = baseX;
            if (slot.posX == -1.0f)
            {
                lineX = baseX + (maxLineWidth - lineWidths[l]) / 2;
            }
            int lineY = baseY + static_cast<int>(l) * lineHeight;

            for (const auto& seg : slot.lines[l])
            {
                if (seg.text.empty())
                    continue;

                int segA = static_cast<int>(seg.color.a() * alphaScale);

                vgui::surface()->DrawSetTextColor(0, 0, 0, segA);
                vgui::surface()->DrawSetTextPos(lineX + 1, lineY + 1);
                vgui::surface()->DrawPrintText(seg.text.c_str(), static_cast<int>(seg.text.size()));

                vgui::surface()->DrawSetTextColor(seg.color.r(), seg.color.g(), seg.color.b(), segA);
                vgui::surface()->DrawSetTextPos(lineX, lineY);
                vgui::surface()->DrawPrintText(seg.text.c_str(), static_cast<int>(seg.text.size()));

                int segW = 0, segH = 0;
                vgui::surface()->GetTextSize(m_hHudFont, seg.text.c_str(), segW, segH);
                lineX += segW;
            }
        }
    }
}

void CHudClientMod::PaintKeyHint(int screenW, int screenH)
{
    if (!m_bKeyHintActive || m_hHintFont == vgui::INVALID_FONT)
        return;

    if (gpGlobals->curtime >= m_flKeyHintEndTime)
    {
        m_bKeyHintActive = false;
        m_KeyHintLines.clear();
        return;
    }

    const int lineHeight = vgui::surface()->GetFontTall(m_hHintFont);
    int maxW = 0;
    for (const auto& line : m_KeyHintLines)
    {
        int w = 0, h = 0;
        vgui::surface()->GetTextSize(m_hHintFont, line.c_str(), w, h);
        maxW = Max(maxW, w);
    }

    const int padX = 14;
    const int padY = 10;
    const int boxW = maxW + padX * 2;
    const int boxH = static_cast<int>(m_KeyHintLines.size()) * lineHeight + padY * 2;

    const int boxX = screenW - boxW - static_cast<int>(screenW * 0.02f);
    const int boxY = (screenH - boxH) / 2;

    vgui::surface()->DrawSetColor(0, 0, 0, 175);
    vgui::surface()->DrawFilledRect(boxX, boxY, boxX + boxW, boxY + boxH);

    vgui::surface()->DrawSetColor(120, 120, 120, 160);
    vgui::surface()->DrawOutlinedRect(boxX, boxY, boxX + boxW, boxY + boxH);

    vgui::surface()->DrawSetTextFont(m_hHintFont);
    vgui::surface()->DrawSetTextColor(255, 220, 100, 255);

    for (size_t i = 0; i < m_KeyHintLines.size(); ++i)
    {
        vgui::surface()->DrawSetTextPos(boxX + padX, boxY + padY + static_cast<int>(i) * lineHeight);
        vgui::surface()->DrawPrintText(
            m_KeyHintLines[i].c_str(),
            static_cast<int>(m_KeyHintLines[i].size()));
    }
}