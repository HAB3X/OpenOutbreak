// What's new (whats_new.h)
#include "whats_new.h"

#include "mod_settings.h"

namespace WhatsNew
{
namespace
{
const char* const New[] = {"New", nullptr};
int Zero() { return 0; }
void Ignore(int) {}

struct Entry
{
    const char* name;
    const char* what;
};
// The changes of this version, newest first (kept short: the Help tab is not a changelog; the release notes are)
const Entry Entries[] = {
    {"Difficulty box", "Hard and Very Hard from the start; Custom opens four numbers (virus, bites, damage, timers)"},
    {"Saves tab", "Save profiles, a backup now, put back the newest, bring in a PCSX2 card"},
    {"Help tab", "Statistics, a problem report, first-time hints and this list"},
    {"Run timer", "The scenario's own time in a corner (Game settings: Tools)"},
    {"Light bar", "A DualSense or DualShock 4 shows your health (Controls: Controller)"},
    {"Clearer settings", "Long key names and control labels now fit their cells on the Controls tab"},
};
}

void AddSettings()
{
    bool first = true;
    for (const Entry& e : Entries)
    {
        ModSettings::Add({"Help", first ? "What's new" : nullptr, e.name, e.what, New, 0, Zero, Ignore});
        first = false;
    }
}
}
