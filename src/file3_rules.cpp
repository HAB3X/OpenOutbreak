// File 3's "Game rules" settings tab: for each way the two games behave differently, which game's way is used. `Per scenario` is the default: a scenario
// of File 1 plays by File 1's way and one of File 2 by File 2's (the original). Each row is a real switch of something File 3 can do both ways; the
// differences File 3 cannot yet switch are not rows (docs/file3-architecture.md lists them and why).
#include "file3.h"

#include "mod_settings.h"

namespace File3
{
namespace
{
constexpr const char* Tab = "Game rules";
const char* const Choices[] = {"Per scenario", "File 1", "File 2", nullptr};
int g_enemyKinds = -1;
constexpr uint32_t StageWord = 0x3137BA;        // File 2's stage (the scenario's number) as a halfword

Source ByChoice(int row)
{
    const int choice = row >= 0 ? ModSettings::Choice(row) : 0;
    if (choice == 1)
    {
        return Source::File1;
    }
    if (choice == 2)
    {
        return Source::File2;
    }
    const Scenario* now = Find(rd16(StageWord));
    return now != nullptr ? now->source : Source::File2;
}
}

void AddRules()
{
    g_enemyKinds = ModSettings::Add({Tab, "Enemies", "Enemy kinds of File 1 only",
                                     "File 1's enemies File 2 has none of (the carried ones): File 1 runs their own AI, File 2 leaves them standing",
                                     Choices, 0});
}

bool CarriedEnemiesRun() { return ByChoice(g_enemyKinds) == Source::File1; }
}
