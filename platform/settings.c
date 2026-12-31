#include "settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "../drawing/picture_settings.h"
#include "../drawing/seeing.h"
#include "../input/text_file.h"
#include "blocks.h"
#include "comfort.h"
#include "port.h"
#include "view_settings.h"
#include "voice_settings.h"
#include "sound_settings.h"
#include "window.h"

Settings settings = {.english = true, .player_name = "Player"};
static char kept_in[1024];               // the file, empty for none

// What stands in a new file. The names are those that a block tells the player of.
static struct { const char *names[20]; const char *text; bool there; } blocks[] = {
    {{"language"}, "# english, or japanese for the text of your disc\nlanguage = english\n", false},
    {{"prompts"}, "# How the game shows a key: brackets, keys or round\nprompts = brackets\n", false},
    {{"brightness", "music_volume", "effects_volume", "sound_output", "vibration", "controller_layout"},
     "# The game's own options. OPTIONS writes them here; until then your saved game's count.\n"
     "# brightness = 128\n# music_volume = 7\n# effects_volume = 7\n# sound_output = stereo\n# vibration = on\n# controller_layout = a\n", false},
    {{"voices_volume", "movies_volume", "menus_volume"},
     "# How loud, beside music_volume and effects_volume: 0 to 7\n# voices_volume = 7\n# movies_volume = 7\n# menus_volume = 7\n", false},
    {{"sound_device", "surround"}, "# The name of the loudspeakers, or default. surround: off, 5.1 or 7.1\n# sound_device = default\n# surround = off\n", false},
    {{"voice_chat", "microphone", "voice_chat_volume", "voice_chat_range"},
     "# Voice chat in your own online rooms: off or push_to_talk. microphone: its name, or default. voice_chat_range: near or everyone\n"
     "voice_chat = off\n# microphone = default\n# voice_chat_volume = 7\n# voice_chat_range = near\n", false},
    {{"skip_intro"}, "# on: no logos before the title\nskip_intro = off\n", false},
    {{"door_speed", "fast_forward", "partner_ai", "show_virus", "show_health", "show_weapon", "show_allies", "enemy_health", "damage_numbers", "subtitle_size", "subtitle_background", "auto_aim", "quick_shot", "partner_talk", "fps_counter", "you_place", "allies_place", "fps_place"},
     "# Comfort; docs/SETTINGS.md explains each. door_speed: original, fast or instant. fast_forward: off, 2x or 4x\n"
     "# partner_ai: original or smart\n"
     "# show_allies: off, on, when_needed, or by_number: when needed with more than three partners\n"
     "# subtitle_size: normal, large or extra_large. The others: off or on\n"
     "# door_speed = original\n# fast_forward = off\n# partner_ai = original\n# show_virus = off\n# show_health = off\n# show_weapon = off\n# show_allies = by_number\n# auto_aim = off\n# quick_shot = off\n# partner_talk = normal\n# fps_counter = off\n# you_place = bottom_right 16 16 80\n# allies_place = top_left 16 16 80\n# fps_place = top_right 16 16 100\n# enemy_health = off\n# damage_numbers = off\n"
     "# subtitle_size = normal\n# subtitle_background = off\n", false},
    {{"unlock_everything"}, "# on: every character, costume, scenario, mode and entry of COLLECTION is open. Your saved game stays as it is\nunlock_everything = off\n", false},
    {{"original_mode"}, "# on: the game as it was on the disc\noriginal_mode = off\n", false},
    {{"camera", "camera_field_of_view", "camera_distance", "camera_height", "camera_shoulder", "camera_crosshair"},
     "# The camera in play: original, third_person or first_person. The others are for those two\n"
     "camera = original\n# camera_field_of_view = 60\n# camera_distance = 180\n# camera_height = 160\n# camera_shoulder = right\n# camera_crosshair = cross\n", false},
    {{"player_name"}, "# What other players call you, up to 19 letters\nplayer_name = Player\n", false},
    {{"custom_rules"}, "# The rules last chosen under DIFFICULTY, Custom, in the order of the page; and the sets that you gave a name. The page fills these in\ncustom_rules = none\n", false},
    {{"rule_sets"}, "rule_sets = none\n", false},
    {{"servers"}, "# The servers of JOIN: NAME=ADDRESS;NAME=ADDRESS, where ADDRESS can be a DNS number. The page SERVERS fills this in\nservers = none\n", false},
    {{"window"}, "# windowed, borderless or fullscreen\nwindow = windowed\n", false},
    {{"look", "resolution", "textures", "edges", "shadows", "shape", "films", "frame_rate", "vsync", "lighting", "dynamic_lights"},
     "# The picture: clean, which is sharp and smooth, original, as on the PS2, or modern, with more light. It sets the ten below. To set one yourself, take away the # before it.\n"
     "look = clean\n"
     "# resolution = native\n# textures = sharp\n# edges = msaa4\n# shadows = sharp\n# shape = window\n# films = fill\n# frame_rate = 60\n# vsync = on\n# lighting = original\n# dynamic_lights = off\n", false},
    {{"color_filter", "color_filter_strength", "less_flashing", "interface_size", "high_contrast"},
     "# To tell colours apart: red-green-1 for eyes weak in red, red-green-2 for green, blue-yellow for blue\n"
     "color_filter = off\n# color_filter_strength = 100\n"
     "# on: shots, lightning and white screens are softened\nless_flashing = off\n"
     "# Messages, questions and our menus, in percent: 100 to 130\ninterface_size = 100\n"
     "# Behind letters: off, edge or box\nhigh_contrast = off\n", false},
    {{"contrast", "saturation", "gamma", "sharpening", "television"},
     "# The finished picture, in percent. television: off, lines or curved\n# contrast = 100\n# saturation = 100\n# gamma = 100\n# sharpening = 0\n# television = off\n", false},
};

// The game's own: by a word for each value, or a number between two.
static const char *const OUTPUTS[] = {"stereo", "mono", NULL}, *const OFF_ON[] = {"off", "on", NULL}, *const LAYOUTS[] = {"a", "b", "c", "d", "e", "f", NULL};
static struct { const char *name, *values; const char *const *words; int32_t least, most, now; } game_options[GAME_OPTIONS] = {
    [OPTION_BRIGHTNESS] = {"brightness", "56 to 163", NULL, 56, 163, NOT_SET},
    [OPTION_MUSIC] = {"music_volume", "0 to 7", NULL, 0, 7, NOT_SET},
    [OPTION_EFFECTS] = {"effects_volume", "0 to 7", NULL, 0, 7, NOT_SET},
    [OPTION_OUTPUT] = {"sound_output", "stereo or mono", OUTPUTS, 0, 1, NOT_SET},
    [OPTION_VIBRATION] = {"vibration", "off or on", OFF_ON, 0, 1, NOT_SET},
    [OPTION_LAYOUT] = {"controller_layout", "a, b, c, d, e or f", LAYOUTS, 0, 5, NOT_SET},
};

static int option_named(const char *name) {
    int i = 0;
    while (i < GAME_OPTIONS && strcasecmp(game_options[i].name, name) != 0)
        i++;
    return i;
}

static bool set_game_option(int which, const char *value) {
    char *end;
    long number = strtol(value, &end, 10);
    const char *const *words = game_options[which].words;
    if (words) {
        for (number = 0; words[number] && strcasecmp(words[number], value) != 0;)
            number++;
        if (!words[number])
            return false;
    } else if (end == value || *end || number < game_options[which].least || number > game_options[which].most) {
        return false;
    }
    game_options[which].now = (int32_t)number;
    return true;
}

int32_t settings_game_option(GameOption which) { return game_options[which].now; }

void settings_keep_game_option(GameOption which, int32_t value) {
    char number[12];
    snprintf(number, sizeof number, "%d", (int)value);
    settings_keep(game_options[which].name, game_options[which].words ? game_options[which].words[value] : number);
}

// Those that a page writes: any text, and "none" for nothing
typedef struct Written { const char *name; char *text; size_t room; const char *values; } Written;
static const Written *written_named(const char *name) {
    static const char rules[] = "a number for each row, or none";
    static const Written all[] = {{"servers", settings.servers, sizeof settings.servers, "NAME=ADDRESS;NAME=ADDRESS, or none"},
                                  {"custom_rules", settings.custom_rules, sizeof settings.custom_rules, rules},
                                  {"rule_sets", settings.rule_sets, sizeof settings.rule_sets, "NAME=NUMBERS;NAME=NUMBERS, or none"}};
    for (unsigned i = 0; i < COUNT(all); i++)
        if (strcasecmp(name, all[i].name) == 0)
            return &all[i];
    return NULL;
}

// The settings that are only on or off
static bool *switch_named(const char *name) {
    return strcasecmp(name, "skip_intro") == 0 ? &settings.skip_intro : strcasecmp(name, "original_mode") == 0 ? &settings.original :
           strcasecmp(name, "unlock_everything") == 0 ? &settings.unlock_everything : strcasecmp(name, "older_graphics") == 0 ? &settings.older_graphics : NULL;
}

bool settings_set(const char *name, const char *value) {
    int option = option_named(name);
    if (option < GAME_OPTIONS)
        return set_game_option(option, value);
    if (strcasecmp(name, "language") == 0) {
        bool english = strcasecmp(value, "english") == 0;
        if (!english && strcasecmp(value, "japanese") != 0)
            return false;
        settings.english = english;
        return true;
    }
    const Written *written = written_named(name);
    if (written) {
        if (strlen(value) >= written->room)
            return false;
        snprintf(written->text, written->room, "%s", strcasecmp(value, "none") == 0 ? "" : value);
        return true;
    }
    if (strcasecmp(name, "player_name") == 0) {
        if (!*value || strlen(value) >= sizeof settings.player_name)
            return false;
        snprintf(settings.player_name, sizeof settings.player_name, "%s", value);
        return true;
    }
    bool *turned = switch_named(name), on = strcasecmp(value, "on") == 0;
    if (turned && (on || strcasecmp(value, "off") == 0)) {
        *turned = on;
        return true;
    }
    for (int look = 0; strcasecmp(name, "prompts") == 0 && look < PROMPT_LOOKS; look++)
        if (strcasecmp(value, prompt_look_names[look]) == 0) {
            settings.prompts = (PromptLook)look;
            return true;
        }
    for (int mode = 0; strcasecmp(name, "window") == 0 && mode < WINDOW_MODES; mode++)
        if (strcasecmp(value, window_mode_names[mode]) == 0) {
            window_set_mode((WindowMode)mode);
            return true;
        }
    if (seeing_setting_values(name))
        return seeing_setting(name, value);
    if (sound_setting_values(name))
        return sound_setting(name, value);
    if (voice_setting_values(name))
        return voice_setting(name, value);
    return view_setting_set(name, value) || comfort_setting(name, value) || block_setting(name, value) || picture_setting(name, value);
}

static const char *values_of(const char *name) {
    int option = option_named(name);
    return option < GAME_OPTIONS ? game_options[option].values : strcasecmp(name, "language") == 0 ? "english or japanese" : strcasecmp(name, "prompts") == 0 ? "brackets, keys or round" :
           strcasecmp(name, "player_name") == 0 ? "1 to 19 letters" : written_named(name) ? written_named(name)->values :
           switch_named(name) ? "on or off" : strcasecmp(name, "window") == 0 ? "windowed, borderless or fullscreen" :
           view_setting_values(name) ? view_setting_values(name) :
           seeing_setting_values(name) ? seeing_setting_values(name) :
           block_setting_values(name) ? block_setting_values(name) :
           sound_setting_values(name) ? sound_setting_values(name) :
           voice_setting_values(name) ? voice_setting_values(name) :
           comfort_setting_values(name) ? comfort_setting_values(name) : picture_setting_values(name);
}

bool settings_know(const char *name) { return values_of(name) != NULL; }

void settings_value(const char *name, char *to, size_t room) {
    const char *now = strcasecmp(name, "language") == 0 ? (settings.english ? "english" : "japanese") :
                      strcasecmp(name, "prompts") == 0 ? prompt_look_names[settings.prompts] : strcasecmp(name, "player_name") == 0 ? settings.player_name :
                      written_named(name) ? (written_named(name)->text[0] ? written_named(name)->text : "none") :
                      switch_named(name) ? (*switch_named(name) ? "on" : "off") : strcasecmp(name, "window") == 0 ? window_mode_names[window_mode()] :
                      view_setting_now(name) ? view_setting_now(name) :
                      seeing_setting_now(name) ? seeing_setting_now(name) :
                      block_setting_now(name) ? block_setting_now(name) :
                      sound_setting_now(name) ? sound_setting_now(name) :
                      voice_setting_now(name) ? voice_setting_now(name) :
                      comfort_setting_now(name) ? comfort_setting_now(name) : picture_setting_now(name);
    if (!now)
        stop_program("there is no setting named %s", name);
    snprintf(to, room, "%s", now);
}

// "name = value"; an older file has them without the =.
static void read_line(char *text, const char *rest) {
    (void)rest;
    char *between = text + strcspn(text, "= \t"), *value = between + strspn(between, " \t");
    if (*value == '=')
        value++;
    value = text_file_trimmed(value);
    *between = '\0';
    const char *values = values_of(text);
    if (!values) {
        text_file_wrong("\"%.60s\" is no setting this version knows", text);
        return;
    }
    for (unsigned i = 0; i < COUNT(blocks); i++)
        for (int k = 0; blocks[i].names[k]; k++)
            blocks[i].there |= strcasecmp(blocks[i].names[k], text) == 0;
    if (!settings_set(text, value))
        text_file_wrong("%s can be %s, not \"%.60s\"", text, values, value);
}

static void say(const char *line) { log_line("%s", line); }

static bool add_what_is_missing(const char *path, bool is_new) {
    FILE *file = NULL;
    for (unsigned i = 0; i < COUNT(blocks); i++) {
        if (blocks[i].there)
            continue;
        if (!file) {
            file = fopen(path, "ab");
            if (!file)
                return false;
            if (is_new)
                fputs("# Settings of the whole game: docs/SETTINGS.md. Keys and buttons are in controls.txt.\n", file);
        }
        fprintf(file, "\n%s", blocks[i].text);
    }
    return !file || fclose(file) == 0;
}

void settings_read(const char *path) {
    bool damaged;
    snprintf(kept_in, sizeof kept_in, "%s", path);
    for (unsigned i = 0; i < COUNT(blocks); i++)
        blocks[i].there = false;
    bool is_new = !text_file_read(path, "settings", read_line, say, &damaged);
    if (!add_what_is_missing(path, is_new))
        log_line("the settings cannot be kept in %s", path);
}

// ---- Keeping one -----------------------------------------------------------------------------------------------------------------------------------------------

// Whether this line of the file sets the setting: its name, then a space, a tab or =.
static bool line_sets(const char *line, const char *name) {
    line += strspn(line, " \t");
    size_t length = strlen(name);
    return strncasecmp(line, name, length) == 0 && strchr("= \t", line[length]) && line[length];
}

static char *read_all(const char *path, size_t *size) {
    FILE *file = fopen(path, "rb");
    if (!file)
        return NULL;
    fseek(file, 0, SEEK_END);
    long length = ftell(file);
    rewind(file);
    char *text = length >= 0 ? malloc((size_t)length + 1) : NULL;
    *size = text ? fread(text, 1, (size_t)length, file) : 0;
    fclose(file);
    if (text)
        text[*size] = '\0';
    return text;
}

// The file with the new line in the place of the old ones, or at its end. The last line of a name counts, so the end is always right.
static bool keep_line(const char *path, const char *name, const char *value) {
    size_t size, at = 0;
    char *old = read_all(path, &size);
    if (!old)
        return false;
    size_t room = size + strlen(name) + strlen(value) + 8;
    char *made = malloc(room);
    if (!made)
        stop_program("no memory for the settings");
    for (char *line = old; *line;) {
        size_t length = strcspn(line, "\n");
        length += line[length] == '\n';
        if (!line_sets(line, name)) {
            memcpy(made + at, line, length);
            at += length;
        }
        line += length;
    }
    if (at && made[at - 1] != '\n')
        made[at++] = '\n';
    at += (size_t)snprintf(made + at, room - at, "%s = %s\n", name, value);
    bool good = text_file_replace(path, made, at, false);
    free(made);
    free(old);
    return good;
}

void settings_keep(const char *name, const char *value) {
    if (!settings_set(name, value))
        stop_program("%s cannot be %s", name, value);
    if (kept_in[0] && !keep_line(kept_in, name, value))
        log_line("the settings cannot be kept in %s", kept_in);
}
