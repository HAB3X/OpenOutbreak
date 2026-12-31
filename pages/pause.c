// PAUSE: five boxes in the middle of the room, as DIFFICULTY has them.
#include <stddef.h>

#include "../network/match.h"
#include "../platform/port.h"
#include "../port/menus/pointer.h"
#include "pages.h"
#include "parts.h"
#include "question.h"

enum { RESUME, OPTIONS, CONTROLS, PHOTO, QUIT, ROWS };
enum { MIDDLE_X = 320, HEADING_Y = 104, FIRST_ROW = 152, APART = 40, WIDTH = 256, KEYS_Y = 416 };
static const char *const names[ROWS] = {"Resume", "Options", "Controls", "Photo Mode", "Quit to Menu"};
static int32_t marked;

// Online the game goes on behind the pause, so there is nothing that stands still.
static bool is_there(int32_t row) { return row != PHOTO || !match_is_on(); }
static int32_t row_after(int32_t row, int32_t by) {
    do
        row = (row + by + ROWS) % ROWS;
    while (!is_there(row));
    return row;
}

static void quit_answered(bool yes) {
    if (yes)
        pages_leave(PAGES_QUIT_PLAY);
}
static const Question quit = {"Quit to the main menu?", "Unsaved progress will be lost.", "Yes", "No", 0, false, quit_answered};

static void open(void) { marked = RESUME; }

static Box row_box(int32_t row) {
    int32_t place = row > PHOTO && !is_there(PHOTO) ? row - 1 : row;
    return (Box){MIDDLE_X - WIDTH / 2, (float)(FIRST_ROW + place * APART), WIDTH, ROW_HEIGHT};
}

static void mark(int32_t item) {
    if (question_is_up()) {
        question_mark(item);
        return;
    }
    if (item != marked)
        page_sound(SOUND_OF_MOVING);
    marked = item;
}

static void choose(void) {
    if (marked == RESUME) {
        page_back();
        return;
    }
    page_sound(SOUND_OF_CHOOSING);
    if (marked == OPTIONS || marked == CONTROLS || marked == PHOTO)
        page_open(marked == OPTIONS ? PAGE_OPTIONS : marked == PHOTO ? PAGE_PHOTO : PAGE_CONTROLS);
    else
        question_ask(&quit);
}

static void press(uint16_t buttons) {
    if (question_is_up())
        question_press(buttons);
    else if (buttons & (PAD_CROSS | PAD_SELECT | PAD_START))        // back, and the keys that opened it
        page_back();
    else if (buttons & PAD_CIRCLE)
        choose();
    else if (buttons & (PAD_UP | PAD_DOWN))
        mark(row_after(marked, buttons & PAD_UP ? -1 : 1));
}

static void draw(void) {
    static const KeyHint keys[] = {{"{up}{down} Select", 0}, {"{circle} OK", PAD_CIRCLE}, {"{cross} Back", PAD_CROSS}};
    part_heading("PAUSE", MIDDLE_X, HEADING_Y, 256);
    if (question_is_up()) {
        question_draw();
        return;
    }
    for (int32_t i = 0; i < ROWS; i++) {
        Box box = row_box(i);
        if (!is_there(i))
            continue;
        (i == marked ? part_lit_box : part_box)(box, 1);
        draw_words(names[i], MIDDLE_X, box.y + box.height / 2, WORDS_CENTRE, &PLAIN_WORDS, i == marked ? LIGHT : PALE, 1);
    }
    part_keys(keys, COUNT(keys), MIDDLE_X, KEYS_Y, 560);
}

static void places(void) {
    if (question_is_up()) {
        question_places();
        return;
    }
    for (int32_t i = 0; i < ROWS; i++) {
        Box box = row_box(i);
        if (is_there(i))
            page_place(i, box.x, box.y, box.width, box.height, POINT_ROW, PAD_CIRCLE, 1);
    }
}

const Page pause_page = {"pause", MODE_PAUSE, open, press, NULL, draw, places, mark, NULL};
