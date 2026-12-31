// JUKEBOX, behind a row of SOUND in the title's OPTIONS: the game's music by name. What was playing before begins again when the page goes.
#include <stddef.h>
#include <stdio.h>

#include "../platform/port.h"
#include "../platform/tunes.h"
#include "../port/menus/pointer.h"
#include "pages.h"
#include "parts.h"

enum { MIDDLE_X = 320, HEADING_Y = 40, KEYS_X = 270, KEYS_Y = 416, KEYS_WIDTH = 500, HEADING_WIDTH = 224 };
enum { TOP = 68, WIDTH = 380, LINE = 30, SHOWN = 10, INSIDE = 10, AROUND_ROWS = 10, INDENT = 14, BAR_WIDTH = 4, BAR_IN = 20 };
static int32_t marked, first;

static Box row_box(int32_t i) { return (Box){MIDDLE_X - WIDTH / 2 + INSIDE, (float)(TOP + AROUND_ROWS + i * LINE + 1), WIDTH - INSIDE - BAR_IN - INSIDE, LINE - 2}; }

static void show_marked(void) {
    if (marked < first)
        first = marked;
    if (marked >= first + SHOWN)
        first = marked - SHOWN + 1;
}

static void mark(int32_t item) {
    if (item != marked)
        page_sound(SOUND_OF_MOVING);
    marked = item;
    show_marked();
}

static void open(void) {
    marked = first = 0;
    tunes_count();
}

static void press(uint16_t buttons) {
    if (buttons & PAD_CROSS) {
        tunes_leave();
        page_back();
    } else if (buttons & PAD_CIRCLE) {
        if (tune_playing() == marked)
            tune_stop();
        else
            tune_play(marked);
    } else if (buttons & (PAD_UP | PAD_DOWN)) {
        mark((marked + (buttons & PAD_UP ? tunes_count() - 1 : 1)) % tunes_count());
    } else if (buttons & (PAD_LEFT | PAD_RIGHT)) {
        int32_t to = marked + (buttons & PAD_LEFT ? -SHOWN : SHOWN);
        mark(to < 0 ? 0 : to >= tunes_count() ? tunes_count() - 1 : to);
    }
}

static void draw(void) {
    static const KeyHint to_play[] = {{"{up}{down} Select", 0}, {"{circle} Play", PAD_CIRCLE}, {"{cross} Back", PAD_CROSS}},
                         to_stop[] = {{"{up}{down} Select", 0}, {"{circle} Stop", PAD_CIRCLE}, {"{cross} Back", PAD_CROSS}};
    const float high = SHOWN * LINE;
    int32_t playing = tune_playing();
    part_heading("JUKEBOX", MIDDLE_X, HEADING_Y, HEADING_WIDTH);
    part_window((Box){MIDDLE_X - WIDTH / 2, TOP, WIDTH, high + 2 * AROUND_ROWS});
    for (int32_t i = first; i < first + SHOWN && i < tunes_count(); i++) {
        const Tune *tune = tune_at(i);
        Box box = row_box(i - first);
        float middle = box.y + box.height / 2;
        uint32_t colour = i == playing ? GREEN : i == marked ? LIGHT : PALE;
        char length[16];
        if (i == marked)
            part_lit_box(box, 1);
        draw_words(tune->name, box.x + INDENT, middle, WORDS_LEFT, &PLAIN_WORDS, colour, 1);
        snprintf(length, sizeof length, "%d:%02d", (int)tune->seconds / 60, (int)tune->seconds % 60);
        draw_words(length, box.x + box.width - INDENT, middle, WORDS_RIGHT, &PLAIN_WORDS, colour, 1);
    }
    // How far down the list this is
    Box way = {MIDDLE_X + WIDTH / 2 - BAR_IN, TOP + AROUND_ROWS, BAR_WIDTH, high};
    draw_box(way, 0, 0.5f);
    way.y += high * (float)first / (float)tunes_count();
    way.height = high * SHOWN / (float)tunes_count();
    draw_box(way, PALE, 0.8f);
    if (playing == marked)
        part_keys(to_stop, COUNT(to_stop), KEYS_X, KEYS_Y, KEYS_WIDTH);
    else
        part_keys(to_play, COUNT(to_play), KEYS_X, KEYS_Y, KEYS_WIDTH);
}

static void places(void) {
    for (int32_t i = first; i < first + SHOWN && i < tunes_count(); i++) {
        Box box = row_box(i - first);
        page_place(i, box.x, box.y, box.width, box.height, POINT_ROW, PAD_CIRCLE, 1);
        page_wheel(PAD_UP, PAD_DOWN);
    }
}

const Page jukebox_page = {"jukebox", MODE_MENU, open, press, NULL, draw, places, mark, NULL};
