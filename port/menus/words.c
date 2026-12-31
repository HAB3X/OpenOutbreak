/* How wide the menus' words are, and where they were drawn. */
#include "port/menus/menus.h"
#include "port/text/lines.h"

/* Of the words that are drawn: the English ones when they show. */
s32 text_width(const char *text, s32 size) {
    s32 bytes = 0;

    text = english_line((char *)text);
    while (*text != '\0') {
        if (text[0] == '<' && text[1] == 'C') {
            text += 4;
        } else {
            bytes++;
            text++;
        }
    }
    return bytes * size / 2;
}

void point_words(s32 x, s32 y, s32 width, s32 height, s32 kind, s32 click) {
    enum { AROUND = 3 };
    DrawnPlace p;

    if (drawn_place(x, y, width, height, &p)) {
        point_place(0, p.x - AROUND, p.y - AROUND, p.width + 2 * AROUND, p.height + 2 * AROUND, kind, click, 1);
    }
}
