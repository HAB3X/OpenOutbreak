/* An item dropped on one partner is offered to that one. In the game the nearer partner answers every offer. Each partner looks round once a
   step, and marks there whether an offer is for him; only that mark is changed here, so all else in his mind is as it was. He still refuses for
   the game's own reasons. With people online an offer is for everybody, as the game has it. */
#include "options.h"
#include "object.h"
#include "game.h"
#include "port/play/carry.h"
#include "port/play/smart_partners.h"

extern DrawObjFull gPlayers[];
extern s32 gCharacterCount;
s32 get_session_mode_byte(void);
void game_func_00822520(DrawObjFull *partner);                  /* a partner's look round */

enum { HOLDS_OUT = 0x15, HELD_OUT = 10, NOT_MARKED = 0, MARKED = 1, TAKES_OFFER = 11, STARTS_WITHIN = 30 };

static DrawObjFull *meant;                                      /* null: whoever answers */
static s32 steps_left;                                          /* for the offer to begin */

void offer_is_for(s32 player) {
    meant = get_session_mode_byte() == 0 ? &gPlayers[player] : NULL;
    steps_left = STARTS_WITHIN;
}

/* Once a step: an offer that has ended was the last one meant for him. */
void watch_offer(void) {
    if (gPlayers[gGame.playerNo].motionKind == HOLDS_OUT) {
        steps_left = 0;
    } else if (steps_left-- <= 0) {
        meant = NULL;
    }
}

/* Another partner already comes for it. */
static s32 somebody_takes(DrawObjFull *partner) {
    s32 i;

    for (i = 1; i < gCharacterCount; i++) {
        if (&gPlayers[i] != partner && gPlayers[i].goal == TAKES_OFFER) {
            return 1;
        }
    }
    return 0;
}

void func_00822520(DrawObjFull *partner) {
    DrawObjFull *player = &gPlayers[0];         /* gGame.playerNo is the partner's own number just now */

    game_func_00822520(partner);
    smart_partner_looks(partner);
    if (meant == NULL || player->motionKind != HOLDS_OUT || player->act[2] != HELD_OUT) {
        return;
    }
    if (partner != meant) {
        if (partner->unk1080 == MARKED) {
            partner->unk1080 = NOT_MARKED;
        }
    } else if (partner->unk1080 == NOT_MARKED && player->room == partner->room && !somebody_takes(partner)) {
        partner->unk1080 = MARKED;
    }
}
