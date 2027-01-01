/* Partners walk round the player and round each other. The game's own let their way lead straight through people, and only the push of two bodies that touch keeps them
   apart: of all who touch somebody it takes the one who is deepest in him and ahead, so in a narrow place they stand in each other. Here the stick that a partner pushes
   is turned aside in time, one who is on the way to where somebody stands stops short of him, and two who are in each other all the same step apart. Nothing of this in
   original mode, and nothing online. */
#include "game.h"
#include "gamedecl.h"
#include "object.h"
#include "port/menus/menus.h"
#include "port/play/more_players.h"
#include "port/play/smart_partners.h"

extern DrawObjFull gPlayers[];
extern s32 gCharacterCount;
s32 get_session_mode_byte(void);
u16 get_yaw_between_points(const f32 *from, const f32 *to);
void Partner_SetGoal(DrawObjFull *partner, u16 goal);
void Partner_SetAction(DrawObjFull *partner, u16 step);
void game_Actors_UpdatePushing(void);

enum { SIDEWAYS = 0x4000 };                                     /* a quarter turn */
static const f32 SPACE = 200.0f, CLOSE = 120.0f;                /* a character is about 100 wide */
static const f32 SHOULDERS = 62.0f, A_STEP = 5.0f, A_FLOOR = 100.0f;

static s32 is_allowed(void) { return our_pages_open() && get_session_mode_byte() == 0; }

/* The others have a reason to be close: they help somebody, bring something, fight */
static s32 is_about(const DrawObjFull *partner) { return partner->goal >= GOAL_WAIT && partner->goal <= GOAL_FIND_PLAYER; }

/* Turns him aside from one person. 1: that one is in his way, and he has done something about it */
static s32 goes_round(DrawObjFull *partner, const DrawObjFull *other) {
    f32 apart = ground_between(partner->pos, other->pos);
    s16 off = get_yaw_between_points(partner->pos, other->pos) - partner->wantHeading;

    if (apart >= SPACE || off >= SIDEWAYS || off <= -SIDEWAYS) {
        return 0;                                               /* not ahead */
    }
    if (ground_between(partner->goalPos, other->pos) < CLOSE && (other->kind == gGame.playerNo || other->ctrl.lmag == 0)) {
        partner->ctrl.lmag = 0;
        Partner_SetGoal(partner, GOAL_CHOOSE);
        Partner_SetAction(partner, 0);
        return 1;
    }
    /* The nearer, the further aside, up to straight past him; he stays on the side where he is */
    partner->ctrl.langle += (s16)((off >= 0 ? off - SIDEWAYS : off + SIDEWAYS) * (apart > CLOSE ? (SPACE - apart) / (SPACE - CLOSE) : 1.0f));
    return 1;
}

/* After the partner's moves of this step: the player first, and of the others the nearest who is in the way */
void partner_gives_room(DrawObjFull *partner) {
    const DrawObjFull *nearest = NULL;
    s32 i;

    if (!is_allowed() || !is_about(partner) || partner->ctrl.lmag == 0) {
        return;
    }
    if (gPlayers[gGame.playerNo].hp > 0 && gPlayers[gGame.playerNo].room == partner->room && goes_round(partner, &gPlayers[gGame.playerNo])) {
        return;
    }
    for (i = 0; i < gCharacterCount; i++) {
        const DrawObjFull *other = &gPlayers[i];
        s16 off = get_yaw_between_points(partner->pos, other->pos) - partner->wantHeading;

        if (other != partner && i != gGame.playerNo && other->active && other->hp > 0 && other->room == partner->room && off < SIDEWAYS && off > -SIDEWAYS &&
            (nearest == NULL || ground_between(partner->pos, other->pos) < ground_between(partner->pos, nearest->pos))) {
            nearest = other;
        }
    }
    if (nearest != NULL) {
        goes_round(partner, nearest);
    }
}

static s32 stands_free(const DrawObjFull *o) { return o->active && o->visible && o->hp > 0 && o->act[0] == ACTION_FREE; }

/* Away from the other, a little each step, as the game's own push moves somebody: its walls come after it */
static void steps_away(DrawObjFull *partner, const DrawObjFull *other, f32 by) {
    f32 x = partner->pos[0] - other->pos[0], z = partner->pos[2] - other->pos[2], apart = ground_between(partner->pos, other->pos);

    if (apart < 1.0f) {                                         /* in the same spot: each has a side of his own */
        x = partner->kind & 1 ? 1.0f : -1.0f;
        z = partner->kind & 2 ? 1.0f : -1.0f;
        apart = 1.4f;
    }
    partner->pos[0] += x / apart * by;
    partner->pos[2] += z / apart * by;
}

void Actors_UpdatePushing(void) {
    s32 i, j;

    game_Actors_UpdatePushing();
    if (!is_allowed() || gGame.msgPlaying != 0) {
        return;
    }
    for (i = 0; i < gCharacterCount; i++) {
        for (j = i + 1; j < gCharacterCount; j++) {
            DrawObjFull *a = &gPlayers[i], *b = &gPlayers[j];
            s32 a_moves = i != gGame.playerNo && is_about(a), b_moves = j != gGame.playerNo && is_about(b);
            f32 gap, height = a->pos[1] - b->pos[1];

            if (!stands_free(a) || !stands_free(b) || a->room != b->room || height > A_FLOOR || height < -A_FLOOR || (!a_moves && !b_moves) ||
                (gap = SHOULDERS - ground_between(a->pos, b->pos)) <= 0.0f) {
                continue;
            }
            gap = gap < A_STEP ? gap : A_STEP;
            gap *= a_moves && b_moves ? 0.5f : 1.0f;
            if (a_moves) {
                steps_away(a, b, gap);
            }
            if (b_moves) {
                steps_away(b, a, gap);
            }
        }
    }
}
