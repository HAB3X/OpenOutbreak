/* Notes where a line of text is drawn, and where the disc's own line would be: drawing/drawn_places.c, which the mouse asks. */
#include "system.h"
#include "drawlist.h"
#include "port/text/drawn_text.h"

extern DrawList gDrawList;
s32 text_begins(void);                                              /* drawing/drawn_places.c */
void text_ends(s32 from, const DrawnBox *on_disc, const DrawnBox *here);

/* How wide the longest line is, and how high all of them. Marks such as <p1> and <c0> take no room. */
static void measure(const char *text, s32 size, s32 *width, s32 *height) {
    s32 bytes = 0;

    *width = 0;
    *height = size;
    for (; *text != '\0'; text++) {
        if (*text == '\n') {
            bytes = 0;
            *height += size;
        } else if (text[0] == '<' && text[1] != '\0' && text[2] != '\0' && text[3] == '>') {
            text += 3;
        } else {
            bytes++;
            if (bytes * size / 2 > *width) {
                *width = bytes * size / 2;
            }
        }
    }
}

static DrawnBox box_of(const char *text, s32 x, s32 y, s32 size) {
    DrawnBox box;
    s32 width;
    s32 height;

    measure(text, size, &width, &height);
    box.left = x;
    box.top = y;
    box.right = x + width;
    box.bottom = y + height;
    return box;
}

void begin_drawn_text(DrawnText *t, s32 x, s32 y, s32 size) {
    t->from = text_begins();
    t->x = x;
    t->y = y;
    t->size = size;
}

static s32 sMovedBy;

void next_line_is_moved(s32 by) { sMovedBy = by; }

void end_drawn_line(DrawnText *t, const char *on_disc, const char *shown) {
    DrawnBox disc = box_of(on_disc, t->x - sMovedBy, t->y, t->size);
    DrawnBox here = box_of(shown, t->x, t->y, t->size);

    sMovedBy = 0;
    if (gDrawList.color >> 24 != 0) {
        text_ends(t->from, &disc, &here);
    }
}

void end_drawn_parts(DrawnText *t, const char *on_disc) {
    enum { MIDDLE = 320 };
    DrawnBox disc = box_of(on_disc, t->x, t->y, t->size);
    s32 half = (disc.right - disc.left) / 2;

    if (on_disc[0] == '<' && on_disc[1] == 'p' && on_disc[2] != '0') {
        disc.left = MIDDLE - half;
        disc.right = MIDDLE + half;
    }
    text_ends(t->from, &disc, NULL);
}
