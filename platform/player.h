// The player at the PC: what the game's controller reads comes from here.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "../input/pad.h"

typedef struct PlayerSettings {
    const char *controls_file;       // null: the first keys, kept nowhere
    bool original;                   // the game as the disc has it: no pointer, and nothing but its own controller
} PlayerSettings;
extern PlayerSettings player_settings;

void player_start(void);
// The player has changed `controls` on a page of the game: keeps them in the file.
void player_controls_changed(void);
// Ends the program at the end of this step, as its key does.
void player_quits(void);
bool player_plays_original(void);
bool player_is_at_ps2_server(void);           // among people who play on a PS2: nothing that would give this player an edge over them
// The same, and the program starts again: for original mode.
void player_restarts(void);
bool player_wants_restart(void);
// The key for fast forward is held, in play.
bool player_goes_fast(void);
// Once for each time the game reads its controller, 30 times a second.
PadInput player_input(void);
// The player has gone to another window or lost the controller; and has come back to the window.
void player_leaves(void);
void player_is_back(void);
// The game's own keyboard is up: what is typed goes to input/typing.h as well.
bool player_is_typing(void);
// What a key is called on the player's keyboard, or a button on the controller used last (input/sources.h has the numbers).
const char *player_source_name(uint16_t source);
