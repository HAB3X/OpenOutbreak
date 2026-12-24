// Faster loading (the owner's item 13). The port reads the disc image at once: a read costs no seek and no drive speed. What is left
// of the PS2's disc timing is in the game's own file library (CRI's ADXF): a read is started, and the library's file server moves it on
// once each vertical blank, while the game's loaders wait in a loop asking for the read's state (the decompilation's
// engine/files_and_disc/archive_files.c: `while (ADXF_GetStat(file) != 3)`). So every file costs a few sixtieths of a second however
// small it is, and a megabyte more for each further blank.
// With this on, a loader that asks and finds the read still going runs the file server there and then, as CRI's own build without a
// vertical-blank thread does (ADXT_ExecFsSvr guards itself against being entered twice), so the read ends in the same call.
#include "comfort.h"
#include "comfort_features.h"

#include "mod_settings.h"

namespace Comfort
{
namespace
{
int g_row = -1;
const char* const OffOn[] = {"Off", "On", nullptr};
// ADXF's states: a read going on (ADXF_STAT_READING)
constexpr int32_t Reading = 2;
// The file server's runs for one ask at most: a megabyte is read in each, and a read whose end needs something else (the library's
// thread in the middle of its own run) is left to the next ask
constexpr int MostRuns = 64;
}

void LoadingAddSettings()
{
    g_row = ModSettings::Add({"Comfort", "Saving time", "Fast loading", "Files load without the PS2 disc's waits", OffOn, 0});
}

void ReadStatus(Ps2Cpu* c, Ps2Function original)
{
    const auto file = c->r[4];
    original(c);
    if (g_row < 0 || ModSettings::Choice(g_row) == 0 || Game().fileServer == 0)
    {
        return;
    }
    for (int run = 0; run < MostRuns && c->r[2].sd[0] == Reading; run++)
    {
        const Ps2Cpu asked = *c;
        ps2_call(c, Game().fileServer);
        *c = asked;
        c->r[4] = file;
        original(c);
    }
}
}
