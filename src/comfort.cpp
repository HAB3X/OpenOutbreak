// The comfort options' installation (comfort.h)
#include "comfort.h"

#include "comfort_features.h"
#include "ps2/recomp.h"

namespace Comfort
{
// File 1's: the addresses are the decompilation's (GameState D_0048BF60, the pause word D_0023BBAC, the select's work D_003065FC)
// checked in the running game
const Layout File1 = {.gameState = 0x48bf60,
                      .paused = 0x23bbac,
                      .selectPointer = 0x3065fc,
                      .selectScreen = 4,
                      .titleState = 0x23be34,
                      .selectOverlay = "PROG/DEMO.BIN",
                      .selectStep = 5,
                      .selectFiles = 0x25c,
                      .selectFile = 0xb8,
                      .selectCurrent = 0x260,
                      .titleCharacter = 0xc,
                      .save = 0x301d60,
                      .playMode = 0x3065c2,
                      .characters = &Cheats::File1};

// File 2's: its shared symbol list puts GameState at 0x4912A0 and the pause word at 0x24ADBC; its select's work and the title's
// are where src/menus_select.cpp finds them
const Layout File2 = {.gameState = 0x4912a0,
                      .paused = 0x24adbc,
                      .selectPointer = 0x24b080,
                      .selectScreen = 8,
                      .titleState = 0x24b070,
                      .selectOverlay = "BIN/1.DAT",
                      .selectStep = 0,
                      .selectFiles = 0,
                      .selectFile = 0,
                      .selectCurrent = 0,
                      .titleCharacter = 0,
                      .save = 0x311d30,
                      .playMode = 0x3137d2,
                      .characters = &Cheats::File2};

namespace
{
const Layout* g_layout = nullptr;
}

void Use(const Layout& layout) { g_layout = &layout; }

const Layout& Game() { return *g_layout; }

bool SinglePlay() { return g_layout != nullptr && rd8(g_layout->playMode) == 0; }

// The rows in the Comfort tab's order: the groups Seeing things, Controls, Saving time and Unlocks
void AddSettings()
{
    ReadoutAddSettings();
    QuickTurnAddSettings();
    PauseAddSettings();
    SkipAddSettings();
    RememberAddSettings();
    UnlockAddSettings();
}

void AddControls(std::vector<Ps2GameControl>& controls, int playMode) { QuickTurnControls(controls, playMode); }

void SettingsFolder(const char* folder) { RememberFolder(folder != nullptr ? folder : ""); }

void Frame()
{
    PauseFrame();
    SkipFrame();
    RememberFrame();
    UnlockFrame();
    QuickTurnFrame();
}
}
