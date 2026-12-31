/* Each volume of OPTIONS stands alone. On the disc "effects" is everything but the music, and in File 2 the music's volume turns down the short
   sounds as well. So the game plays all of it in full, and platform/sound_settings.c makes each kind of sound as loud as the player wants it.
   With both at their loudest, as they are at first, the game is asked for exactly what the disc asks for. */
#include "common.h"

enum { LEVEL_MUSIC, LEVEL_EFFECTS };            /* platform/sound_settings.h */
enum { LOUDEST = 7 };
s32 sound_level_is_ours(s32 which, s32 level);  /* false in original mode */
void game_apply_bgm_volume(s32 volume);
void game_apply_se_volume(s32 volume);

void apply_bgm_volume(s32 volume) { game_apply_bgm_volume(sound_level_is_ours(LEVEL_MUSIC, volume) ? LOUDEST : volume); }

void apply_se_volume(s32 volume) { game_apply_se_volume(sound_level_is_ours(LEVEL_EFFECTS, volume) ? LOUDEST : volume); }
