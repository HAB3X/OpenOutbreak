// The Display tab's Look row (ps2-native-runtime/runtime/src/ui/look.h), without a game or a window: what each look sets, that Cleaned
// is the defaults untouched, that the rows read back as the look that set them, and that one row changed afterwards reads as Custom.
// Prints one line and returns nonzero on a failure.
#include "ui/look.h"

#include <cstdio>

using namespace Ps2::Ui;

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
    // The defaults of the Outbreak games on a Mac's graphics card: four times the PS2's resolution, nothing smoothed, brightness
    // 100% (5) and gamma 1.0 (4)
    const LookRows defaults = {0, 4, 0, 0, 0, 5, 4};

    // Original (PS2): the console's own resolution with nothing smoothed
    const LookRows original = LookPreset(LookOriginal, defaults);
    CHECK(original.autoScale == 0 && original.scale == 1);
    CHECK(original.antiAliasing == 0 && original.filtering == 0 && original.textureUpscale == 0);

    // Cleaned: exactly the defaults, so a player who never touches the row sees no change from before the row existed
    const LookRows cleaned = LookPreset(LookCleaned, defaults);
    CHECK(cleaned.autoScale == defaults.autoScale && cleaned.scale == defaults.scale);
    CHECK(cleaned.antiAliasing == defaults.antiAliasing && cleaned.filtering == defaults.filtering);
    CHECK(cleaned.textureUpscale == defaults.textureUpscale);
    CHECK(LookOf(defaults, defaults) == LookCleaned);

    // Modern: the default resolution with SMAA (4), trilinear filtering (2) and textures two times larger (1)
    const LookRows modern = LookPreset(LookModern, defaults);
    CHECK(modern.scale == defaults.scale && modern.antiAliasing == 4 && modern.filtering == 2 && modern.textureUpscale == 1);

    // No look changes how light the picture is
    for (int look = LookOriginal; look <= LookModern; look++)
    {
        CHECK(LookPreset(look, defaults).brightness == defaults.brightness && LookPreset(look, defaults).gamma == defaults.gamma);
    }

    // The rows a look set read back as that look
    for (int look = LookOriginal; look <= LookModern; look++)
    {
        CHECK(LookOf(LookPreset(look, defaults), defaults) == look);
    }

    // One row changed after a look was chosen: Custom, whichever row it was
    LookRows changed = modern;
    changed.antiAliasing = 1; // FXAA in place of SMAA
    CHECK(LookOf(changed, defaults) == LookCustom);
    changed = original;
    changed.scale = 2;
    CHECK(LookOf(changed, defaults) == LookCustom);
    changed = cleaned;
    changed.brightness = 7;
    CHECK(LookOf(changed, defaults) == LookCustom);
    changed = cleaned;
    changed.gamma = 6;
    CHECK(LookOf(changed, defaults) == LookCustom);
    changed = cleaned;
    changed.textureUpscale = 2;
    CHECK(LookOf(changed, defaults) == LookCustom);
    changed = cleaned;
    changed.filtering = 1;
    CHECK(LookOf(changed, defaults) == LookCustom);

    // The resolution following the window is no look's (Auto is the player's own choice), and the scale it happens to read is not compared
    changed = cleaned;
    changed.autoScale = 1;
    CHECK(LookOf(changed, defaults) == LookCustom);

    // A game whose default resolution is already the PS2's: Original and Cleaned are the same rows, and the row reads the first
    const LookRows plain = {0, 1, 0, 0, 0, 5, 4};
    CHECK(LookOf(plain, plain) == LookOriginal);

    std::printf("look row: %s\n", g_failures == 0 ? "passed" : "FAILED");
    return g_failures == 0 ? 0 : 1;
}
