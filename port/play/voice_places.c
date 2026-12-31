/* Where the other players of a match stand, for VOICE CHAT: platform/voice_chat.c has their voices. */
#include "camera.h"
#include "game.h"
#include "object.h"
#include "port/play/play.h"
#include "input/mode.h"

extern DrawObjFull gPlayers[];
extern s8 gCharacterCount;
f32 flvecCalcDistance(const void *a, const void *b);
void voice_is_at(s32 number, s32 is_here, f32 away, f32 right, f32 ahead);

/* Only in play: in scenes and while a scenario loads or ends nobody stands anywhere, and everybody is heard alike. */
void port_tell_voice_places(void) {
    const DrawObjFull *me = &gPlayers[gGame.playerNo];
    s32 i;

    if (!play_runs() || play_mode() == MODE_SCENE || play_mode() == MODE_MENU) {
        return;
    }
    for (i = 0; i < gCharacterCount; i++) {
        const DrawObjFull *him = &gPlayers[i];
        f32 x = him->pos[0] - me->pos[0], y = him->pos[1] - me->pos[1], z = him->pos[2] - me->pos[2];
        f32 right = x * gViewMatrix.m[0][0] + y * gViewMatrix.m[1][0] + z * gViewMatrix.m[2][0];
        f32 back = x * gViewMatrix.m[0][2] + y * gViewMatrix.m[1][2] + z * gViewMatrix.m[2][2];

        if (i != gGame.playerNo) {
            voice_is_at(i, him->room == me->room, flvecCalcDistance(me->pos, him->pos), right, -back);
        }
    }
}
