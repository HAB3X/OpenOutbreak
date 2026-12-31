/* Where in the room each sound comes from, for surround. The disc's sounds know only a volume and a side; the place that the game works them out
   from is noted here for sound/around.h. What the game itself does and asks for stays the same. */
#include "camera.h"
#include "common.h"
#include "port/play/view.h"

void sound_heard_from(s32 placed, f32 right, f32 ahead);        /* platform/sound.c: whose sound it is comes after */
void sound_is_there(u32 sound);
void stream_is_there(s32 stream);
s32 game_play_bank_sound(s32 bank, s32 id, s32 unused, u32 volume, s32 side, s32 unused2, s32 flag);
s32 game_SdrSeReq(u32 sound, s8 volume, s8 side, s16 pitch, s8 flag);
s32 game_SdrSeChg(u32 sound, s8 volume, s8 side, s16 pitch);
s32 game_set_stream_channel_level(s32 stream, s32 volume);

/* view.c calls this for every sound with a place, just before the game plays or moves it: gViewMatrix is of the camera that the player looks through. */
void note_sound_place(const f32 *place) {
    static const f32 AT_THE_EAR = 100.0f;           /* so near the game gives it no side either */
    f32 seen[3];
    s32 i;

    for (i = 0; i < 3; i++) {
        seen[i] = place[0] * gViewMatrix.m[0][i] + place[1] * gViewMatrix.m[1][i] + place[2] * gViewMatrix.m[2][i] + gViewMatrix.m[3][i];
    }
    sound_heard_from(seen[0] * seen[0] + seen[1] * seen[1] + seen[2] * seen[2] > AT_THE_EAR * AT_THE_EAR, seen[0], -seen[2]);
}

s32 play_bank_sound(s32 bank, s32 id, s32 unused, u32 volume, s32 side, s32 unused2, s32 flag) {
    if (volume == (u32)-1) {
        sound_heard_from(0, 0.0f, 0.0f);            /* as its table has it: a menu's, or one without a place */
    }
    return game_play_bank_sound(bank, id, unused, volume, side, unused2, flag);
}

s32 SdrSeReq(u32 sound, s8 volume, s8 side, s16 pitch, s8 flag) {
    sound_is_there(sound);
    return game_SdrSeReq(sound, volume, side, pitch, flag);
}

s32 SdrSeChg(u32 sound, s8 volume, s8 side, s16 pitch) {
    sound_is_there(sound);
    return game_SdrSeChg(sound, volume, side, pitch);
}

/* Speech and a room's long sounds */
s32 set_stream_channel_level(s32 stream, s32 volume) {
    stream_is_there(stream);
    return game_set_stream_channel_level(stream, volume);
}
