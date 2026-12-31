/* Lines that stay until they can be read: lingering.c. */
#ifndef PORT_TEXT_LINGERING_H
#define PORT_TEXT_LINGERING_H

#include "common.h"
#include "object.h"

s32 count_letters(const char *text);
s32 is_caption(const u8 *text);         /* the game draws its list now, and this is a scene's line in it */
/* The game draws a speech; both answer how bright the line is to be. `text`, and from where, is what shows of it by now. */
/* `id` is the disc's line, `letters` how many the whole of it has, `leaving` whether the game has begun to fade it, `voice` its number. */
u8 lingering_speech(s32 x, s32 y, s32 size, const char *text, const u8 *id, s32 letters, DrawObjFull *speaker, s32 leaving, s32 voice, u8 alpha);
/* `text` of a caption is the game's own, in its list. */
u8 lingering_caption(s32 x, s32 y, s32 size, const char *english, const u8 *text, u8 alpha);

#endif
