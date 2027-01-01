// NETWORK PLAY: host a room or join one. The third row is the name that the others see.
#include <stddef.h>
#include <string.h>

#include "../platform/port.h"
#include "../platform/settings.h"
#include "../port/menus/pointer.h"
#include "online_parts.h"
#include "pages.h"
#include "written_line.h"

enum { MIDDLE_X = 320, HEADING_Y = 40, KEYS_Y = 420, ROWS_Y = 168, ROWS_WIDTH = 288, APART = 44, ROW_HIGH = 34, INDENT = 16 };
enum { ROW_JOIN, ROW_HOST, ROW_NAME, ROWS };
static const char *const names[ROWS] = {"Join", "Host", "Name"};
static int32_t marked;

static void open(void) { marked = ROW_JOIN; }
static Box row_box(int32_t i) { return (Box){MIDDLE_X - ROWS_WIDTH / 2, (float)(ROWS_Y + i * APART), ROWS_WIDTH, ROW_HIGH}; }

static void mark(int32_t item) {
    if (item != marked)
        page_sound(SOUND_OF_MOVING);
    marked = item;
}

static void named(const char *text) {
    if (text[strspn(text, " ")])
        settings_keep("player_name", text + strspn(text, " "));
}

static void press(uint16_t buttons) {
    if (buttons & PAD_CROSS) {
        rooms_leave_all();
        page_back();
    } else if (buttons & (PAD_UP | PAD_DOWN)) {
        mark((marked + (buttons & PAD_UP ? ROWS - 1 : 1)) % ROWS);
    } else if (buttons & PAD_CIRCLE) {
        page_sound(SOUND_OF_CHOOSING);
        if (marked == ROW_NAME)
            written_line_ask(&(WrittenLine){"NAME", settings.player_name, sizeof settings.player_name - 1, named, false, NULL});
        else
            page_open(marked == ROW_JOIN ? PAGE_JOIN : PAGE_HOST);
    }
}

static void draw(void) {
    static const KeyHint keys[] = {{"{up}{down} Select", 0}, {"{circle} OK", PAD_CIRCLE}, {"{cross} Back", PAD_CROSS}};
    online_backdrop(THE_TITLE);
    part_heading("NETWORK PLAY", MIDDLE_X, HEADING_Y, 320);
    for (int32_t i = 0; i < ROWS; i++) {
        Box box = row_box(i);
        float middle = box.y + box.height / 2;
        bool lit = i == marked;
        part_row(box, lit);
        if (i != ROW_NAME) {
            draw_words(names[i], MIDDLE_X, middle, WORDS_CENTRE, &PLAIN_WORDS, lit ? LIGHT : PALE, 1);
            continue;
        }
        draw_words(names[i], box.x + INDENT, middle, WORDS_LEFT, &PLAIN_WORDS, lit ? LIGHT : DIM, 1);
        draw_fitted(settings.player_name, box.x + box.width - INDENT, middle, box.width - 2 * INDENT - words_width(names[i], &PLAIN_WORDS) - 16, WORDS_RIGHT, &PLAIN_WORDS, lit ? LIGHT : PALE);
    }
    part_keys(keys, COUNT(keys), MIDDLE_X, KEYS_Y, 480);
}

static void places(void) {
    for (int32_t i = 0; i < ROWS; i++) {
        Box box = row_box(i);
        page_place(i, box.x, box.y, box.width, box.height, POINT_ROW, PAD_CIRCLE, 1);
    }
}

const Page network_page = {"network", MODE_MENU, open, press, NULL, draw, places, mark, NULL};
