#include "controls.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "text_file.h"

static const char SWITCH[] = ".switch";
static const char *const retired[] = {"inventory_close", "map_close", "pause_close", "pause_back", "pad_map_close", "walk_slowly"};
static bool file_was_damaged;
static bool known[ACTION_COUNT];                   // the actions whose keys the file gives

// ---- A line --------------------------------------------------------------------------------------------------------------------------------

// "E, Enter" as sources. A name nobody knows, or a key too many, costs only itself. False when none of the names is known: then `out` stays as
// it was, so that a slip of the finger does not leave an action without a key. No name at all is an answer: no key.
static bool read_sources(char *text, Source out[SOURCES_EACH]) {
    Source found[SOURCES_EACH] = {NO_SOURCE};
    int count = 0;
    bool any_name = false;
    for (char *part = text, *next; part; part = next) {
        next = strchr(part, ',');
        if (next)
            *next++ = '\0';
        part = text_file_trimmed(part);
        if (!*part)
            continue;
        any_name = true;
        Source source = source_named(part);
        if (source == NO_SOURCE)
            text_file_wrong("\"%.60s\" is not the name of a key; docs/CONTROLS.md has the names", part);
        else if (count == SOURCES_EACH)
            text_file_wrong("\"%.60s\" is one key too many: %d can be given", part, SOURCES_EACH);
        else
            found[count++] = source;
    }
    if (any_name && !count)
        return false;
    memcpy(out, found, sizeof found);
    return true;
}

static void read_yes_no(const char *text, bool *out) {
    if (strcasecmp(text, "on") == 0 || strcasecmp(text, "off") == 0)
        *out = strcasecmp(text, "on") == 0;
    else
        text_file_wrong("\"%.60s\" is neither on nor off", text);
}

static void read_speed(const char *text, int32_t *out) {
    char *end;
    long value = strtol(text, &end, 10);
    if (end == text || *end || value < LEAST_MOUSE_SPEED || value > MOST_MOUSE_SPEED)
        text_file_wrong("\"%.60s\" is not a number from %d to %d", text, LEAST_MOUSE_SPEED, MOST_MOUSE_SPEED);
    else
        *out = (int32_t)value;
}

static void read_rest(const char *text) {
    char *end;
    long value = strtol(text, &end, 10);
    if (end == text || *end || value < 0 || value > MOST_STICK_REST)
        text_file_wrong("\"%.60s\" is not a number from 0 to %d", text, MOST_STICK_REST);
    else
        controls.stick_rest = (int32_t)value;
}

static void read_mark(const char *text) {
    for (int i = 0; i < AIM_MARKS; i++)
        if (strcasecmp(text, aim_mark_names[i]) == 0) {
            controls.aim_mark = (AimMark)i;
            return;
        }
    text_file_wrong("\"%.60s\" is none of crosshair, laser, both and none", text);
}

static bool read_setting(const char *name, const char *value) {
    static const struct { const char *name; int32_t *speed; bool *yes_no; } settings[] = {
        {"mouse_speed", &controls.mouse_speed, NULL},
        {"mouse_speed_up_down", &controls.mouse_speed_up_down, NULL},
        {"controller_stick_speed", &controls.stick_speed, NULL},
        {"controller_light_bar", NULL, &controls.light_bar},
        {"mouse_upside_down", NULL, &controls.mouse_upside_down},
        {"mouse_raw", NULL, &controls.mouse_raw},
        {"mouse_acceleration", NULL, &controls.mouse_acceleration},
        {"aim_at_pointer", NULL, &controls.aims_at_pointer},
        {"controller_right_button_chooses", NULL, &controls.right_button_chooses},
        {"controller_start_pauses", NULL, &controls.start_pauses},
        {"pause_when_left", NULL, &controls.pause_when_left},
    };
    for (unsigned i = 0; i < sizeof settings / sizeof *settings; i++) {
        if (strcasecmp(settings[i].name, name) != 0)
            continue;
        if (settings[i].speed)
            read_speed(value, settings[i].speed);
        else
            read_yes_no(value, settings[i].yes_no);
        return true;
    }
    if (strcasecmp(name, "controller_dead_zone") == 0) {
        read_rest(value);
        return true;
    }
    if (strcasecmp(name, "aim_mark") == 0) {
        read_mark(value);
        return true;
    }
    for (unsigned i = 0; i < sizeof retired / sizeof *retired; i++) {
        size_t length = strlen(retired[i]);
        if (strncasecmp(retired[i], name, length) == 0 && (!name[length] || strcasecmp(name + length, SWITCH) == 0))
            return true;                            // from an older file
    }
    return false;
}

// Whether a later line gives the same thing again
static bool comes_again(const char *name, const char *rest) {
    size_t length = strlen(name);
    for (const char *line = rest; line; line = strchr(line, '\n')) {
        line += strspn(line, " \t\r\n");
        if (strncasecmp(line, name, length) == 0 && line[length + strspn(line + length, " \t")] == '=')
            return true;
    }
    return false;
}

// "name = value", and what follows in the file. `known` is set for an action whose keys the file gives.
static void read_line(char *text, const char *rest) {
    char *equals = strchr(text, '=');
    if (!equals) {
        text_file_wrong("there is no = between a name and its keys");
        return;
    }
    *equals = '\0';
    char *name = text_file_trimmed(text), *value = text_file_trimmed(equals + 1);
    if (*name && comes_again(name, rest))
        text_file_wrong("\"%.60s\" comes again further down, and the last one counts", name);
    if (read_setting(name, value))
        return;
    size_t length = strlen(name), ending = sizeof SWITCH - 1;
    bool is_switch = length > ending && strcasecmp(name + length - ending, SWITCH) == 0;
    if (is_switch)
        name[length - ending] = '\0';
    int action = action_named(name);
    if (action < 0) {
        text_file_wrong("\"%.60s\" is nothing that can be changed", name);
    } else if (!is_switch) {
        known[action] = read_sources(value, controls.sources[action]);
    } else if (!actions[action].held) {
        text_file_wrong("\"%.60s\" cannot be a switch", name);
    } else {
        read_yes_no(value, &controls.switched[action]);
    }
}

// ---- The file -------------------------------------------------------------------------------------------------------------------------------

// An older file does not know every action. One it leaves out has its first keys, except those the player has given to something else.
static void keep_apart(void) {
    for (int i = 0; i < ACTION_COUNT; i++)
        for (int k = 0; k < SOURCES_EACH && !known[i]; k++) {
            int other = controls_other_action(i, controls.sources[i][k]);
            if (other >= 0 && known[other])
                controls.sources[i][k] = NO_SOURCE;
        }
    // A file of 0.5.0 has the weapons on the wheel alone, which moves the camera in third person now
    int next = action_named("weapon_next");
    Source z = source_named("Z");
    if (known[next] && controls.sources[next][0] == source_named("Wheel Down") && !controls.sources[next][1]) {
        controls.sources[next][1] = z;
        if (controls_other_action(next, z) >= 0)
            controls.sources[next][1] = NO_SOURCE;
    }
}

bool controls_read(const char *path, void (*say)(const char *line)) {
    controls_reset();
    memset(known, 0, sizeof known);
    if (!text_file_read(path, "controls", read_line, say, &file_was_damaged))
        return false;
    keep_apart();
    return true;
}

static void write_all(FILE *file) {
    char room[64];
    fputs("# Controls: action = keys, with commas between them. docs/CONTROLS.md has the names. A line left out has its first keys.\n"
          "# NAME.switch = on: one press starts it and the next ends it.\n\n", file);
    for (int i = 0; i < ACTION_COUNT; i++) {
        if (actions[i].special == CLOSES)
            continue;                                            // it has the keys of what it closes
        fprintf(file, "%s =", actions[i].name);
        const char *between = " ";
        for (int k = 0; k < SOURCES_EACH; k++)
            if (controls.sources[i][k] != NO_SOURCE) {
                fprintf(file, "%s%s", between, source_name(controls.sources[i][k], room, sizeof room));
                between = ", ";
            }
        fputs("\n", file);
        if (actions[i].held)
            fprintf(file, "%s%s = %s\n", actions[i].name, SWITCH, controls.switched[i] ? "on" : "off");
    }
    fprintf(file, "\n# A controller's lower button chooses and acts, its right one goes back and runs; on: the other way round, as on the Japanese disc\n"
                  "controller_right_button_chooses = %s\n", controls.right_button_chooses ? "on" : "off");
    fprintf(file, "\n# In play a controller's START opens the pause menu and SELECT the inventory; off: the other way round, as on the PS2\n"
                  "controller_start_pauses = %s\n", controls.start_pauses ? "on" : "off");
    fprintf(file, "\n# How fast the right stick turns your own camera, 100 is normal; how far a stick moves before it counts, 0 to 50\n"
                  "controller_stick_speed = %d\ncontroller_dead_zone = %d\n# A controller's light shows how you are: green, yellow, red\ncontroller_light_bar = %s\n",
            (int)controls.stick_speed, (int)controls.stick_rest, controls.light_bar ? "on" : "off");
    fprintf(file, "\n# In a game for one, the pause menu opens when you go to another window or your controller comes off\npause_when_left = %s\n",
            controls.pause_when_left ? "on" : "off");
    fprintf(file, "\n# How fast the mouse aims, 100 is normal; upside down: pushing it away aims lower\nmouse_speed = %d\n"
                  "mouse_speed_up_down = %d\nmouse_upside_down = %s\n",
            (int)controls.mouse_speed, (int)controls.mouse_speed_up_down, controls.mouse_upside_down ? "on" : "off");
    fprintf(file, "\n# While you play: the mouse's own motion; off: with the speed your system gives it\nmouse_raw = %s\n"
                  "# A quick hand aims further than a slow one\nmouse_acceleration = %s\n",
            controls.mouse_raw ? "on" : "off", controls.mouse_acceleration ? "on" : "off");
    fprintf(file, "\n# With the weapon ready your character turns to a pointer that the mouse moves; its mark: crosshair, laser, both, none\n"
                  "aim_at_pointer = %s\naim_mark = %s\n", controls.aims_at_pointer ? "on" : "off", aim_mark_names[controls.aim_mark]);
}

bool controls_write(const char *path) {
    FILE *file = tmpfile();
    if (!file)
        return false;
    write_all(file);
    long size = ftell(file);
    char *text = size > 0 ? malloc((size_t)size) : NULL;
    rewind(file);
    bool good = text && fread(text, 1, (size_t)size, file) == (size_t)size;
    fclose(file);
    good = good && text_file_replace(path, text, (size_t)size, file_was_damaged);
    free(text);
    if (good)
        file_was_damaged = false;
    return good;
}
