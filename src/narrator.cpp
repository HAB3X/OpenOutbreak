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
const char* const Speeds[] = {"50%", "75%", "100%", "125%", "150%", "200%", nullptr};
constexpr float SpeedRates[] = {0.5f, 0.75f, 1.0f, 1.25f, 1.5f, 2.0f};

void WriteSpeed(int v) { Ps2::SpeechSetRate(SpeedRates[std::clamp(v, 0, 5)]); }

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
// The lines (outside the menu's items) drawn lately and for how many blanks each has stood unchanged: a message the game types out
// letter by letter changes every blank, so it's said once it has stopped growing (StableBlanks), not piece by piece
constexpr int StableBlanks = 20;
struct Standing
{
    std::string line;
    int blanks = 0;
};
std::array<Standing, 64> g_standing;
int g_standingCount = 0;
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
    g_speedRow = ModSettings::Add({"Sound", nullptr, "Speech speed", "How fast the voice speaks, as a share of its normal pace", Speeds, 2, nullptr, WriteSpeed});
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
        g_standingCount = 0;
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
        std::array<Standing, 64> now;
        int nowCount = 0;
        for (int n = 0; n < count && nowCount < static_cast<int>(now.size()); n++)
        {
            const Pointer::Rect& r = drawn[n].place;
            if (!Sayable(drawn[n].bytes) || (hasFocus && focus.Contains((r.x0 + r.x1) / 2, (r.y0 + r.y1) / 2)))
            {
                continue;
            }
            Standing& s = now[static_cast<size_t>(nowCount++)];
            s.line = drawn[n].bytes;
            // As many blanks as it has stood unchanged (one more than at the last blank when it was drawn then)
            for (int k = 0; k < g_standingCount; k++)
            {
                if (g_standing[static_cast<size_t>(k)].line == s.line)
                {
                    s.blanks = g_standing[static_cast<size_t>(k)].blanks + 1;
                    break;
                }
            }
            if (s.blanks == StableBlanks && !Said(s.line))
            {
                Ps2::SpeakGameText(s.line.c_str(), false);
                g_said[static_cast<size_t>(g_saidNext)] = s.line;
                g_saidNext = (g_saidNext + 1) % static_cast<int>(g_said.size());
            }
        }
        // A line that has left the screen can be said again when it comes back
        for (std::string& said : g_said)
        {
            if (!said.empty() && std::none_of(now.begin(), now.begin() + nowCount, [&](const Standing& s) { return s.line == said; }))
            {
                said.clear();
            }
        }
        g_standing = now;
        g_standingCount = nowCount;
    }
}
}
