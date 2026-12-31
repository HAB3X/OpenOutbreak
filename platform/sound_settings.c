#include "sound_settings.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "player.h"
#include "port.h"
#include "sound_output.h"

static int32_t levels[SOUND_LEVELS] = {LOUDEST_LEVEL, LOUDEST_LEVEL, LOUDEST_LEVEL, LOUDEST_LEVEL, LOUDEST_LEVEL};
// Music and effects are named among the game's own options.
static const char *const level_names[SOUND_LEVELS] = {[LEVEL_VOICES] = "voices_volume", [LEVEL_MOVIES] = "movies_volume", [LEVEL_MENUS] = "menus_volume"};

// ---- Volumes ------------------------------------------------------------------------------------------------------------------------------------

void sound_set_level(SoundLevel which, int32_t level) {
    levels[which] = level;
    sound_settings_changed();
}

int32_t sound_level(SoundLevel which) { return levels[which]; }

void sound_group_volumes(float volumes[GROUPS]) {
    static const SoundLevel level_of[GROUPS] = {
        [GROUP_MUSIC] = LEVEL_MUSIC, [GROUP_SCENES] = LEVEL_EFFECTS, [GROUP_SPEECH] = LEVEL_VOICES, [GROUP_MENUS] = LEVEL_MENUS, [GROUP_EFFECTS] = LEVEL_EFFECTS,
        [GROUP_VOICES] = LEVEL_VOICES, [GROUP_WEAPONS] = LEVEL_EFFECTS, [GROUP_ENEMIES] = LEVEL_EFFECTS, [GROUP_MOVIES] = LEVEL_MOVIES,
    };
    for (int g = 0; g < GROUPS; g++)
        volumes[g] = player_settings.original ? 1 : (float)levels[level_of[g]] / LOUDEST_LEVEL;       // the game's own steps
}

// The game tells how loud its two settings are. False in original mode, where the game sees to them itself.
int32_t GAME_CALL g_sound_level_is_ours(int32_t which, int32_t level);
int32_t GAME_CALL g_sound_level_is_ours(int32_t which, int32_t level) {
    if (player_settings.original)
        return false;
    sound_set_level((SoundLevel)which, level);
    return true;
}

// ---- Where it goes ------------------------------------------------------------------------------------------------------------------------------

enum { LONGEST_NAME = 128 };
static const char OF_SYSTEM[] = "default";
static char device[LONGEST_NAME];
static const struct { const char *name; int channels; } surrounds[] = {{"off", PLAIN_STEREO}, {"5.1", SURROUND_5_1}, {"7.1", SURROUND_7_1}};
static unsigned surround;

const char *sound_device_wanted(void) { return player_settings.original ? "" : device; }
int sound_surround_wanted(void) { return player_settings.original ? PLAIN_STEREO : surrounds[surround].channels; }

static bool set_surround(const char *value) {
    for (unsigned i = 0; i < COUNT(surrounds); i++)
        if (strcasecmp(surrounds[i].name, value) == 0) {
            surround = i;
            sound_settings_changed();
            return true;
        }
    return false;
}

static bool set_device(const char *value) {
    if (!*value || strlen(value) >= sizeof device)
        return false;
    snprintf(device, sizeof device, "%s", strcasecmp(value, OF_SYSTEM) == 0 ? "" : value);
    sound_settings_changed();
    return true;
}

static bool is_device(const char *name) { return strcasecmp(name, "sound_device") == 0; }
static bool is_surround(const char *name) { return strcasecmp(name, "surround") == 0; }

// ---- By name ------------------------------------------------------------------------------------------------------------------------------------

static int level_named(const char *name) {
    int i = 0;
    while (i < SOUND_LEVELS && !(level_names[i] && strcasecmp(level_names[i], name) == 0))
        i++;
    return i;
}

const char *sound_setting_values(const char *name) {
    return level_named(name) < SOUND_LEVELS ? "0 to 7" : is_device(name) ? "default or a device's name" : is_surround(name) ? "off, 5.1 or 7.1" : NULL;
}

const char *sound_setting_now(const char *name) {
    static char number[4];
    if (is_device(name))
        return device[0] ? device : OF_SYSTEM;
    if (is_surround(name))
        return surrounds[surround].name;
    int level = level_named(name);
    if (level == SOUND_LEVELS)
        return NULL;
    snprintf(number, sizeof number, "%d", (int)levels[level]);
    return number;
}

bool sound_setting(const char *name, const char *value) {
    if (is_device(name))
        return set_device(value);
    if (is_surround(name))
        return set_surround(value);
    int level = level_named(name);
    if (level == SOUND_LEVELS || value[0] < '0' || value[0] > '0' + LOUDEST_LEVEL || value[1])
        return false;
    sound_set_level((SoundLevel)level, value[0] - '0');
    return true;
}
