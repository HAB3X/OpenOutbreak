/* The game's lines in English. platform/english.c answers; docs/ENGLISH.md explains. */
#ifndef PORT_TEXT_LINES_H
#define PORT_TEXT_LINES_H

#include "common.h"

char *english_line(char *line);         /* the line itself when it has no English, or the disc's own text shows */
char **english_list(char **lines);      /* a message: lines up to a null */
s32 english_shows(void);
s32 prompts_are_ours(void);              /* the signs of buttons name what the player has: always, except in original mode */
void english_scene(char *sound);         /* the scene whose captions come now, by its sound file; null for none */
char *english_spoken(char *line, s32 speaker, s32 voice);                      /* a line with the words that this voice says */
char *english_speech(const u8 *drawn, s32 *x, s32 y, s32 size, u8 *alpha);     /* speech.c */
const char *whole_speech(void);         /* of the last answer of english_speech: the line when all of it is said */

#endif
