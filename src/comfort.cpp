// The comfort options' installation (comfort.h)
#include "comfort.h"

#include "comfort_features.h"
#include "hud.h"
#include "mod_settings.h"
#include "ps2/recomp.h"

namespace Comfort
{
// File 1's: the addresses are the decompilation's (GameState D_0048BF60, the pause word D_0023BBAC, the select's work D_003065FC)
// checked in the running game
const Layout File1 = {.gameState = 0x48bf60,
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
                      .cameraEye = 0x306338,
                      .cameraTarget = 0x306344,
                      .cameraFov = 0x306380,
                      .subtitles = 0x7209b0,
                      .playMode = 0x3065c2,
                      .characters = &Cheats::File1,
                      .fileServer = 0x129d60};

// File 2's: its shared symbol list puts GameState at 0x4912A0; its select's work and the title's
// are where src/menus_select.cpp finds them
const Layout File2 = {.gameState = 0x4912a0,
                      .selectPointer = 0x24b080,
                      .selectScreen = 8,
                      .titleState = 0x24b070,
                      .selectOverlay = "BIN/1.DAT",
                      .selectStep = 9,
                      .selectFiles = 0x260,
                      .selectFile = 0xbc,
                      .selectCurrent = 0x264,
                      .titleCharacter = 0xc,
                      .save = 0, // (File 2's save block is at 0x311D30 by the shared symbols; its fields are laid out otherwise, not yet checked)
                      .cameraEye = 0x313548,
                      .cameraTarget = 0x313554,
                      .cameraFov = 0x313590,
                      .subtitles = 0x767020,
                      .playMode = 0x3137d2,
                      .characters = &Cheats::File2,
                      .fileServer = 0x129ce0};

namespace
{
const Layout* g_layout = nullptr;
}

void Use(const Layout& layout) { g_layout = &layout; }

const Layout& Game() { return *g_layout; }

bool SinglePlay() { return g_layout != nullptr && rd8(g_layout->playMode) == 0; }

// The rows in the Comfort tab's order: the groups Seeing things, Controls and Saving time
namespace
{
int g_advanced = -1;
}

bool AdvancedShown() { return ModSettings::Shown(g_advanced); }

void AddSettings()
{
    // Seeing things
    ReadoutAddSettings();
    EnemiesAddSettings();
    AimAddSettings();
    SubtitleAddSettings();
    Hud::AddSettings(); // (Interface size and High contrast text: the subtitles follow them too)
    // Controls (each a key as well, in the Controls tab)
    QuickTurnAddSettings();
    PartnersAddSettings();
    BindingsAddSettings();
    g_advanced = ModSettings::AddFold("Comfort", "Controls", "Advanced controls", "Recording, screenshot, fast-forward");
    RecordingAddSettings();
    ScreenshotAddSettings();
    FastAddSettings();
    // Saving time
    PauseAddSettings();
    DoorAddSettings();
    FadesAddSettings();
    LoadingAddSettings();
    RoomsAddSettings();
    SkipAddSettings();
    RememberAddSettings();
    UnlockAddSettings();
}

void AddControls(std::vector<Ps2GameControl>& controls, int playMode)
{
    QuickTurnControls(controls, playMode);
    PartnersControls(controls, playMode);
    BindingsControls(controls, playMode);
    ScreenshotControls(controls, playMode);
    RecordingControls(controls, playMode);
    FastControls(controls, playMode);
}

void SettingsFolder(const char* folder) { RememberFolder(folder != nullptr ? folder : ""); }

void Vblank() { SkipTick(); }

void Frame()
{
    RememberFrame();
    UnlockFrame();
    QuickTurnFrame();
    PartnersFrame();
    ScreenshotFrame();
    RecordingFrame();
    FastFrame();
    RoomsFrame();
}
}
