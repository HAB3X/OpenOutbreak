// The Shadow quality row (src/shadow_quality.h), without a game: it starts at Original, tells the renderer the player's choice each
// frame, and reads as Original while the Original gate (src/original.h) is on, the choice kept for after. Prints nothing and returns
// nonzero on a failure.
#include "mod_settings.h"
#include "original.h"
#include "shadow_quality.h"

#include "ps2/runtime.h"

#include <cstdio>
#include <cstring>
#include <vector>

// (the runtime's side, stood in for: what the renderer was last told)
static int g_told = -1;
extern "C" void ps2_set_sharp_shadows(int on) { g_told = on; }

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

int main()
{
    ShadowQuality::AddSettings();
    const int row = ModSettings::Find("Display", "Shadow quality");
    CHECK(row >= 0);
    if (row < 0)
    {
        return 1;
    }

    // The row: two choices, the game's own way first and chosen at the start; it sits under the Display tab's Quality heading
    const std::vector<Ps2GameSetting> settings = ModSettings::Settings(nullptr, 0);
    CHECK(settings.size() == 1 && std::strcmp(settings[0].group, "Quality") == 0);
    CHECK(ModSettings::ChoiceCount(row) == 2);
    CHECK(ModSettings::ChoiceNamed(row, "Original") == 0 && ModSettings::ChoiceNamed(row, "Sharp") == 1);
    CHECK(ModSettings::Initial(row) == 0);
    // (the settings screen's limits: a label of about 26 letters, a description of one line)
    CHECK(std::strlen(settings[0].name) <= 26 && std::strlen(settings[0].description) <= 60);

    ShadowQuality::Frame();
    CHECK(g_told == 0);
    ModSettings::Put(row, 1);
    ShadowQuality::Frame();
    CHECK(g_told == 1);

    // The Original gate: the renderer is told Original, the player's Sharp stays stored and counts again afterwards
    Mods::SetOriginal(true);
    ShadowQuality::Frame();
    CHECK(g_told == 0);
    CHECK(ModSettings::Stored(row) == 1);
    Mods::SetOriginal(false);
    ShadowQuality::Frame();
    CHECK(g_told == 1);

    return g_failures == 0 ? 0 : 1;
}
