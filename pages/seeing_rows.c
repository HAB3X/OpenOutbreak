// The rows of ACCESSIBILITY, and of the page behind "Picture...". What they set is in drawing/seeing.h.
#include <stddef.h>
#include <stdio.h>

#include "../drawing/seeing.h"
#include "../platform/port.h"
#include "../platform/settings.h"
#include "option_rows.h"

// A slider for a setting from one number to another
static int32_t step_of(SeeingSetting which, int32_t least, int32_t a_step) { return (seeing(which) - least + a_step / 2) / a_step; }
static void keep_step(const char *name, int32_t value, int32_t least, int32_t a_step) {
    char number[12];
    snprintf(number, sizeof number, "%d", (int)(least + value * a_step));
    settings_keep(name, number);
}

static const char *const OFF_ON[] = {"Off", "On", NULL}, *const OFF_ON_NAMED[] = {"off", "on", NULL};
static const char *const FILTERS_NAMED[] = {"off", "red-green-1", "red-green-2", "blue-yellow", NULL};
static const char *const FILTER_WORDS[] = {"Off", "Red-Green 1", "Red-Green 2", "Blue-Yellow", NULL};
static const char *const CONTRASTS_NAMED[] = {"off", "edge", "box", NULL}, *const CONTRAST_WORDS[] = {"Off", "Edge", "Box", NULL};
static const char *const SIZES[] = {"100", "115", "130", NULL}, *const SIZE_WORDS[] = {"100%", "115%", "130%", NULL};
static const char *const SUBTITLE_SIZES[] = {"normal", "large", "extra_large", NULL}, *const SUBTITLE_SIZE_WORDS[] = {"Normal", "Large", "Extra Large", NULL};
enum { STRENGTH_STEPS = 10, STRENGTH_STEP = 10 };
static int32_t get_strength(void) { return step_of(SEEING_FILTER_STRENGTH, 0, STRENGTH_STEP); }
static void set_strength(int32_t value) { keep_step("color_filter_strength", value, 0, STRENGTH_STEP); }

const OptionRow accessibility_rows[] = {
    {.name = "Color Filter", .values = FILTER_WORDS, .setting = "color_filter", .names = FILTERS_NAMED},
    {.name = "Filter Strength", .steps = STRENGTH_STEPS, .first = STRENGTH_STEPS, .get = get_strength, .set = set_strength},
    {.name = "Less Flashing", .values = OFF_ON, .setting = "less_flashing", .names = OFF_ON_NAMED},
    {.name = "Interface Size", .values = SIZE_WORDS, .setting = "interface_size", .names = SIZES},
    {.name = "High Contrast", .values = CONTRAST_WORDS, .setting = "high_contrast", .names = CONTRASTS_NAMED},
    {.name = "Subtitle Size", .values = SUBTITLE_SIZE_WORDS, .setting = "subtitle_size", .names = SUBTITLE_SIZES},
    {.name = "Subtitle Background", .values = OFF_ON, .setting = "subtitle_background", .names = OFF_ON_NAMED},
};
_Static_assert(COUNT(accessibility_rows) == ACCESSIBILITY_ROWS, "option_rows.h says how many there are");

// ---- Picture --------------------------------------------------------------------------------------------------------------------------------------------------

enum { PICTURE_STEPS = 20, SHARP_STEPS = 10 };
static int32_t get_contrast(void) { return step_of(SEEING_CONTRAST, 50, 5); }
static void set_contrast(int32_t value) { keep_step("contrast", value, 50, 5); }
static int32_t get_saturation(void) { return step_of(SEEING_SATURATION, 0, 10); }
static void set_saturation(int32_t value) { keep_step("saturation", value, 0, 10); }
static int32_t get_gamma(void) { return step_of(SEEING_GAMMA, 50, 5); }
static void set_gamma(int32_t value) { keep_step("gamma", value, 50, 5); }
static int32_t get_sharpening(void) { return step_of(SEEING_SHARPENING, 0, 10); }
static void set_sharpening(int32_t value) { keep_step("sharpening", value, 0, 10); }
static const char *const TELEVISIONS[] = {"off", "lines", "curved", NULL}, *const TELEVISION_WORDS[] = {"Off", "Lines", "Curved", NULL};

static const OptionRow picture[] = {
    {.name = "Brightness", .steps = BRIGHTNESS_STEPS, .first = BRIGHTNESS_STEPS / 2, .get = get_brightness, .set = set_brightness},
    {.name = "Contrast", .steps = PICTURE_STEPS, .first = PICTURE_STEPS / 2, .get = get_contrast, .set = set_contrast},
    {.name = "Saturation", .steps = PICTURE_STEPS, .first = PICTURE_STEPS / 2, .get = get_saturation, .set = set_saturation},
    {.name = "Gamma", .steps = PICTURE_STEPS, .first = PICTURE_STEPS / 2, .get = get_gamma, .set = set_gamma},
    {.name = "Sharpening", .steps = SHARP_STEPS, .get = get_sharpening, .set = set_sharpening},
    {.name = "Television", .values = TELEVISION_WORDS, .setting = "television", .names = TELEVISIONS},
};
const OptionCategory picture_options = {"PICTURE", "Reset Picture?", picture, COUNT(picture)};
