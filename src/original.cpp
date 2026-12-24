// The Original gate (original.h)
#include "original.h"

#include "mod_settings.h"

#include <atomic>
#include <cstdio>

namespace Mods
{
namespace
{
std::atomic<bool> g_original{false};
int g_row = -1;
const char* const OffOn[] = {"Off", "On", nullptr};
}

bool Original() { return g_original.load(); }

void SetOriginal(bool on)
{
    if (g_original.exchange(on) != on)
    {
        std::fprintf(stderr, "[original] the untouched game is %s\n", on ? "on for this scenario" : "off");
    }
}

void AddOriginalSetting()
{
    // (under the rule sets' heading: theirs are the next rows, src/rule_sets.cpp)
    g_row = ModSettings::AddKept({"Difficulty", "Rule sets", "Classic (PS2)",
                                  "On: this scenario plays as the PS2 game did. Your extras and the numbers below wait", OffOn, 0});
}

bool ClassicChosen() { return g_row >= 0 && ModSettings::Stored(g_row) != 0; }
}
