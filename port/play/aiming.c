/* The mouse aims: the character turns with it while a weapon is held ready. */
#include "options.h"
#include "object.h"
#include "game.h"
#include "gamedecl.h"
#include "port/play/play.h"

extern DrawObjFull gPlayers[];

enum { ACTION_AIM = 2, STEP_READY = 1 };        /* Character.act: Char_StepReadyWeapon runs in this step */

s32 port_is_aiming(void) {
    DrawObjFull *player = &gPlayers[gGame.playerNo];

    return play_runs() && player->act[0] == ACTION_AIM && player->act[1] == STEP_READY;
}

/* For the testers: which way our character looks, 0x10000 a full turn, and the step it is in. */
s32 port_player_heading(void) {
    return play_runs() ? gPlayers[gGame.playerNo].rot[1] & 0xFFFF : -1;
}

s32 port_player_act(void) {
    u8 *act = (u8 *)gPlayers[gGame.playerNo].act;

    return play_runs() ? act[0] << 8 | act[1] : -1;
}

/* To the right, 0x10000 a full turn. The game's own turn to the right takes from the heading too. */
void port_turn_player(s32 turn) {
    gPlayers[gGame.playerNo].rot[1] -= turn;
}
