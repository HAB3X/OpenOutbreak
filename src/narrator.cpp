// The game's text read aloud (narrator.h)
#include "narrator.h"

#include "mod_settings.h"
#include "pointer.h"
#include "ps2/recomp.h"
#include "ps2/speech.h"
#include "text_map.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <string>

namespace Narrator
{
namespace
{
int g_menusRow = -1, g_linesRow = -1, g_speedRow = -1;
const char* const OffOn[] = {"Off", "On", nullptr};
const char* const Speeds[] = {"Slow", "Normal", "Fast", "Faster", nullptr};
constexpr float SpeedRates[] = {0.75f, 1.0f, 1.3f, 1.7f};

void WriteSpeed(int v) { Ps2::SpeechSetRate(SpeedRates[std::clamp(v, 0, 3)]); }

bool Menus() { return g_menusRow >= 0 && ModSettings::Choice(g_menusRow) != 0; }
bool Lines() { return g_linesRow >= 0 && ModSettings::Choice(g_linesRow) != 0; }

// A string worth saying: it has a letter in it (or a Japanese character), not only digits, a sign or a single mark
bool Sayable(const char* bytes)
{
    int letters = 0;
    for (const unsigned char* p = reinterpret_cast<const unsigned char*>(bytes); *p != 0; p++)
    {
        if (std::isalpha(*p) || *p >= 0x80)
        {
            letters++;
        }
    }
    return letters >= 2;
}

// The strings drawn within a place, in the order drawn, as one line
std::string Within(const Pointer::Rect& place)
{
    const TextMap::Drawn* drawn;
    const int count = TextMap::Last(drawn);
    std::string line;
    for (int n = 0; n < count; n++)
    {
        const Pointer::Rect& r = drawn[n].place;
        const float cx = (r.x0 + r.x1) / 2, cy = (r.y0 + r.y1) / 2;
        if (place.Contains(cx, cy) && Sayable(drawn[n].bytes))
        {
            line += (line.empty() ? "" : " ");
            line += drawn[n].bytes;
        }
    }
    return line;
}

std::string g_lastFocus;
// The lines (outside the menu's items) drawn at the last blank, and the ones said lately, so a line that stays up is said once
std::array<std::string, 64> g_previous;
int g_previousCount = 0;
std::array<std::string, 16> g_said;
int g_saidNext = 0;

bool Said(const std::string& line) { return std::find(g_said.begin(), g_said.end(), line) != g_said.end(); }
}

bool Reading() { return Menus(); }

void Use()
{
    if (!Ps2::SpeechAvailable())
    {
        return;
    }
    g_menusRow = ModSettings::Add({"Sound", "Speech", "Read menus aloud", "The computer's voice says the menu's item the cursor is on, and our settings' rows",
                                   OffOn, 0});
    g_linesRow = ModSettings::Add({"Sound", nullptr, "Read text aloud", "The computer's voice says the messages, notes and lines the game draws as they appear",
                                   OffOn, 0});
    g_speedRow = ModSettings::Add({"Sound", nullptr, "Speech speed", "How fast the voice speaks", Speeds, 1, nullptr, WriteSpeed});
}

void Say(const char* utf8)
{
    if (Menus())
    {
        Ps2::Speak(utf8, true);
    }
}

void Update()
{
    if (!Menus() && !Lines())
    {
        g_lastFocus.clear();
        g_previousCount = 0;
        return;
    }
    Pointer::Rect focus = {};
    const char* menu = nullptr;
    const bool hasFocus = Pointer::Focus(focus, menu);
    if (Menus())
    {
        const std::string line = hasFocus ? Within(focus) : std::string();
        if (!line.empty() && line != g_lastFocus)
        {
            Ps2::SpeakGameText(line.c_str(), true);
        }
        g_lastFocus = line;
    }
    if (Lines())
    {
        const TextMap::Drawn* drawn;
        const int count = TextMap::Last(drawn);
        std::array<std::string, 64> now;
        int nowCount = 0;
        for (int n = 0; n < count && nowCount < static_cast<int>(now.size()); n++)
        {
            const Pointer::Rect& r = drawn[n].place;
            if (!Sayable(drawn[n].bytes) || (hasFocus && focus.Contains((r.x0 + r.x1) / 2, (r.y0 + r.y1) / 2)))
            {
                continue;
            }
            now[nowCount++] = drawn[n].bytes;
        }
        for (int n = 0; n < nowCount; n++)
        {
            const std::string& line = now[n];
            const bool wasUp = std::find(g_previous.begin(), g_previous.begin() + g_previousCount, line) != g_previous.begin() + g_previousCount;
            if (!wasUp && !Said(line))
            {
                Ps2::SpeakGameText(line.c_str(), false);
                g_said[static_cast<size_t>(g_saidNext)] = line;
                g_saidNext = (g_saidNext + 1) % static_cast<int>(g_said.size());
            }
        }
        g_previous = now;
        g_previousCount = nowCount;
    }
}
}
