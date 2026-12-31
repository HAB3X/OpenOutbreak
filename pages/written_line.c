#include "written_line.h"

#include <string.h>

#include "../input/pad.h"
#include "../input/typing.h"
#include "../platform/port.h"
#include "pages.h"
#include "parts.h"

enum { MOST = 80, MIDDLE_X = 320, TOP = 172, WIDTH = 440, HEIGHT = 104, INSIDE = 24 };
enum { KEY_ENTER = 40, KEY_ESCAPE = 41, KEY_BACKSPACE = 42, KEY_ENTER_OF_NUMBERS = 88 };       // as USB counts them
static const WordsLook NOTE = {{.letters = LETTERS_TEXT, .colour = {0xFF, 0xFF, 0xFF, 0x80}, .edge = {0x04, 0x04, 0x10, 0x60}}, 0.8f};
static bool up;
static WrittenLine line;
static char text[MOST + 1];

static void close_line(bool taken) {
    up = false;
    typing_goes_to(NULL);
    page_sound(taken ? SOUND_OF_CHOOSING : SOUND_OF_GOING_BACK);
    if (taken) {
        char given[MOST + 1];                // the next line may be asked for while this one is handed on
        memcpy(given, text, sizeof given);
        line.written(given);
        memset(given, 0, sizeof given);
    }
    if (!up)
        memset(text, 0, sizeof text);
}

static void key(uint16_t source, uint32_t character) {
    size_t count = strlen(text);
    if (source == KEY_ENTER || source == KEY_ENTER_OF_NUMBERS)
        close_line(true);
    else if (source == KEY_ESCAPE)
        close_line(false);
    else if (source == KEY_BACKSPACE && count)
        text[count - 1] = '\0';
    else if (character >= ' ' && character <= '~' && count < (size_t)line.most) {
        text[count] = (char)character;
        text[count + 1] = '\0';
    }
}

void written_line_ask(const WrittenLine *asked) {
    line = *asked;
    line.most = line.most < MOST ? line.most : MOST;
    memset(text, 0, sizeof text);
    strncpy(text, line.first ? line.first : "", (size_t)line.most);
    up = true;
    typing_goes_to(key);
}

bool written_line_is_up(void) { return up; }

void written_line_press(uint16_t buttons) {
    if (buttons & (PAD_CIRCLE | PAD_START))
        close_line(true);
    else if (buttons & PAD_CROSS)
        close_line(false);
}

void written_line_draw(void) {
    enum { BLINK = 16 };
    if (!up)
        return;
    Box box = {MIDDLE_X - WIDTH / 2, TOP, WIDTH, HEIGHT + (line.note ? 30 : 0)}, field = {box.x + INSIDE, box.y + 50, WIDTH - 2 * INSIDE, ROW_HEIGHT};
    draw_box((Box){-640, 0, 1920, 448}, 0x000008, 0.55f);
    part_plate((Box){box.x + 4, box.y + 4, box.width - 8, box.height - 8}, 0x101828, 1);      // the window alone lets the page show through
    draw_box((Box){box.x + 10, box.y + 8, box.width - 20, box.height - 16}, 0x040818, 1);
    part_window(box);
    draw_words(line.heading, MIDDLE_X, box.y + 26, WORDS_CENTRE, &HEADING_WORDS, LIGHT, 1);
    part_lit_box(field, 1);
    if (line.note)
        draw_words(line.note, MIDDLE_X, box.y + box.height - 24, WORDS_CENTRE, &NOTE, PALE, 1);
    // The end of a long line is what is being written
    char stars[MOST + 1];
    memset(stars, 0, sizeof stars);
    memset(stars, '*', strlen(text));
    const char *shown = line.hidden ? stars : text;
    while (words_width(shown, &PLAIN_WORDS) > field.width - 24)
        shown++;
    draw_words(shown, field.x + 10, field.y + field.height / 2, WORDS_LEFT, &PLAIN_WORDS, LIGHT, 1);
    if (game_step() / BLINK % 2 == 0)
        draw_box((Box){field.x + 12 + words_width(shown, &PLAIN_WORDS), field.y + 6, 2, field.height - 12}, LIGHT, 1);
}
