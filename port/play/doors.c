/* When our character goes from room to room: Door Speed lets that time pass sooner (platform/speed.c). Every step of it is played, so the partners come along,
   the enemies move on and the scenario's clock counts as on the disc. */
#include "options.h"
#include "object.h"
#include "game.h"
#include "inventory_ui_screen.h"
#include "gamedecl.h"
#include "port/play/play.h"

extern DrawObjFull gPlayers[];
s32 get_session_mode_byte(void);

enum { PHASE_PLAYING = 2, PHASE_CHANGES_ROOM = 3 };     /* GameState.state */
enum { AT_A_DOOR = 0x10000 };                           /* DrawObjFull.flags: every step on the way through a door or in a lift sets it */

/* Nobody else shares this game's time. */
s32 port_plays_alone(void) { return play_runs() && get_session_mode_byte() != 1; }

s32 port_goes_through_door(void) {
    if (!port_plays_alone()) {
        return 0;
    }
    return gGame.state == PHASE_CHANGES_ROOM ||
           (gGame.state == PHASE_PLAYING && gMenu.open == 0 && (gPlayers[gGame.playerNo].flags & AT_A_DOOR) != 0);
}
