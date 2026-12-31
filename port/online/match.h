/* What the game's side of a match asks our side for (network/game_calls.c). */
#include "common.h"

enum { MATCH_NONE, MATCH_JOINING, MATCH_READY, MATCH_FAILED };
enum { MATCH_PLAYERS, MATCH_ME, MATCH_SCENARIO, MATCH_FILE, MATCH_DIFFICULTY, MATCH_CHARACTER, MATCH_COSTUME, MATCH_MODEL };

s32 port_match_look(void);
s32 port_match_value(s32 which);
void port_match_went(s32 time, u32 points, u32 cameThrough);
void port_match_end(void);
s32 port_was_left(void);          /* once, after a step that did not end was left */
