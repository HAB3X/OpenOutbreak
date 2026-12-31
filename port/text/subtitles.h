/* The words under a scene and what the characters say, as large as the player wants and on a dark ground (subtitles.c). */
#ifndef PORT_TEXT_SUBTITLES_H
#define PORT_TEXT_SUBTITLES_H

#include "common.h"

/* Keeps a line for draw_subtitles. `whole`: the same line when all of it shows, as speech comes letter by letter. Answers 0 when the player wants nothing changed: then
   the game draws it as always. */
s32 keep_subtitle(s32 y, s32 size, const char *text, const char *whole, u8 alpha);
void draw_subtitles(void);

#endif
