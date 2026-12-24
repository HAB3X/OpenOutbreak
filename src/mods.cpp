// The community mods' installation (mods.h)
#include "mods.h"
#include "sixty_fps.h"

#include "comfort.h"
#include "extra_characters.h"
#include "language.h"
#include "inventory_size.h"
#include "packs.h"
#include "pc_input.h"
#include "controller.h"
#include "hints.h"
#include "partner_ai_options.h"
#include "hud.h"
#include "converted_movies.h"
#include "jukebox.h"
#include "sound_mix.h"
#include "network.h"
#include "online_preview.h"
#include "online_session.h"
#include "original.h"
#include "native_settings.h"
#include "first_person_aim.h"
#include "perf_counter.h"
#include "photo.h"
#include "shadow_quality.h"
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

// Which stick the mouse moves now. Photo mode's free camera first, then the Modern camera's look; then, when she aims at the pointer
// (src/pc_input.h), the mouse is left free so the pointer can be aimed with; otherwise the game's own choice (the aiming stick while
// the weapon is ready)
int MouseStick(uint32_t pressed)
{
    // Photo mode's free camera is turned by the mouse: the pointer is captured and its motion is photo mode's to take
    if (Photo::Active())
    {
        return PS2_MOUSE_LOOK;
    }
    const int camera = ModernCamera::MouseStick(pressed, nullptr);
    if (camera != 0)
    {
        return camera;
    }
    if (PcInput::AimsAtPointer())
    {
        return 0;
    }
    return g_gameMouseStick != nullptr ? g_gameMouseStick(pressed) : 0;
}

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
    Online::UseFolder(settingsDir);
    Packs::Prepare(settingsDir);
    Jukebox::Prepare(settingsDir);
    ConvertedMovies::Prepare();
    Comfort::SettingsFolder(settingsDir);
    RuleSets::Load(settingsDir);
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
    ExtraCharacters::AddSettings(cheats.name);
    Packs::AddSettings();
    AddOriginalSetting(); // (first on the Difficulty page, then the rule sets' rows)
    RuleSets::AddSettings();
    Rules::AddSettings();
    ClassicControls::AddSettings();
    Online::AddPreviewSetting();
    Network::AddReconnectSetting();
    PerfCounter::AddSettings();
    ShadowQuality::AddSettings();
    Saves::Use(cheats.name);
    Saves::AddSettings();
    WhatsNew::AddSettings();
    Stats::AddSettings();
    Hints::AddSettings();
    Report::AddSettings();
    Controller::AddSettings();
    PcInput::AddSettings();
    RunTimer::AddSettings();
    Jukebox::AddSettings();
    Comfort::AddSettings();
    Photo::AddSettings(); // (right after the Comfort tab's rows: its button then sits under its row, one heading for both)
    Language::AddSettings();
    PartnerAi::AddSettings(); // (after the scenario rules' own rows on the Difficulty tab)
    Inventory::AddSettings();
    game.extraPatch = SettingsReady;

    static std::vector<Ps2GameAction> actions;
    actions.assign(game.actions, game.actions + game.actionCount);
    Saves::AddActions(actions);
    Report::AddActions(actions);
    Photo::AddActions(actions);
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
    // (B, not X: X is the comfort quick turn's key; a bindings.txt still on the old pair takes the new one)
    controls.push_back({"camera_shoulder", "Swap shoulder", "r3", "Mouse Middle, B", ModeNamed(game, "Play"), 0, "Mouse Middle, X"});
    controls.push_back({"camera_recenter", "Recenter camera", "l3", "C", ModeNamed(game, "Play")});
    controls.push_back({"camera_alt_view", "Alt camera view", "l3+r3", "V", ModeNamed(game, "Play")});
    // First person's look from the keyboard (short names: the Controls tab cuts a label at about 14 letters) (src/first_person_aim.h): held, it turns the view and the aim at the stick's speed
    controls.push_back({"look_left", "Look left", "port", "J", ModeNamed(game, "Play")});
    controls.push_back({"look_right", "Look right", "port", "L", ModeNamed(game, "Play")});
    controls.push_back({"look_up", "Look up", "port", "I", ModeNamed(game, "Play")});
    controls.push_back({"look_down", "Look down", "port", "K", ModeNamed(game, "Play")});
    // The ready mark in the game's own waiting room (src/online_room_panel.cpp)
    controls.push_back({"online_ready", "Ready mark (online)", "port", "G", ModeNamed(game, "Menus")});
    Comfort::AddControls(controls, ModeNamed(game, "Play"));
    PcInput::AddControls(controls, ModeNamed(game, "Play"));
    game.controls = controls.data();
    game.controlCount = static_cast<int>(controls.size());
}

void FrameEnd(Ps2Cpu* c, Ps2Function original)
{
    NativeSettings::SelectFrame(c); // (drawn before the frame is closed)
    // The 2D of this picture (drawn as the frame closes) is the HUD in play, for the Display tab's HUD placement
    ps2_set_hud_zone(SixtyFps::PlayShown() ? 1 : 0);
    ShadowQuality::Frame();
    Hud::Frame(c);
    Controller::Frame();
    Stats::Frame();
    Saves::Frame();
    Jukebox::Frame(c);
    SoundMix::Frame();
    original(c);
    Photo::Frame(c); // (before the camera's frame: it takes the mouse's motion and gives the camera its pose)
    ModernCamera::Frame(c);
    Cheats::Frame();
    Comfort::Frame();
    PcInput::Frame(c);
    ExtraCharacters::Frame();
}
}
