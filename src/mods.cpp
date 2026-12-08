// The community mods' installation (mods.h)
#include "mods.h"

#include "language.h"
#include "packs.h"
#include "hud.h"
#include "native_settings.h"
#include "first_person_aim.h"
#include "perf_counter.h"
#include "rules.h"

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
    return Language::Patch(settingsDir);
}

void Install(Ps2GameInfo& game, const ModernCamera::Layout& camera, const BiohazardControls::Layout& play,
             const Cheats::Layout& cheats)
{
    ModernCamera::Use(camera, play);
    ModernCamera::AddSettings();
    FirstPersonAim::AddSettings();
    Cheats::Use(cheats);
    Cheats::AddSettings();
    Packs::AddSettings();
    Rules::AddSettings();
    PerfCounter::AddSettings();
    Language::AddSettings();
    game.extraPatch = SettingsReady;

    static std::vector<Ps2GameSetting> settings;
    settings = ModSettings::Settings(game.settings, game.settingCount);
    game.settings = settings.data();
    game.settingCount = static_cast<int>(settings.size());

    g_gameMouseStick = game.mouseStick;
    game.mouseStick = MouseStick;

    // The camera's own controls in play: swap shoulder R3 (taken from her pad record while the camera drives:
    // src/modern_camera_game.h), recenter L3, the Alt view L3 and R3 at once
    static std::vector<Ps2GameControl> controls;
    controls.assign(game.controls, game.controls + game.controlCount);
    controls.push_back({"camera_shoulder", "Modern camera: swap shoulder", "r3", "Mouse Middle, X", ModeNamed(game, "Play")});
    controls.push_back({"camera_recenter", "Modern camera: recenter behind her", "l3", "C", ModeNamed(game, "Play")});
    controls.push_back({"camera_alt_view", "Modern camera: Alt view", "l3+r3", "V", ModeNamed(game, "Play")});
    // First person's look from the keyboard (short names: the Controls tab cuts a label at about 14 letters) (src/first_person_aim.h): held, it turns the view and the aim at the stick's speed
    controls.push_back({"look_left", "Look left", "port", "J", ModeNamed(game, "Play")});
    controls.push_back({"look_right", "Look right", "port", "L", ModeNamed(game, "Play")});
    controls.push_back({"look_up", "Look up", "port", "I", ModeNamed(game, "Play")});
    controls.push_back({"look_down", "Look down", "port", "K", ModeNamed(game, "Play")});
    game.controls = controls.data();
    game.controlCount = static_cast<int>(controls.size());
}

void FrameEnd(Ps2Cpu* c, Ps2Function original)
{
    NativeSettings::SelectFrame(c); // (drawn before the frame is closed)
    Hud::Frame(c);
    original(c);
    ModernCamera::Frame();
    Cheats::Frame();
}
}
