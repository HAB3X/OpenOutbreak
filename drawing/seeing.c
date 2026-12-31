#include "seeing.h"

#include <stdio.h>
#include <stdlib.h>
#include <strings.h>

#include "../platform/port.h"
#include "picture_settings.h"

static const char *const filters[] = {"off", "red-green-1", "red-green-2", "blue-yellow", NULL}, *const off_on[] = {"off", "on", NULL},
                         *const contrasts[] = {"off", "edge", "box", NULL}, *const televisions[] = {"off", "lines", "curved", NULL};

// Either a word for each value, or a number between two.
static const struct { const char *name, *values; const char *const *words; int32_t least, most, first; } known[SEEING_SETTINGS] = {
    [SEEING_COLOUR_FILTER] = {"color_filter", "off, red-green-1, red-green-2 or blue-yellow", filters, 0, 3, FILTER_OFF},
    [SEEING_FILTER_STRENGTH] = {"color_filter_strength", "0 to 100", NULL, 0, 100, 100},
    [SEEING_LESS_FLASHING] = {"less_flashing", "off or on", off_on, 0, 1, 0},
    [SEEING_INTERFACE_SIZE] = {"interface_size", "100 to 130", NULL, 100, 130, 100},
    [SEEING_HIGH_CONTRAST] = {"high_contrast", "off, edge or box", contrasts, 0, 2, CONTRAST_OFF},
    // In percent of the game's own picture
    [SEEING_CONTRAST] = {"contrast", "50 to 150", NULL, 50, 150, 100},
    [SEEING_SATURATION] = {"saturation", "0 to 200", NULL, 0, 200, 100},
    [SEEING_GAMMA] = {"gamma", "50 to 150", NULL, 50, 150, 100},
    [SEEING_SHARPENING] = {"sharpening", "0 to 100", NULL, 0, 100, 0},
    [SEEING_TELEVISION] = {"television", "off, lines or curved", televisions, 0, 2, TELEVISION_OFF},
};
static int32_t chosen[SEEING_SETTINGS];
static bool was_chosen[SEEING_SETTINGS];

int32_t seeing(SeeingSetting which) { return was_chosen[which] && !picture_settings_are_original() ? chosen[which] : known[which].first; }

static int named(const char *name) {
    int i = 0;
    while (i < SEEING_SETTINGS && strcasecmp(known[i].name, name) != 0)
        i++;
    return i;
}

bool seeing_setting(const char *name, const char *value) {
    int which = named(name);
    if (which == SEEING_SETTINGS)
        return false;
    char *end;
    long number = strtol(value, &end, 10);
    if (known[which].words) {
        for (number = 0; known[which].words[number] && strcasecmp(known[which].words[number], value) != 0;)
            number++;
    } else if (end == value || *end) {
        return false;
    }
    if (number < known[which].least || number > known[which].most)
        return false;
    chosen[which] = (int32_t)number;
    was_chosen[which] = true;
    return true;
}

const char *seeing_setting_now(const char *name) {
    static char number[12];
    int which = named(name);
    if (which == SEEING_SETTINGS)
        return NULL;
    int32_t now = was_chosen[which] ? chosen[which] : known[which].first;
    if (known[which].words)
        return known[which].words[now];
    snprintf(number, sizeof number, "%d", (int)now);
    return number;
}

const char *seeing_setting_values(const char *name) {
    int which = named(name);
    return which < SEEING_SETTINGS ? known[which].values : NULL;
}

// For the game's side: port/menus/health_colors.c
int32_t GAME_CALL g_color_filter(void) { return seeing(SEEING_FILTER_STRENGTH) ? seeing(SEEING_COLOUR_FILTER) : FILTER_OFF; }
