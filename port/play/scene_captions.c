/* Which version of a scene plays. Some scenes have a sound file for each character, and the same captions in all of them, though the actors say
   other things. The game finds the sound file by a scene's two numbers and its version; the captions ask for the same one here. */
#include "common.h"
#include "game.h"
#include "message.h"
#include "port/text/lines.h"

extern char D_0070D868[];               /* the pattern of such a key, "%02d_%02d_%d" */
char *find_demo_stream_name(char *key);
void game_MsgPlay_StartDueCues(void);
int sprintf(char *to, const char *pattern, ...);

void MsgPlay_StartDueCues(void) {
    char key[32];

    sprintf(key, D_0070D868, gMsgWorkPtr->a, gMsgWorkPtr->b, gMsgWorkPtr->who);
    english_scene(find_demo_stream_name(key));
    game_MsgPlay_StartDueCues();
}
