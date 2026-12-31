#include "picture_settings.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

static const PictureSettings ORIGINAL = {.vsync = VSYNC_ON},
                             CLEAN = {{0, 0}, true, EDGES_MSAA_4, SHADOWS_SHARP, SHAPE_OF_WINDOW, true, RATE_60, VSYNC_ON, false, DYNAMIC_LIGHTS_OFF},
                             MODERN = {{0, 0}, true, EDGES_MSAA_4, SHADOWS_SOFT, SHAPE_OF_WINDOW, true, RATE_60, VSYNC_ON, true, DYNAMIC_LIGHTS_HIGH};
static PictureSettings chosen = {{0, 0}, true, EDGES_MSAA_4, SHADOWS_SHARP, SHAPE_OF_WINDOW, true, RATE_60, VSYNC_ON, false, DYNAMIC_LIGHTS_OFF};       // CLEAN
static bool original_mode, were_chosen;

static const char *const edges[] = {"off", "smaa", "msaa2", "msaa4", "msaa8", NULL};
static const char *const shadows[] = {"original", "sharp", "soft", NULL};
static const char *const shapes[] = {"4:3", "16:9", "16:10", "21:9", "window", NULL};
static const char *const rates[] = {"30", "60", "120", "screen", "free", NULL};
static const char *const vsyncs[] = {"off", "on", "adaptive", NULL};
static const char *const lightings[] = {"original", "enhanced", NULL};
static const char *const dynamic_lights[] = {"off", "low", "high", NULL};
static const char *const textures[] = {"original", "sharp", NULL};
static const char *const films[] = {"original", "fill", NULL};

float picture_shape_width(PictureShape shape) {
    static const float widths[] = {[SHAPE_OF_TV] = 4.0f / 3, [SHAPE_16_9] = 16.0f / 9, [SHAPE_16_10] = 16.0f / 10, [SHAPE_21_9] = 21.0f / 9, [SHAPE_OF_WINDOW] = 0};
    return widths[shape];
}

PictureSettings picture_settings(void) { return original_mode ? ORIGINAL : chosen; }
void picture_settings_original_mode(bool on) { original_mode = on; }
bool picture_settings_are_original(void) { return original_mode; }
bool picture_settings_were_chosen(void) { return original_mode || were_chosen; }

static int place_in(const char *const *names, const char *value) {
    for (int i = 0; names[i]; i++)
        if (strcasecmp(names[i], value) == 0)
            return i;
    return -1;
}

static bool set_resolution(const char *value) {
    int across = 0, down = 0, end = 0;
    if (strcasecmp(value, "native") != 0 &&
        (sscanf(value, "%5d%*1[xX]%5d%n", &across, &down, &end) != 2 || value[end] || across < LEAST_ACROSS || across > MOST_ACROSS || down < LEAST_DOWN || down > MOST_DOWN))
        return false;
    chosen.resolution = (PictureSize){across, down};
    return true;
}

const char *picture_setting_values(const char *name) {
    static const char *const known[][2] = {{"look", "original, clean or modern"}, {"resolution", "native, or a size from 320x200 to 7680x4320"}, {"textures", "original or sharp"},
        {"edges", "off, smaa, msaa2, msaa4 or msaa8"}, {"shadows", "original, sharp or soft"}, {"shape", "4:3, 16:9, 16:10, 21:9 or window"},
        {"films", "original or fill"}, {"frame_rate", "30, 60, 120, screen or free"}, {"vsync", "off, on or adaptive"},
        {"lighting", "original or enhanced"}, {"dynamic_lights", "off, low or high"}};
    for (unsigned i = 0; i < sizeof known / sizeof *known; i++)
        if (strcasecmp(known[i][0], name) == 0)
            return known[i][1];
    return NULL;
}

const char *picture_setting_now(const char *name) {
    static char size[24];
    if (strcasecmp(name, "resolution") == 0) {
        if (!chosen.resolution.across)
            return "native";
        snprintf(size, sizeof size, "%dx%d", (int)chosen.resolution.across, (int)chosen.resolution.down);
        return size;
    }
    return strcasecmp(name, "textures") == 0 ? textures[chosen.sharp_textures] : strcasecmp(name, "edges") == 0 ? edges[chosen.edges] :
           strcasecmp(name, "shadows") == 0 ? shadows[chosen.shadows] : strcasecmp(name, "shape") == 0 ? shapes[chosen.shape] :
           strcasecmp(name, "frame_rate") == 0 ? rates[chosen.frame_rate] : strcasecmp(name, "vsync") == 0 ? vsyncs[chosen.vsync] :
           strcasecmp(name, "films") == 0 ? films[chosen.fill_films] : strcasecmp(name, "lighting") == 0 ? lightings[chosen.lighting] :
           strcasecmp(name, "dynamic_lights") == 0 ? dynamic_lights[chosen.dynamic_lights] : NULL;
}

bool picture_setting(const char *name, const char *value) {
    if (strcasecmp(name, "look") == 0) {
        static const char *const looks[] = {"original", "clean", "modern", NULL};
        const PictureSettings *const settings[] = {&ORIGINAL, &CLEAN, &MODERN};
        int look = place_in(looks, value);
        if (look < 0)
            return false;
        chosen = *settings[look];
        were_chosen = true;
        return true;
    }
    if (strcasecmp(name, "resolution") == 0)
        return set_resolution(value);
    static const struct { const char *name; const char *const *values; } lists[] = {
        {"textures", textures}, {"edges", edges}, {"shadows", shadows}, {"shape", shapes}, {"films", films},
        {"frame_rate", rates}, {"vsync", vsyncs}, {"lighting", lightings}, {"dynamic_lights", dynamic_lights}};
    for (unsigned i = 0; i < sizeof lists / sizeof *lists; i++) {
        if (strcasecmp(name, lists[i].name) != 0)
            continue;
        int place = place_in(lists[i].values, value);
        if (place < 0)
            return false;
        switch (i) {
        case 0: chosen.sharp_textures = place; break;
        case 1: chosen.edges = (Edges)place; break;
        case 2: chosen.shadows = (Shadows)place; break;
        case 3: chosen.shape = (PictureShape)place; break;
        case 4: chosen.fill_films = place; break;
        case 5: chosen.frame_rate = (FrameRate)place; break;
        case 6: chosen.vsync = (VSync)place; break;
        case 7: chosen.lighting = place; break;
        case 8: chosen.dynamic_lights = (DynamicLights)place; break;
        }
        return true;
    }
    return false;
}
