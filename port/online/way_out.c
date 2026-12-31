/* The main loop asks before every step whether to go back to the menus. The game as it was sold always answers no; here it is the way out of a match
   with a step that did not end (platform/way_out.c). What follows is the original's: return_to_front_end stops the sound and clears the game's work. */
#include "common.h"
#include "port/online/match.h"

extern u8 D_003065C2[];                   /* 1: the game is played online */
void leave_online_session(void);

s32 constant_zero_leaf_1AF5C0(void) {
    if (!port_was_left()) {
        return 0;
    }
    port_match_end();
    leave_online_session();
    D_003065C2[0] = 0;
    return 1;
}
