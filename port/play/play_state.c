/* What a running scenario is doing. */
#include "char_fire_held_weapon_f2.h"
#include "char_fire_held_weapon_f1_decls.h"
#include "options.h"
#include "object.h"
#include "game.h"
#include "inventory_ui_screen.h"
#include "task.h"
#include "input/character.h"
#include "input/mode.h"
#include "gamedecl.h"
#include "port/play/play.h"

extern void (*gFrameCallbacks[8])(void);
extern s32 gFrameCallbackCount;
extern MapView *gMapDefinition;
void GameTask_Run(Task *t);
void draw_message_screen(void);

/* GameState.state, as in the game's game_phases.h */
enum { GAME_PHASE_START, GAME_PHASE_PLAY_MESSAGE = 4, GAME_PHASE_SCENARIO_END = 12, GAME_PHASE_SHOW_RESULTS, GAME_PHASE_SCENARIO_INTRO };
enum { PAGE_NONE, PAGE_ITEMS, PAGE_MAP, PAGE_MESSAGE, PAGE_PAUSE, PAGE_SUSPEND };       /* Menu.open */

extern DrawObjFull gPlayers[];
s32 Player_CanOpenMap(DrawObjFull *p);
s32 Map_IsBlocked(s32 unused);
s32 Char_CanLoadWeapon(DrawObjFull *o, u8 slot);

/* Character.act: the action, its step, and how far that is */
enum { ACTION_MOVE = 1, ACTION_AIM, ACTION_HELD = 5, STEP_STANDS = 0, STEP_READY = 1, STEP_LOADS = 0x38, HELD_THROUGH_WINDOW = 11, HELD_FAST = 0xD7,
       LAST_STEP_ON_FOOT = 0xB };                               /* up to this one it stands, walks, runs, turns or backs away */
enum { TURNS_QUICKLY = 4, HEALTH_GONE = 3 };                    /* FireWeapon.flags; Character.condition */
enum { PHASE_PLAYING = 2, WALKING = 1, RUNNING = 3 };           /* GameState.state; Character.motionKind */

static s32 is_drawn(void (*drawing)(void)) {
    s32 i;

    for (i = 0; i < gFrameCallbackCount && i < 8; i++) {
        if (gFrameCallbacks[i] == drawing) {
            return 1;
        }
    }
    return 0;
}

/* From the first step of a scenario to the last of its results. Before and after, the game's program and its records are not there. */
s32 play_runs(void) {
    return tcb_w[4].state != TASK_FREE && tcb_w[4].fn == GameTask_Run && tcb_w[4].step == 1;
}

s32 play_mode(void) {
    switch (gGame.state) {
    case GAME_PHASE_START:
    case GAME_PHASE_PLAY_MESSAGE:
    case GAME_PHASE_SCENARIO_INTRO:
    case GAME_PHASE_SCENARIO_END:
        return MODE_SCENE;                      /* films and scenes, which START skips */
    case GAME_PHASE_SHOW_RESULTS:
        return MODE_MENU;
    }
    if (is_drawn(draw_message_screen)) {
        return MODE_SCENE;
    }
    switch (gMenu.open) {
    case PAGE_ITEMS:
        return inventory_has_pages() ? MODE_STATUS : MODE_ITEM;
    case PAGE_MAP:
        /* The map button held shows a quick map until it is let go: for the player that is still play. */
        return gMapDefinition->quick ? MODE_PLAY : MODE_MAP;
    case PAGE_PAUSE:
        return MODE_PAUSE;
    case PAGE_SUSPEND:
        return MODE_QUESTION;
    }
    return question_is_up() || script_holds_player() ? MODE_QUESTION : MODE_PLAY;
}

/* Which of the eight our character is, for the guide; one of the scenario's other people counts as the one it is made after. */
s32 port_player_character(void) { return play_runs() ? gPlayers[gGame.playerNo].character : -1; }

/* The game's own rule (Char_CheckQuickTurn), but for the buttons. */
static s32 can_turn_quickly(DrawObjFull *player) {
    return player->act[0] == ACTION_MOVE && player->act[1] <= LAST_STEP_ON_FOOT && (player->status & VER(0x98, 0x28)) == 0 && player->condition != HEALTH_GONE &&
           ((u16)player->weaponKind == 0 || (gWeapons[(u16)player->weaponKind].flags & TURNS_QUICKLY) != 0);
}

/* What input/remember.h needs to know of our character: CHARACTER_ bits, and above them how far its step is. */
s32 port_character(void) {
    DrawObjFull *player = &gPlayers[gGame.playerNo];
    s32 aims = player->act[0] == ACTION_AIM;
    s32 moves = player->act[0] == ACTION_MOVE && (player->motionKind == WALKING || player->motionKind == RUNNING);
    s32 is = 0;

    /* The game's own rule for the inventory and the map: the character stands, or does one of a few things. */
    if (gMenu.open == 0 && gGame.busyPlayer == 0 && Player_CanOpenMap(player) == 1) {
        is |= CHARACTER_CAN_OPEN;
    }
    if (aims || moves) {
        is |= CHARACTER_COULD_STAND;
    }
    if (aims && player->act[1] == STEP_READY) {
        is |= CHARACTER_IS_READY;
    }
    if (player->act[0] == ACTION_MOVE && player->act[1] == STEP_STANDS && player->handItem != 0 && Char_CanLoadWeapon(player, player->handItem)) {
        is |= CHARACTER_CAN_LOAD;
    }
    if (player->act[0] == ACTION_MOVE && player->act[1] == STEP_LOADS) {
        is |= CHARACTER_LOADS;
    }
    if (can_turn_quickly(player)) {
        is |= CHARACTER_CAN_TURN;
    }
    return is | player->act[2] << CHARACTER_STAGE;
}

/* For a controller's light: how our character is, from 0 for fine to 3 for the last strength; -1 out of play. */
s32 port_health(void) {
    return play_runs() && gGame.state == PHASE_PLAYING ? gPlayers[gGame.playerNo].condition : -1;
}

/* An enemy holds our character, and presses help it to get free. */
s32 port_is_grabbed(void) {
    DrawObjFull *player = &gPlayers[gGame.playerNo];

    if (!play_runs()) {
        return 0;
    }
    return player->act[0] == ACTION_HELD ||
           (player->act[0] == ACTION_MOVE && (player->act[1] == HELD_FAST || player->act[1] == HELD_FAST + 1));
}

/* Whether a hand can end the hold before it ends by itself. Every hold asks for 30 presses but the one through a window: that asks for 102, and
   the arm lets go sooner. At the last point of health the game lets nobody free. */
s32 struggling_helps(void) {
    DrawObjFull *player = &gPlayers[gGame.playerNo];

    return player->act[0] == ACTION_HELD && player->act[1] != HELD_THROUGH_WINDOW && player->hp > 1 && (player->struggle & 0x7F) != 0;
}

/* Whether SELECT would open the pause menu now, in a game that waits for nobody else (GamePhase_Playing). */
s32 port_can_pause(void) {
    return play_runs() && gGame.state == PHASE_PLAYING && get_session_mode_byte() == 0 && gGame.mapOpen == 0 && !Map_IsBlocked(1);
}
