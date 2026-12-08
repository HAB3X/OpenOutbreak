// The community mods' installation (mods.h)
#include "mods.h"

#include "language.h"
#include "packs.h"
#include "controller.h"
#include "hints.h"
#include "hud.h"
#include "native_settings.h"
#include "perf_counter.h"
#include "report.h"
#include "rules.h"
#include "rule_sets.h"
#include "classic_controls.h"
#include "run_timer.h"
#include "saves.h"
#include "stats.h"
#include "whats_new.h"

#include "mod_settings.h"
#include "modern_camera.h"
#include "modern_camera_config.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace Mods
{
namespace
{
int (*g_gameMouseStick)(uint32_t) = nullptr;

int MouseStick(uint32_t pressed) { return ModernCamera::MouseStick(pressed, g_gameMouseStick); }

// The index of the game's controls' mode named `name` (fails loudly: the controls' modes are this program's own)
int ModeNamed(const Ps2GameInfo& game, const char* name)
{
    for (int i = 0; i < game.modeCount; i++)
    {
        if (std::strcmp(game.modes[i], name) == 0)
        {
            return i;
        }
    }
    std::fprintf(stderr, "mods: the controls have no mode \"%s\"\n", name);
    std::abort();
}
}

// The settings folder is known, as the game starts: the content packs read, then the language's patch
static const char* SettingsReady(const char* settingsDir)
{
    Packs::Prepare(settingsDir);
    RuleSets::Load(settingsDir);
    return Language::Patch(settingsDir);
}

void Install(Ps2GameInfo& game, const ModernCamera::Layout& camera, const BiohazardControls::Layout& play,
             const Cheats::Layout& cheats)
{
    ModernCamera::Use(camera, play);
    ModernCamera::AddSettings();
    Cheats::Use(cheats);
    Cheats::AddSettings();
    Packs::AddSettings();
    RuleSets::AddSettings(); // (its row is first on the Difficulty page)
    Rules::AddSettings();
    ClassicControls::AddSettings();
    PerfCounter::AddSettings();
    Saves::AddSettings();
    WhatsNew::AddSettings();
    Stats::AddSettings();
    Hints::AddSettings();
    Report::AddSettings();
    Controller::AddSettings();
    RunTimer::AddSettings();
    Language::AddSettings();
    game.extraPatch = SettingsReady;

    static std::vector<Ps2GameAction> actions;
    actions.assign(game.actions, game.actions + game.actionCount);
    Saves::AddActions(actions);
    Report::AddActions(actions);
    game.actions = actions.data();
    game.actionCount = static_cast<int>(actions.size());

    static std::vector<Ps2GameSetting> settings;
    settings = ModSettings::Settings(game.settings, game.settingCount);
    game.settings = settings.data();
    game.settingCount = static_cast<int>(settings.size());

    // A line of text asked for on the Difficulty screen (a rule set's name) is typed on the keyboard
    static int (*gameTyping)(void) = game.typing;
    game.typing = [] { return (gameTyping != nullptr && gameTyping() != 0) || NativeSettings::Typing() ? 1 : 0; };

    g_gameMouseStick = game.mouseStick;
    game.mouseStick = MouseStick;

    // The camera's own controls in play: swap shoulder R3 (taken from her pad record while the camera drives:
    // src/modern_camera_game.h), recenter L3, the Alt view L3 and R3 at once
    static std::vector<Ps2GameControl> controls;
    controls.assign(game.controls, game.controls + game.controlCount);
    controls.push_back({"camera_shoulder", "Swap shoulder", "r3", "Mouse Middle, X", ModeNamed(game, "Play")});
    controls.push_back({"camera_recenter", "Recenter camera", "l3", "C", ModeNamed(game, "Play")});
    controls.push_back({"camera_alt_view", "Alt camera view", "l3+r3", "V", ModeNamed(game, "Play")});
    game.controls = controls.data();
    game.controlCount = static_cast<int>(controls.size());
}

void FrameEnd(Ps2Cpu* c, Ps2Function original)
{
    NativeSettings::SelectFrame(c); // (drawn before the frame is closed)
    Hud::Frame(c);
    Controller::Frame();
    Stats::Frame();
    original(c);
    ModernCamera::Frame();
    Cheats::Frame();
}
}
