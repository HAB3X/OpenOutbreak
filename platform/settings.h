// What the player has set for the whole program, kept in one text file that can be changed by hand: docs/SETTINGS.md. The picture's settings are in
// drawing/picture_settings.h; this file knows the names of all of them.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "prompt.h"

typedef struct Settings {
    bool english;                    // false: the text of the player's disc
    bool skip_intro;                 // no logos before the title
    bool unlock_everything;          // the menus offer all there is: port/menus/unlock_everything.c
    bool original;                   // everything as on the disc, as --original; read at the start
    char player_name[20];            // what others see online
    char custom_rules[180];           // the numbers that were last chosen under CUSTOM: platform/kept_rules.c
    char rule_sets[1800];            // and the sets that have a name: "NAME=100 50 ...;NAME=..."
    char servers[2700];              // "NAME=ADDRESS;NAME=ADDRESS": pages/server_rooms.c
    bool older_graphics;             // a test: Vulkan is used as on a card that has only its first version
    PromptLook prompts;              // how the name of a key looks
} Settings;
extern Settings settings;

// The settings that the game itself has, and keeps in its save. A PC player's count from the moment they are set, saved game or not: so they stand in our file
// too and go before the save's. The game's side has the same order (port/menus/game_options.c).
typedef enum { OPTION_BRIGHTNESS, OPTION_MUSIC, OPTION_EFFECTS, OPTION_OUTPUT, OPTION_VIBRATION, OPTION_LAYOUT, GAME_OPTIONS } GameOption;
enum { NOT_SET = -1 };
int32_t settings_game_option(GameOption which);              // NOT_SET until the player, or a save, has said it
void settings_keep_game_option(GameOption which, int32_t value);

// Sets one thing by its name, as in the file or after --setting. False when there is no such name or value.
bool settings_set(const char *name, const char *value);
bool settings_know(const char *name);        // whether there is a setting of this name
// What one is now, as settings_set takes it.
void settings_value(const char *name, char *to, size_t room);
// Sets one and keeps it in the file that settings_read was given, on its own line; everything else in the file stays. For the pages of OPTIONS.
void settings_keep(const char *name, const char *value);
// Reads the file. What it does not name yet is added at its end, and a file that is not there is made. A line that is wrong stays, with a remark.
void settings_read(const char *path);
