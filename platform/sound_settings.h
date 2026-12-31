// What the player has set for the sound beyond the game's own two volumes: a volume for each kind of sound, the device it goes to, and surround.
// At first all of it leaves the game's sound as it is, and in original mode it always does.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "../sound/groups.h"

// Music and effects are the game's own settings (settings.h, OPTION_MUSIC and OPTION_EFFECTS). There "effects" is everything but the music; here each
// of the five stands alone. The game's side has the same order (port/menus/sound_levels.c).
typedef enum { LEVEL_MUSIC, LEVEL_EFFECTS, LEVEL_VOICES, LEVEL_MOVIES, LEVEL_MENUS, SOUND_LEVELS } SoundLevel;
enum { LOUDEST_LEVEL = 7 };                  // as the game counts them
void sound_set_level(SoundLevel which, int32_t level);
int32_t sound_level(SoundLevel which);
// How loud each group of sounds is to be, 0 to 1.
void sound_group_volumes(float volumes[GROUPS]);

// The name of the device to play on; empty for the system's own choice.
const char *sound_device_wanted(void);
// PLAIN_STEREO, SURROUND_5_1 or SURROUND_7_1 of sound/around.h. Mono is the game's own setting (OPTION_OUTPUT) and makes both sides alike.
int sound_surround_wanted(void);

// For platform/settings.c, as comfort.h has them. Null, or false, when the name is not one of these.
const char *sound_setting_values(const char *name);
const char *sound_setting_now(const char *name);
bool sound_setting(const char *name, const char *value);
