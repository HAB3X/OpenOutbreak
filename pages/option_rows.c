#include "option_rows.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../drawing/picture_settings.h"
#include "../drawing/renderer.h"
#include "../input/controls.h"
#include "../input/input.h"
#include "../platform/blocks.h"
#include "../platform/comfort.h"
#include "../platform/english.h"
#include "../platform/player.h"
#include "../platform/port.h"
#include "../platform/settings.h"
#include "../platform/view_settings.h"
#include "../platform/window.h"
#include "pages.h"
#include "question.h"
#include "resolution.h"

// The game's own settings, port/menus/game_options.c
int32_t GAME_CALL g_port_option(int32_t which);
void GAME_CALL g_port_set_option(int32_t which, int32_t value);

static const char *const OFF_ON[] = {"Off", "On", NULL}, *const OFF_ON_NAMES[] = {"off", "on", NULL};
static const char *const LEVELS[] = {"Off", "Low", "High", NULL}, *const LEVEL_NAMES[] = {"off", "low", "high", NULL};

// ---- What every row can do --------------------------------------------------------------------------------------------------------------------------------------

bool option_leads_away(const OptionRow *row) { return row->opens || row->leaves; }

bool option_is_there(const OptionRow *row) { return (!row->setting || settings_know(row->setting)) && (!row->is_there || row->is_there()); }

const char *const *option_words(const OptionRow *row) { return row->list ? row->list() : row->values; }

int32_t option_last(const OptionRow *row) {
    int32_t last = row->steps;
    const char *const *words = option_words(row);
    while (words && words[last + 1])
        last++;
    return last;
}

int32_t option_value(const OptionRow *row) {
    if (row->get)
        return row->get();
    char now[32];
    settings_value(row->setting, now, sizeof now);
    for (int32_t i = 0; row->names[i]; i++)
        if (strcmp(row->names[i], now) == 0)
            return i;
    return 0;
}

void option_set(const OptionRow *row, int32_t value) {
    if (row->set)
        row->set(value);
    else
        settings_keep(row->setting, row->names[value]);
}

void options_reset(const OptionCategory *category) {
    for (int32_t i = 0; i < category->count; i++)
        if (!option_leads_away(&category->rows[i]) && option_is_there(&category->rows[i]))
            option_set(&category->rows[i], category->rows[i].first);
}

// ---- Display --------------------------------------------------------------------------------------------------------------------------------------------------

static const char *const WINDOW_WORDS[] = {"Windowed", "Borderless", "Fullscreen", NULL};
static int32_t get_window(void) { return (int32_t)window_mode(); }
static void set_window(int32_t value) {
    settings_keep("window", window_mode_names[value]);
    renderer_fit_window(false);
}

static const char *const SHAPES[] = {"4:3", "16:9", "16:10", "21:9", "window", NULL}, *const SHAPE_WORDS[] = {"4:3", "16:9", "16:10", "21:9", "Auto", NULL};
static int32_t get_shape(void) { return (int32_t)picture_settings().shape; }
static void set_shape(int32_t value) {
    PictureShape before = picture_settings().shape;
    settings_keep("shape", SHAPES[value]);
    resolution_follow_shape(before);
}

// The game counts brightness from 0x38 to 0xA3, with 0x80 in the middle: two of its steps down are one up.
enum { DARKEST = 0x38, AS_IT_IS = 0x80, BRIGHTEST = 0xA3 };
static int32_t brightness_at(int32_t step) {
    enum { HALF = BRIGHTNESS_STEPS / 2 };
    return step <= HALF ? DARKEST + (AS_IT_IS - DARKEST) * step / HALF : AS_IT_IS + (BRIGHTEST - AS_IT_IS) * (step - HALF) / HALF;
}
int32_t get_brightness(void) {
    int32_t now = g_port_option(OPTION_BRIGHTNESS), nearest = 0;
    for (int32_t i = 1; i <= BRIGHTNESS_STEPS; i++)
        if (abs(brightness_at(i) - now) < abs(brightness_at(nearest) - now))
            nearest = i;
    return nearest;
}
void set_brightness(int32_t value) { g_port_set_option(OPTION_BRIGHTNESS, brightness_at(value)); }

// The file knows one rate more, "free": all that the screen shows as well, so it stands here as Display.
static const char *const RATES[] = {"30", "60", "120", "screen", NULL}, *const RATE_WORDS[] = {"30 FPS", "60 FPS", "120 FPS", "Display", NULL};
static int32_t get_rate(void) { return picture_settings().frame_rate < RATE_FREE ? (int32_t)picture_settings().frame_rate : (int32_t)RATE_OF_SCREEN; }
static void set_rate(int32_t value) { settings_keep("frame_rate", RATES[value]); }

static const char *const VSYNCS[] = {"off", "on", "adaptive", NULL}, *const VSYNC_WORDS[] = {"Off", "On", "Adaptive", NULL};

static const char *const FILMS[] = {"fill", "original", NULL}, *const FILM_WORDS[] = {"Fill", "Original", NULL};

static const char *const CORNERS[] = {"Top Left", "Top Right", "Bottom Left", "Bottom Right", "Custom", NULL};
// "on" of the settings file is Always here. Reset leaves it to the number of partners. Arrange... says where the list stands.
static const char *const ALLIES[] = {"Off", "When Needed", "Always", NULL};
static int32_t get_you(void) { return (int32_t)block_corner(BLOCK_YOU); }
static void set_you(int32_t value) { block_set_corner(BLOCK_YOU, (BlockCorner)value); }
static int32_t get_allies(void) { return allies_shown() == ALLIES_ALWAYS ? 2 : allies_shown() == ALLIES_WHEN_NEEDED ? 1 : 0; }
static void set_allies(int32_t value) {
    static const char *const names[] = {"off", "when_needed", "on", "by_number"};
    settings_keep("show_allies", names[value]);
}
static bool can_arrange(void) { return pages_are_over_play() && (block_is_on(BLOCK_YOU) || block_is_on(BLOCK_ALLIES) || block_is_on(BLOCK_FPS)); }

static const char *const ENEMIES[] = {"Off", "Health", "Damage", "Both", NULL};
static int32_t get_enemies(void) { return comfort_now(COMFORT_ENEMY_HEALTH) + 2 * comfort_now(COMFORT_DAMAGE); }
static void set_enemies(int32_t value) {
    settings_keep("enemy_health", OFF_ON_NAMES[value & 1]);
    settings_keep("damage_numbers", OFF_ON_NAMES[value >> 1]);
}

static const OptionRow on_screen[] = {
    {.name = "Health", .values = OFF_ON, .setting = "show_health", .names = OFF_ON_NAMES},
    {.name = "Weapon", .values = OFF_ON, .setting = "show_weapon", .names = OFF_ON_NAMES},
    {.name = "Virus Gauge", .values = OFF_ON, .setting = "show_virus", .names = OFF_ON_NAMES},
    {.name = "You", .values = CORNERS, .first = BOTTOM_RIGHT, .get = get_you, .set = set_you},
    {.name = "Show Allies", .values = ALLIES, .first = ALLIES_BY_NUMBER, .get = get_allies, .set = set_allies},
    {.name = "Enemies", .values = ENEMIES, .get = get_enemies, .set = set_enemies},
    {.name = "Arrange...", .opens = PAGE_ARRANGE, .is_there = can_arrange},
};
const OptionCategory on_screen_options = {"ON SCREEN", "Reset On Screen?", on_screen, COUNT(on_screen)};

static const char *const COUNTERS[] = {"off", "on", "graph", NULL}, *const COUNTER_WORDS[] = {"Off", "On", "Graph", NULL};

static const OptionRow display[] = {
    {.name = "Window Mode", .values = WINDOW_WORDS, .asks_to_keep = true, .get = get_window, .set = set_window},
    {.name = "Aspect Ratio", .values = SHAPE_WORDS, .first = SHAPE_OF_WINDOW, .get = get_shape, .set = set_shape},
    {.name = "Resolution", .list = resolution_words, .last_opens = PAGE_RESOLUTION, .get = resolution_now, .set = resolution_set},
    {.name = "Frame Rate", .values = RATE_WORDS, .first = 1, .get = get_rate, .set = set_rate},
    {.name = "VSync", .values = VSYNC_WORDS, .first = 1, .setting = "vsync", .names = VSYNCS},
    {.name = "On Screen...", .opens = PAGE_ON_SCREEN},
    {.name = "FPS Counter", .values = COUNTER_WORDS, .setting = "fps_counter", .names = COUNTERS},
};

// ---- Lighting ---------------------------------------------------------------------------------------------------------------------------------------------------

static const char *const LIGHTINGS[] = {"original", "enhanced", NULL}, *const LIGHTING_WORDS[] = {"Original", "Enhanced", NULL};
static const OptionRow lighting[] = {
    {.name = "Characters", .values = LIGHTING_WORDS, .setting = "lighting", .names = LIGHTINGS},
    {.name = "Smooth Gradients", .values = OFF_ON, .setting = "smooth_gradients", .names = OFF_ON_NAMES},
    {.name = "Contact Shadows", .values = OFF_ON, .setting = "contact_shadows", .names = OFF_ON_NAMES},
    {.name = "Dynamic Lights", .values = LEVELS, .setting = "dynamic_lights", .names = LEVEL_NAMES},
    {.name = "Bloom", .values = LEVELS, .setting = "bloom", .names = LEVEL_NAMES},
};
const OptionCategory lighting_options = {"LIGHTING", "Reset Lighting?", lighting, COUNT(lighting)};

static bool has_lighting(void) {
    for (unsigned i = 0; i < COUNT(lighting); i++)
        if (option_is_there(&lighting[i]))
            return true;
    return false;
}

// ---- Graphics --------------------------------------------------------------------------------------------------------------------------------------------------

// The presets set all of these that the settings know. What the player has put together is remembered, so that a look at the presets does not lose it.
static const char *const PARTS[] = {"textures", "edges", "shadows", "lighting", "smooth_gradients", "contact_shadows", "dynamic_lights", "bloom"};
enum { PRESET_ORIGINAL, PRESET_CLEAN, PRESET_MODERN, PRESET_CUSTOM };
static const char *const PRESET_PARTS[PRESET_CUSTOM][COUNT(PARTS)] = {
    {"original", "off", "original", "original", "off", "off", "off", "off"},
    {"sharp", "msaa4", "sharp", "original", "off", "off", "off", "off"},
    {"sharp", "msaa4", "soft", "enhanced", "on", "on", "high", "low"},
};
static const char *const PRESETS[] = {"Original", "Clean", "Modern", "Custom", NULL}, *const PRESETS_WITHOUT_LIGHT[] = {"Original", "Clean", "Custom", NULL};
static char custom[COUNT(PARTS)][32];

static bool knows_light(void) { return settings_know("lighting"); }
static bool knows_no_light(void) { return !knows_light(); }

static int32_t present_preset(void) {
    char now[COUNT(PARTS)][32] = {{0}};
    for (unsigned i = 0; i < COUNT(PARTS); i++)
        if (settings_know(PARTS[i]))
            settings_value(PARTS[i], now[i], sizeof now[i]);
    for (int32_t preset = 0; preset < PRESET_CUSTOM; preset++) {
        bool same = preset != PRESET_MODERN || knows_light();
        for (unsigned i = 0; i < COUNT(PARTS); i++)
            same &= !now[i][0] || strcmp(PRESET_PARTS[preset][i], now[i]) == 0;
        if (same)
            return preset;
    }
    memcpy(custom, now, sizeof custom);
    return PRESET_CUSTOM;
}

// Before there is any light to set, Modern is no choice, and Custom stands in its place.
static int32_t get_preset(void) {
    int32_t preset = present_preset();
    return preset == PRESET_CUSTOM && !knows_light() ? PRESET_MODERN : preset;
}

static void set_preset(int32_t value) {
    int32_t preset = value == PRESET_MODERN && !knows_light() ? PRESET_CUSTOM : value;
    for (unsigned i = 0; i < COUNT(PARTS); i++) {
        const char *part = preset == PRESET_CUSTOM ? custom[i] : PRESET_PARTS[preset][i];
        if (settings_know(PARTS[i]) && part[0])
            settings_keep(PARTS[i], part);
    }
}

static const char *const TEXTURES[] = {"original", "sharp", NULL}, *const TEXTURE_WORDS[] = {"Original", "Sharp", NULL};
static const char *const EDGE_NAMES[] = {"off", "smaa", "msaa2", "msaa4", "msaa8", NULL};
static const char *const EDGE_WORDS[] = {"Off", "SMAA", "MSAA 2x", "MSAA 4x", "MSAA 8x", NULL}, *const EDGE_WORDS_4[] = {"Off", "SMAA", "MSAA 2x", "MSAA 4x", NULL};
static bool has_8_samples(void) { return renderer_most_samples() >= 8; }
static bool has_4_samples(void) { return !has_8_samples(); }
static const char *const SHADOWS[] = {"original", "sharp", "soft", NULL}, *const SHADOW_WORDS[] = {"Original", "Sharp", "Soft", NULL};

static const OptionRow graphics[] = {
    {.name = "Preset", .values = PRESETS, .first = PRESET_CLEAN, .get = get_preset, .set = set_preset, .is_there = knows_light},
    {.name = "Preset", .values = PRESETS_WITHOUT_LIGHT, .first = PRESET_CLEAN, .get = get_preset, .set = set_preset, .is_there = knows_no_light},
    {.name = "Textures", .values = TEXTURE_WORDS, .first = 1, .setting = "textures", .names = TEXTURES},
    {.name = "Anti-Aliasing", .values = EDGE_WORDS, .first = 3, .setting = "edges", .names = EDGE_NAMES, .is_there = has_8_samples},
    {.name = "Anti-Aliasing", .values = EDGE_WORDS_4, .first = 3, .setting = "edges", .names = EDGE_NAMES, .is_there = has_4_samples},
    {.name = "Shadows", .values = SHADOW_WORDS, .first = 1, .setting = "shadows", .names = SHADOWS},
    {.name = "Movies", .values = FILM_WORDS, .setting = "films", .names = FILMS},
    {.name = "Lighting...", .opens = PAGE_LIGHTING, .is_there = has_lighting},
    {.name = "Picture...", .opens = PAGE_PICTURE},
};

// ---- Controls --------------------------------------------------------------------------------------------------------------------------------------------------

// The normal speed lies in the middle. To both sides each step is a quarter more, or less, so a hand feels every one alike.
static const int16_t SPEEDS[] = {10, 13, 16, 20, 25, 32, 40, 50, 63, 79, 100, 126, 158, 200, 251, 316, 398, 501, 631, 794, 1000};
enum { SPEED_STEPS = COUNT(SPEEDS) - 1 };
static int32_t get_mouse_speed(void) {
    int32_t nearest = 0;
    for (int32_t i = 1; i <= SPEED_STEPS; i++)
        if (abs(SPEEDS[i] - controls.mouse_speed) < abs(SPEEDS[nearest] - controls.mouse_speed))
            nearest = i;
    return nearest;
}
static void set_mouse_speed(int32_t value) {
    controls.mouse_speed = controls.mouse_speed_up_down = SPEEDS[value];
    player_controls_changed();
}

static int32_t get_aim(void) { return controls.aims_at_pointer; }
static void set_aim(int32_t value) {
    controls.aims_at_pointer = value;
    player_controls_changed();
}

static const char *const MARKERS[] = {"Crosshair", "Laser", "Both", "Off", NULL};
static const AimMark MARKER_IS[] = {MARK_CROSSHAIR, MARK_LASER, MARK_BOTH, MARK_NONE};
static int32_t get_marker(void) {
    int32_t i = 0;
    while (MARKER_IS[i] != controls.aim_mark)
        i++;
    return i;
}
static void set_marker(int32_t value) {
    controls.aim_mark = MARKER_IS[value];
    player_controls_changed();
}

static const char *const PROMPT_NAMES[] = {"brackets", "keys", "round", NULL}, *const PROMPT_WORDS[] = {"[E]", "Key", "Round", NULL};

// The lower button and the right one, by the names on the controller that is there
static const char *const *confirm_words(void) {
    static const char *words[] = {"A", "B", NULL};
    int device = input_last_device() < FIRST_CONTROLLER ? FIRST_CONTROLLER : input_last_device();
    for (int i = 0; i < 2; i++) {
        const char *name = window_button_name(device, (uint16_t)(PAD_SOURCES + i));
        words[i] = name ? name : i ? "B" : "A";
    }
    return words;
}
static int32_t get_confirm(void) { return controls.right_button_chooses; }
static void set_confirm(int32_t value) {
    controls.right_button_chooses = value;
    player_controls_changed();
}

static int32_t get_vibration(void) { return g_port_option(OPTION_VIBRATION); }
static void set_vibration(int32_t value) { g_port_set_option(OPTION_VIBRATION, value); }

// The game's own six ways to lay out a controller
static const char *const LAYOUTS[] = {"Type A", "Type B", "Type C", "Type D", "Type E", "Type F", NULL};
static int32_t get_layout(void) { return g_port_option(OPTION_LAYOUT); }
static void set_layout(int32_t value) { g_port_set_option(OPTION_LAYOUT, value); }

static int32_t get_raw(void) { return controls.mouse_raw; }
static void set_raw(int32_t value) {
    controls.mouse_raw = value;
    player_controls_changed();
}
static int32_t get_acceleration(void) { return controls.mouse_acceleration; }
static void set_acceleration(int32_t value) {
    controls.mouse_acceleration = value;
    player_controls_changed();
}

static const OptionRow mouse[] = {
    {.name = "Mouse Speed", .steps = SPEED_STEPS, .first = SPEED_STEPS / 2, .get = get_mouse_speed, .set = set_mouse_speed},
    {.name = "Raw Input", .values = OFF_ON, .first = 1, .get = get_raw, .set = set_raw},
    {.name = "Acceleration", .values = OFF_ON, .get = get_acceleration, .set = set_acceleration},
    {.name = "Aim at Pointer", .values = OFF_ON, .get = get_aim, .set = set_aim},
    {.name = "Aim Marker", .values = MARKERS, .get = get_marker, .set = set_marker},
};
const OptionCategory mouse_options = {"MOUSE", "Reset Mouse?", mouse, COUNT(mouse)};

static int32_t get_stick_speed(void) {
    int32_t nearest = 0;
    for (int32_t i = 1; i <= SPEED_STEPS; i++)
        if (abs(SPEEDS[i] - controls.stick_speed) < abs(SPEEDS[nearest] - controls.stick_speed))
            nearest = i;
    return nearest;
}
static void set_stick_speed(int32_t value) {
    controls.stick_speed = SPEEDS[value];
    player_controls_changed();
}
enum { REST_STEPS = MOST_STICK_REST / 5 };
static int32_t get_rest(void) { return (controls.stick_rest + 2) / 5; }
static void set_rest(int32_t value) {
    controls.stick_rest = value * 5;
    player_controls_changed();
}
static int32_t get_light(void) { return controls.light_bar; }
static void set_light(int32_t value) {
    controls.light_bar = value;
    player_controls_changed();
}

static const OptionRow controller[] = {
    {.name = "Controller Layout", .values = LAYOUTS, .get = get_layout, .set = set_layout},
    {.name = "Confirm Button", .list = confirm_words, .get = get_confirm, .set = set_confirm},
    {.name = "Stick Speed", .steps = SPEED_STEPS, .first = SPEED_STEPS / 2, .get = get_stick_speed, .set = set_stick_speed},
    {.name = "Dead Zone", .steps = REST_STEPS, .first = 3, .get = get_rest, .set = set_rest},
    {.name = "Vibration", .values = OFF_ON, .first = 1, .get = get_vibration, .set = set_vibration},
    {.name = "Light Bar", .values = OFF_ON, .first = 1, .get = get_light, .set = set_light, .is_there = window_has_light},
};
const OptionCategory controller_options = {"CONTROLLER", "Reset Controller?", controller, COUNT(controller)};

// Whether a key is held or pressed once to begin and once to end; the controller's button for the same follows
static const char *const HOLDS[] = {"Hold", "Toggle", NULL};
static int32_t get_switch(const char *action) { return controls.switched[action_named(action)]; }
static void set_switch(const char *action, int32_t value) {
    controls.switched[action_named(action)] = value;
    player_controls_changed();
}
static int32_t get_run(void) { return get_switch("run"); }
static void set_run(int32_t value) { set_switch("run", value); }
static int32_t get_ready(void) { return get_switch("ready"); }
static void set_ready(int32_t value) {
    set_switch("ready", value);
    set_switch("ready_ahead", value);
}
static int32_t get_call(void) { return get_switch("call_partner"); }
static void set_call(int32_t value) { set_switch("call_partner", value); }

static const OptionRow aiming[] = {
    {.name = "Aim", .values = HOLDS, .get = get_ready, .set = set_ready},
    {.name = "Auto Aim", .values = OFF_ON, .setting = "auto_aim", .names = OFF_ON_NAMES},
    {.name = "Quick Shot", .values = OFF_ON, .setting = "quick_shot", .names = OFF_ON_NAMES},
};
const OptionCategory aiming_options = {"AIMING", "Reset Aiming?", aiming, COUNT(aiming)};

static const OptionRow control[] = {
    {.name = "Controls...", .opens = PAGE_CONTROLS},
    {.name = "Mouse...", .opens = PAGE_MOUSE},
    {.name = "Controller...", .opens = PAGE_CONTROLLER},
    {.name = "Button Prompts", .values = PROMPT_WORDS, .setting = "prompts", .names = PROMPT_NAMES},
    {.name = "Run", .values = HOLDS, .get = get_run, .set = set_run},
    {.name = "Aiming...", .opens = PAGE_AIMING},
    {.name = "Partner Call", .values = HOLDS, .get = get_call, .set = set_call},
};

// ---- Game -------------------------------------------------------------------------------------------------------------------------------------------------------

static const char *const LANGUAGES[] = {"english", "japanese", NULL}, *const LANGUAGE_WORDS[] = {"English", "Japanese", NULL};
static int32_t get_language(void) { return !settings.english; }
static void set_language(int32_t value) {
    settings_keep("language", LANGUAGES[value]);
    english_is_on = value == 0;
}

// The disc's own page, which only the title's menus have
static bool is_at_the_title(void) { return !pages_are_over_play(); }

// Everything as on the disc. The program starts again, because the texts and pictures that are loaded belong to one way or the other.
static void original_answered(bool yes) {
    if (yes) {
        settings_keep("original_mode", "on");
        player_restarts();
    }
}
static int32_t get_original(void) { return 0; }
static void set_original(int32_t value) {
    static const Question restart = {"Restart in Original Mode?", NULL, "Yes", "No", 0, false, original_answered};
    if (value)
        question_ask(&restart);
}

static const char *const DOORS[] = {"original", "fast", "instant", NULL}, *const DOOR_WORDS[] = {"Original", "Fast", "Instant", NULL};
static const char *const TALKS[] = {"normal", "less", "off", NULL}, *const TALK_WORDS[] = {"Normal", "Less", "Off", NULL};
static const char *const TIMES[] = {"off", "2x", "4x", NULL}, *const TIME_WORDS[] = {"Off", "2x", "4x", NULL};
static const char *const PARTNER_AIS[] = {"original", "smart", NULL}, *const PARTNER_WORDS[] = {"Original", "Smart", NULL};

static const OptionRow game[] = {
    {.name = "Language", .values = LANGUAGE_WORDS, .get = get_language, .set = set_language},
    {.name = "Skip Intro", .values = OFF_ON, .setting = "skip_intro", .names = OFF_ON_NAMES},
    {.name = "Door Speed", .values = DOOR_WORDS, .setting = "door_speed", .names = DOORS},
    {.name = "Fast Forward", .values = TIME_WORDS, .setting = "fast_forward", .names = TIMES},
    {.name = "Partner AI", .values = PARTNER_WORDS, .setting = "partner_ai", .names = PARTNER_AIS},
    {.name = "Partner Talk", .values = TALK_WORDS, .setting = "partner_talk", .names = TALKS},
    {.name = "Unlock Everything", .values = OFF_ON, .setting = "unlock_everything", .names = OFF_ON_NAMES, .is_there = is_at_the_title},
    {.name = "Original Mode", .values = OFF_ON, .get = get_original, .set = set_original, .is_there = is_at_the_title},
    {.name = "Save Data...", .leaves = PAGES_SAVE_DATA, .is_there = is_at_the_title},
};

// ---- Camera -----------------------------------------------------------------------------------------------------------------------------------------------------

static const char *const CAMERAS[] = {"Original", "Third Person", "First Person", NULL}, *const SHOULDERS[] = {"Right", "Left", "Middle", NULL}, *const CROSSHAIRS[] = {"Off", "Cross", "Dot", NULL};
enum { VIEW_STEPS = 20 };                    // of each slider
static int32_t get_view(ViewSetting which) {
    ViewRange range = view_setting_range(which);
    return ((view_setting_number(which) - range.least) * VIEW_STEPS + (range.most - range.least) / 2) / (range.most - range.least);
}
static void set_view(ViewSetting which, int32_t step) {
    ViewRange range = view_setting_range(which);
    view_setting_keep(which, range.least + (range.most - range.least) * step / VIEW_STEPS);
}
static int32_t get_camera(void) { return view_setting_number(VIEW_KIND); }
static void set_camera(int32_t value) { view_setting_keep(VIEW_KIND, value); }
static int32_t get_angle(void) { return get_view(VIEW_ANGLE); }
static void set_angle(int32_t step) { set_view(VIEW_ANGLE, step); }
static int32_t get_distance(void) { return get_view(VIEW_DISTANCE); }
static void set_distance(int32_t step) { set_view(VIEW_DISTANCE, step); }
static int32_t get_height(void) { return get_view(VIEW_HEIGHT); }
static void set_height(int32_t step) { set_view(VIEW_HEIGHT, step); }
static int32_t get_shoulder(void) { return view_setting_number(VIEW_SHOULDER); }
static void set_shoulder(int32_t value) { view_setting_keep(VIEW_SHOULDER, value); }
static int32_t get_crosshair(void) { return view_setting_number(VIEW_CROSSHAIR); }
static void set_crosshair(int32_t value) { view_setting_keep(VIEW_CROSSHAIR, value); }

static const OptionRow camera[] = {
    {.name = "Camera", .values = CAMERAS, .get = get_camera, .set = set_camera},
    {.name = "Field of View", .steps = VIEW_STEPS, .first = 10, .get = get_angle, .set = set_angle},
    {.name = "Distance", .steps = VIEW_STEPS, .first = 10, .get = get_distance, .set = set_distance},
    {.name = "Height", .steps = VIEW_STEPS, .first = 10, .get = get_height, .set = set_height},
    {.name = "Shoulder", .values = SHOULDERS, .get = get_shoulder, .set = set_shoulder},
    {.name = "Crosshair", .values = CROSSHAIRS, .first = 1, .get = get_crosshair, .set = set_crosshair},
};

const OptionCategory option_categories[CATEGORIES] = {
    {"Display", "Reset Display?", display, COUNT(display)}, {"Graphics", "Reset Graphics?", graphics, COUNT(graphics)}, {"Sound", "Reset Sound?", sound_rows, SOUND_ROWS},
    {"Controls", "Reset Controls?", control, COUNT(control)}, {"Game", "Reset Game?", game, COUNT(game)},
    {"Camera", "Reset Camera?", camera, COUNT(camera)},
    {"Accessibility", "Reset Accessibility?", accessibility_rows, ACCESSIBILITY_ROWS},
};
