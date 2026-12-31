/* Partner Talk: how much the partners say. A line begins as on the disc, so that what hangs on it happens; one that nobody needs is then taken back before
   it is seen or heard. An answer to the player always comes, and so does a line that sets one of the scenario's marks, and all that others than the partners say. */
#include "object.h"
#include "options.h"
#include "game.h"
#include "enums/actor_type.h"
#include "speech_types.h"
#include "port/play/comfort.h"

extern DrawObjFull gPlayers[];
extern Speech D_00718B40[16];
extern u32 gTimerRunningBits[16];           /* the marks that lines and the scenario's scripts share */
s32 is_session_offline(void);
s32 game_Talk_StartSpeech(DrawObjFull *speaker);

enum { ANSWER = 2, SPEECHES = 16, MARKS = 16 };         /* DrawObjFull.talkPicked */

static s32 is_to_another_partner(const DrawObjFull *speaker) {
    return speaker->listenerIsNpc < 0 && speaker->listener >= 0 && speaker->listener != gGame.playerNo;
}

s32 Talk_StartSpeech(DrawObjFull *speaker) {
    s32 talk = comfort_now(COMFORT_PARTNER_TALK);
    s32 is_partner = speaker->type == ACTOR_TYPE_PLAYER && speaker->kind != gGame.playerNo && is_session_offline() == 1;
    s32 is_needed = speaker->talkPicked == ANSWER || (talk == TALK_LESS && !is_to_another_partner(speaker));
    u32 before[MARKS];
    u8 there[SPEECHES];
    s32 result, i;

    if (talk == TALK_NORMAL || !is_partner || is_needed) {
        return game_Talk_StartSpeech(speaker);
    }
    for (i = 0; i < MARKS; i++) {
        before[i] = gTimerRunningBits[i];
    }
    for (i = 0; i < SPEECHES; i++) {
        there[i] = D_00718B40[i].active != 0;
    }
    result = game_Talk_StartSpeech(speaker);
    for (i = 0; i < MARKS; i++) {
        if (before[i] != gTimerRunningBits[i]) {
            return result;
        }
    }
    for (i = 0; i < SPEECHES; i++) {
        if (!there[i] && D_00718B40[i].active != 0) {
            D_00718B40[i].active = 0;
            result = 0;
        }
    }
    return result;
}
