/* Partners walk round the player. The game's own let their way lead straight through him, and only the push of two bodies that touch keeps them apart: with
   a camera close behind the character they are in the picture all the time. Here the stick that such a partner pushes is turned aside in time, and one who
   is on the way to where the player stands stops short of him. Nothing of this in original mode, and nothing online. */
#include "game.h"
#include "gamedecl.h"
#include "object.h"
#include "port/menus/menus.h"
#include "port/play/smart_partners.h"

extern DrawObjFull gPlayers[];
s32 get_session_mode_byte(void);
u16 get_yaw_between_points(const f32 *from, const f32 *to);
void Partner_SetGoal(DrawObjFull *partner, u16 goal);
void Partner_SetAction(DrawObjFull *partner, u16 step);

enum { SIDEWAYS = 0x4000 };                                     /* a quarter turn */
static const f32 SPACE = 200.0f, CLOSE = 120.0f;                /* a character is about 100 wide */

/* The others have a reason to be close: they help him, bring him something, fight */
static s32 only_walks(const DrawObjFull *partner) {
    return partner->goal >= GOAL_WAIT && partner->goal <= GOAL_FIND_PLAYER && partner->ctrl.lmag != 0;
}

/* After the partner's moves of this step */
void partner_gives_room(DrawObjFull *partner) {
    DrawObjFull *player = &gPlayers[gGame.playerNo];
    f32 apart = ground_between(partner->pos, player->pos);
    s16 off;

    if (!our_pages_open() || get_session_mode_byte() != 0 || player->hp <= 0 || partner->room != player->room || apart >= SPACE || !only_walks(partner)) {
        return;
    }
    off = get_yaw_between_points(partner->pos, player->pos) - partner->wantHeading;
    if (off >= SIDEWAYS || off <= -SIDEWAYS) {
        return;                                                 /* he is not ahead */
    }
    if (ground_between(partner->goalPos, player->pos) < CLOSE) {
        partner->ctrl.lmag = 0;
        Partner_SetGoal(partner, GOAL_CHOOSE);
        Partner_SetAction(partner, 0);
        return;
    }
    /* The nearer, the further aside, up to straight past him; he stays on the side where he is */
    partner->ctrl.langle += (s16)((off >= 0 ? off - SIDEWAYS : off + SIDEWAYS) * (apart > CLOSE ? (SPACE - apart) / (SPACE - CLOSE) : 1.0f));
}
