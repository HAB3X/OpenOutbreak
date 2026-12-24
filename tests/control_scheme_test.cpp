// The Controls tab's Control scheme row (src/classic_controls.cpp), without a game: Classic (PS2), Modern and Custom set the camera
// rows, are read back from them, and give the player's own rows back. Prints one line and returns nonzero on a failure.
#include "classic_controls.h"
#include "mod_settings.h"

#include "ps2/runtime.h"

#include "check.h"

// (the runtime's button prompts, stood in for: Classic sets them to PlayStation)
static int g_prompts = 0;
extern "C" int ps2_prompt_choice(void) { return g_prompts; }
extern "C" void ps2_set_prompt_choice(int choice) { g_prompts = choice; }

int main()
{
    // The rows the schemes set, as the game adds them (src/modern_camera_config.cpp, src/native_settings.cpp): their choices in the
    // same order, each starting where the game starts it
    static const char* const Types[] = {"Type A", "Type B", nullptr};
    static const char* const Views[] = {"Original", "Modern", "First person", nullptr};
    static const char* const Turns[] = {"Off", "Moving", "Always", nullptr};
    static const char* const OnOff[] = {"On", "Off", nullptr};
    static const char* const Crosshairs[] = {"Off", "Dot", "Cross", nullptr};
    static const char* const Rates[] = {"30 (original)", "60", nullptr};
    const int type = ModSettings::AddKept({"Controls", "Controller", "Controller type", "", Types, 0});
    const int view = ModSettings::Add({"Camera", nullptr, "View", "", Views, 0});
    const int turn = ModSettings::Add({"Camera", nullptr, "Turn her to the camera", "", Turns, 0});
    const int modernAim = ModSettings::Add({"Camera", nullptr, "Modern aim", "", OnOff, 0});
    const int freeAim = ModSettings::Add({"Camera", nullptr, "Free gun elevation", "", OnOff, 0});
    const int lockOn = ModSettings::Add({"Camera", nullptr, "Lock on enemy", "", OnOff, 0});
    const int crosshair = ModSettings::Add({"Camera", nullptr, "Crosshair", "", Crosshairs, 1});
    const int rate = ModSettings::Add({"Display", nullptr, "Frame rate", "", Rates, 0});
    ClassicControls::AddSettings();
    const int scheme = ModSettings::Find("Controls", "Control scheme");
    CHECK(scheme >= 0 && ModSettings::ChoiceCount(scheme) == 3);
    CHECK(ModSettings::ChoiceNamed(scheme, "Custom") == 0 && ModSettings::ChoiceNamed(scheme, "Classic (PS2)") == 1 &&
          ModSettings::ChoiceNamed(scheme, "Modern") == 2);
    // The scheme row has no value of its own: it is read from the rows through the functions the settings screen uses
    const std::vector<Ps2GameSetting> settings = ModSettings::Settings(nullptr, 0);
    const Ps2GameSetting& row = settings[static_cast<size_t>(scheme)];

    // A new install: the fixed cameras with this port's aiming rows: neither scheme, so Custom
    CHECK(row.get() == 0);

    // The player's own choices: 60 frames a second, lock-on off, the cross
    ModSettings::Put(rate, 1);
    ModSettings::Put(lockOn, 1);
    ModSettings::Put(crosshair, 2);
    CHECK(row.get() == 0);

    // Modern: the over-the-shoulder camera, she moves the way it looks, she aims where it looks. The rows Modern leaves alone (the
    // frame rate, lock-on) stay the player's
    row.set(2);
    CHECK(row.get() == 2);
    CHECK(ModSettings::Stored(view) == 1 && ModSettings::Stored(turn) == 1 && ModSettings::Stored(modernAim) == 0 &&
          ModSettings::Stored(freeAim) == 0 && ModSettings::Stored(crosshair) == 1);
    CHECK(ModSettings::Stored(rate) == 1 && ModSettings::Stored(lockOn) == 1 && g_prompts == 0);

    // Straight on to Classic: everything the PS2's, and PlayStation prompts
    row.set(1);
    CHECK(row.get() == 1 && g_prompts == 2);
    CHECK(ModSettings::Stored(view) == 0 && ModSettings::Stored(turn) == 0 && ModSettings::Stored(modernAim) == 1 &&
          ModSettings::Stored(freeAim) == 1 && ModSettings::Stored(lockOn) == 1 && ModSettings::Stored(crosshair) == 0 &&
          ModSettings::Stored(rate) == 0 && ModSettings::Stored(type) == 0);

    // Back to Custom: the player's own rows as they were before the first scheme, not Modern's (which came in between)
    row.set(0);
    CHECK(row.get() == 0 && g_prompts == 0);
    CHECK(ModSettings::Stored(view) == 0 && ModSettings::Stored(turn) == 0 && ModSettings::Stored(crosshair) == 2 &&
          ModSettings::Stored(rate) == 1 && ModSettings::Stored(lockOn) == 1 && ModSettings::Stored(modernAim) == 0);

    // Classic then Modern: the prompts go back, and the rows Modern leaves alone go back to the player's own
    row.set(1);
    row.set(2);
    CHECK(row.get() == 2 && g_prompts == 0 && ModSettings::Stored(rate) == 1 && ModSettings::Stored(view) == 1);
    row.set(0);
    CHECK(row.get() == 0 && ModSettings::Stored(view) == 0 && ModSettings::Stored(crosshair) == 2);

    // A row changed by hand while in a scheme: the scheme row reads Custom again
    row.set(2);
    ModSettings::Put(view, 2);
    CHECK(row.get() == 0);

    return Finish("control scheme");
}
