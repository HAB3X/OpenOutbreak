// The Original gate (src/original.h), without a game: while it is on every row reads as the PS2 game's own value and the player's
// choices stay stored; a kept row is left alone; the scenario rules give the game's numbers; the Classic control table says what the
// camera rows read as. Prints one line and returns nonzero on a failure.
#include "classic_controls.h"
#include "mod_settings.h"
#include "original.h"
#include "rules.h"

#include "ps2/runtime.h"

#include <cmath>
#include <cstdio>

// (the game's side, stood in for: the prompts' style the Classic control scheme sets, and a new scenario's reset in src/rules_hooks.cpp)
static int g_prompts = 0;
extern "C" int ps2_prompt_choice(void) { return g_prompts; }
extern "C" void ps2_set_prompt_choice(int choice) { g_prompts = choice; }
namespace Rules
{
void NewScenario() {}
}

static int g_failures = 0;
#define CHECK(condition)                                                          \
    do                                                                            \
    {                                                                             \
        if (!(condition))                                                         \
        {                                                                         \
            std::fprintf(stderr, "FAILED line %d: %s\n", __LINE__, #condition);   \
            g_failures++;                                                         \
        }                                                                         \
    } while (0)

static bool Near(float a, float b) { return std::fabs(a - b) < 0.001f; }

int main()
{
    static const char* const OffOn[] = {"Off", "On", nullptr};
    static const char* const OnOff[] = {"On", "Off", nullptr};
    static const char* const Views[] = {"Original", "Modern", "First person", nullptr};
    static const char* const Turns[] = {"Off", "Moving", "Always", nullptr};
    static const char* const Dots[] = {"Off", "Dot", "Cross", nullptr};
    static const char* const Rates[] = {"30 (original)", "60", nullptr};
    static const char* const Types[] = {"Type A", "Type B", nullptr};

    // The rows the Classic control scheme names (src/classic_controls.cpp), as the game adds them: some start at this port's choice
    ModSettings::AddKept({"Controls", "Controller", "Controller type", "", Types, 0});
    const int view = ModSettings::Add({"Camera", "View", "View", "", Views, 0});
    ModSettings::Add({"Camera", nullptr, "Turn her to the camera", "", Turns, 1});
    const int modernAim = ModSettings::Add({"Camera", nullptr, "Modern aim", "", OnOff, 0});
    ModSettings::Add({"Camera", nullptr, "Free gun elevation", "", OnOff, 0});
    ModSettings::Add({"Camera", nullptr, "Lock on enemy", "", OnOff, 0});
    const int crosshair = ModSettings::Add({"Camera", nullptr, "Crosshair", "", Dots, 1});
    const int frameRate = ModSettings::Add({"Display", "Display", "Frame rate", "", Rates, 0});
    const int feature = ModSettings::Add({"Comfort", nullptr, "A feature", "", OffOn, 0});
    const int kept = ModSettings::AddKept({"Display", nullptr, "Something a PC needs", "", OffOn, 0});
    Mods::AddOriginalSetting();
    const int classic = ModSettings::Find("Difficulty", "Classic (PS2)");
    Rules::AddSettings();
    Rules::UseSinglePlay([] { return true; });
    ClassicControls::AddSettings();
    const int virus = ModSettings::Find("Difficulty", "Virus gauge rise over time");
    CHECK(classic >= 0 && virus >= 0);

    // The player's own choices: every extra on, the Custom level with the virus at x2
    ModSettings::Put(view, 1);
    ModSettings::Put(crosshair, 2);
    ModSettings::Put(frameRate, 1);
    ModSettings::Put(feature, 1);
    ModSettings::Put(kept, 1);
    ModSettings::Put(virus, 4);
    Rules::SetCustomActive(true);

    // The gate off: everything is the player's
    CHECK(!Mods::Original() && !Mods::ClassicChosen());
    CHECK(ModSettings::Choice(view) == 1 && ModSettings::Choice(feature) == 1 && ModSettings::Choice(frameRate) == 1);
    CHECK(ModSettings::Choice(modernAim) == 0 && ModSettings::Choice(crosshair) == 2);
    CHECK(Near(Rules::VirusRate(), 2.0f));

    // The Classic (PS2) row chosen and the scenario started: every row reads as the PS2 game's
    ModSettings::Put(classic, 1);
    CHECK(Mods::ClassicChosen() && !Mods::Original()); // (the row alone changes nothing: the scenario's start sets the gate)
    Mods::SetOriginal(Mods::ClassicChosen());
    CHECK(Mods::Original());
    CHECK(ModSettings::Choice(view) == 0 && ModSettings::Choice(feature) == 0 && ModSettings::Choice(frameRate) == 0);
    // (rows that start at this port's choice read as the Classic table's: Off, which is not where they start)
    CHECK(ModSettings::Choice(modernAim) == 1 && ModSettings::Choice(crosshair) == 0);
    CHECK(ModSettings::Choice(ModSettings::Find("Camera", "Turn her to the camera")) == 0);
    CHECK(Near(Rules::VirusRate(), 1.0f) && Near(Rules::DamageTaken(), 1.0f) && Near(Rules::EnemyHealth(), 1.0f));
    CHECK(Rules::ItemShuffle() == 0 && !Rules::RandomAmmo());
    // What a PC needs is left alone, and so is what the player chose: the screens and the saved file still hold it
    CHECK(ModSettings::Choice(kept) == 1);
    CHECK(ModSettings::Stored(view) == 1 && ModSettings::Stored(feature) == 1 && ModSettings::Stored(virus) == 4);
    CHECK(Rules::Snapshot()[0] == 4 && Rules::LocalChoices().virus == 4);
    const std::vector<Ps2GameSetting> settings = ModSettings::Settings(nullptr, 0);
    CHECK(settings[static_cast<size_t>(feature)].get() == 1 && settings[static_cast<size_t>(view)].get() == 1);

    // A held row does nothing now, so it is off its page; a kept row and the Classic row stay
    CHECK(settings[static_cast<size_t>(feature)].visible() == 0 && settings[static_cast<size_t>(view)].visible() == 0);
    CHECK(settings[static_cast<size_t>(kept)].visible() != 0 && settings[static_cast<size_t>(classic)].visible() != 0);

    // Back at the menus: the player's choices again, untouched
    Mods::SetOriginal(false);
    CHECK(ModSettings::Choice(view) == 1 && ModSettings::Choice(feature) == 1 && ModSettings::Choice(crosshair) == 2);
    CHECK(Near(Rules::VirusRate(), 2.0f));
    CHECK(settings[static_cast<size_t>(feature)].visible() != 0 && settings[static_cast<size_t>(view)].visible() != 0);

    // A character this port added is picked (none in this release: Leon comes with OO_LEON): the Classic (PS2) row is off its page and a start cannot set the gate, though the
    // row still holds On from the scenario before. Another character picked: the row is back as the player left it
    static bool oursPicked = false;
    Mods::ClassicNotOfferedWith([] { return oursPicked; });
    CHECK(ModSettings::Stored(classic) == 1 && Mods::ClassicChosen());
    oursPicked = true;
    CHECK(settings[static_cast<size_t>(classic)].visible() == 0);
    CHECK(!Mods::ClassicChosen());
    Mods::SetOriginal(Mods::ClassicChosen()); // (what the rules page's START does)
    CHECK(!Mods::Original());
    CHECK(ModSettings::Stored(classic) == 1); // (the player's choice is not thrown away)
    oursPicked = false;
    CHECK(settings[static_cast<size_t>(classic)].visible() != 0 && Mods::ClassicChosen());

    std::printf("original gate: %s\n", g_failures == 0 ? "passed" : "FAILED");
    return g_failures == 0 ? 0 : 1;
}
