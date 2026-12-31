/* Where text is drawn (drawn_text.c). */
#ifndef PORT_TEXT_DRAWN_TEXT_H
#define PORT_TEXT_DRAWN_TEXT_H

#include "common.h"

typedef struct DrawnBox { s16 left, top, right, bottom; } DrawnBox;
typedef struct DrawnText { s32 from, x, y, size; } DrawnText;

void begin_drawn_text(DrawnText *t, s32 x, s32 y, s32 size);
void end_drawn_line(DrawnText *t, const char *on_disc, const char *shown);      /* one line, or some under each other, in one piece */
void end_drawn_parts(DrawnText *t, const char *on_disc);                       /* in pieces that were noted by themselves */
void next_line_is_moved(s32 by);          /* the next line stands so many dots right of the disc's place, by which the mouse finds it */

#endif
