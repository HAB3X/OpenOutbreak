#include "view_settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <strings.h>

#include "player.h"
#include "port.h"
#include "settings.h"

// Lengths are the game's, a centimetre each; the angle is from top to bottom of the picture, in degrees.
static const char *const KINDS[] = {"original", "third_person", "first_person", NULL}, *const MARKS[] = {"off", "cross", "dot", NULL},
                         *const SIDES[] = {"right", "left", "middle", NULL};
static struct { const char *name, *values; const char *const *words; ViewRange range; int32_t now; } all[VIEW_SETTINGS] = {
    [VIEW_KIND] = {"camera", "original, third_person or first_person", KINDS, {0, 2, 0}, 0},
    [VIEW_ANGLE] = {"camera_field_of_view", "40 to 80", NULL, {40, 80, 60}, 60},
    [VIEW_DISTANCE] = {"camera_distance", "80 to 280", NULL, {80, 280, 180}, 180},
    [VIEW_HEIGHT] = {"camera_height", "120 to 200", NULL, {120, 200, 160}, 160},
    [VIEW_SHOULDER] = {"camera_shoulder", "right, left or middle", SIDES, {0, 2, 0}, 0},
    [VIEW_CROSSHAIR] = {"camera_crosshair", "off, cross or dot", MARKS, {0, 2, 1}, 1},
};

int32_t view_setting_number(ViewSetting which) { return all[which].now; }
ViewRange view_setting_range(ViewSetting which) { return all[which].range; }
const char *view_setting_name(ViewSetting which) { return all[which].name; }

int32_t GAME_CALL g_view_setting(int32_t which) { return which == VIEW_KIND && (player_plays_original() || player_is_at_ps2_server()) ? VIEW_ORIGINAL : all[which].now; }

static int named(const char *name) {
    int i = 0;
    while (i < VIEW_SETTINGS && strcasecmp(all[i].name, name) != 0)
        i++;
    return i;
}

const char *view_setting_values(const char *name) { return named(name) < VIEW_SETTINGS ? all[named(name)].values : NULL; }

const char *view_setting_now(const char *name) {
    static char number[12];
    int i = named(name);
    if (i == VIEW_SETTINGS)
        return NULL;
    snprintf(number, sizeof number, "%d", (int)all[i].now);
    return all[i].words ? all[i].words[all[i].now] : number;
}

bool view_setting_set(const char *name, const char *value) {
    int i = named(name);
    if (i == VIEW_SETTINGS)
        return false;
    char *end;
    long number = strtol(value, &end, 10);
    bool is_number = end != value && !*end;
    for (int32_t word = 0; all[i].words && all[i].words[word]; word++)
        if (strcasecmp(all[i].words[word], value) == 0) {
            number = word;
            is_number = true;
        }
    if (!is_number || number < all[i].range.least || number > all[i].range.most)
        return false;
    all[i].now = (int32_t)number;
    return true;
}

void view_setting_keep(ViewSetting which, int32_t value) {
    char number[12];
    snprintf(number, sizeof number, "%d", (int)value);
    settings_keep(all[which].name, all[which].words ? all[which].words[value] : number);
}
