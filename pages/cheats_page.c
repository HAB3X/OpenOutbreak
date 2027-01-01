// CHEATS: at the left the groups, at the right what each has, with its code beside it, and at the bottom the line for typing. What is written narrows the list down;
// picking something that needs a choice writes its code, and the list shows the choices. Play is seen behind it.
#include <stdio.h>
#include <string.h>

#include "../input/typing.h"
#include "../platform/cheats.h"
#include "../platform/port.h"
#include "../port/menus/pointer.h"
#include "pages.h"
#include "parts.h"

enum { MIDDLE_X = 320, HEADING_Y = 36, HEADING_WIDTH = 224, KEYS_Y = 420, KEYS_WIDTH = 592 };
enum { TOP = 62, NAMES_WIDTH = 104, NAME_HIGH = 26, LINE = 30, ROWS_WIDTH = 404, BETWEEN = 8, INSIDE = 10, INDENT = 10, STATE_IN = 34, CODE_IN = 60, SHOWN = 8,
       WIDTH = NAMES_WIDTH + BETWEEN + ROWS_WIDTH + 2 * INSIDE, LEFT = MIDDLE_X - WIDTH / 2, HIGH = SHOWN * LINE + 2 * INSIDE, SAID_Y = TOP + HIGH + 16,
       FIELD_Y = TOP + HIGH + 32, FIELD_HIGH = 28 };
enum { LONGEST = 60, REMEMBERED = 12, BLINK = 16 };
enum { KEY_ENTER = 40, KEY_ESCAPE = 41, KEY_BACKSPACE = 42, KEY_TAB = 43, KEY_RIGHT = 79, KEY_LEFT = 80, KEY_DOWN = 81, KEY_UP = 82, KEY_ENTER_OF_NUMBERS = 88 };       // as USB counts them
static const WordsLook SMALL = {{.letters = LETTERS_TEXT, .colour = {0xFF, 0xFF, 0xFF, 0x80}}, 0.85f};

static char typed[LONGEST + 1], before[REMEMBERED][LONGEST + 1];
static int32_t before_count, before_at;      // before_at: which of the earlier lines is shown; before_count for none
static int32_t group, marked, first, row_count;
static CheatMatch rows[MOST_CHEAT_MATCHES];
static bool said_something;
static bool is_marked;                       // the whole line: the next letter takes its place
static bool leaves;                          // Escape: in the step after, so that the same press does not open PAUSE
static char offered[LONGEST + 1];            // what Tab puts in place of a line that was not understood

static void find_rows(void) {
    row_count = marked = first = 0;
    if (typed[0]) {
        row_count = cheat_matches(typed, rows);
        return;
    }
    for (int32_t i = 0; i < CHEATS; i++)
        if ((int32_t)cheat_rows[i].group == group) {
            rows[row_count] = (CheatMatch){.cheat = (Cheat)i, .which = -1};
            snprintf(rows[row_count].name, sizeof rows->name, "%s", cheat_rows[i].name);
            snprintf(rows[row_count++].code, sizeof rows->code, "%s", cheat_rows[i].code);
        }
}

static void write_line(const char *text) {
    snprintf(typed, sizeof typed, "%s", text);
    find_rows();
}

static void turn_to(int32_t to) {
    group = (to + CHEAT_GROUPS) % CHEAT_GROUPS;
    write_line("");
    page_sound(SOUND_OF_MOVING);
}

static void mark(int32_t item) {
    if (item < 0 || item >= row_count)
        return;
    if (item != marked)
        page_sound(SOUND_OF_MOVING);
    marked = item;
    if (marked < first)
        first = marked;
    if (marked >= first + SHOWN)
        first = marked - SHOWN + 1;
}

static void remember(void) {
    if (!typed[0] || (before_count && strcmp(before[before_count - 1], typed) == 0)) {
        before_at = before_count;
        return;
    }
    if (before_count == REMEMBERED)
        memmove(before[0], before[1], sizeof before[0] * (REMEMBERED - 1));
    else
        before_count++;
    memcpy(before[before_count - 1], typed, sizeof typed);
    before_at = before_count;
}

static bool has_looks(int32_t row) {
    int32_t now;
    return row < row_count && cheat_looks(&rows[row], &now) > 1;
}

// Left and right: the look of the enemy that is lit, else the page
static void left_or_right(int32_t by) {
    if (!has_looks(marked)) {
        turn_to(group + by);
        return;
    }
    cheat_turn_look(&rows[marked], by);
    page_sound(SOUND_OF_MOVING);
}

static bool needs_choice(const CheatMatch *m) { return cheat_has_choices(cheat_rows[m->cheat].kind) && m->which < 0; }

static void complete(const CheatMatch *m) {
    char text[LONGEST + 1];
    snprintf(text, sizeof text, "%s%s", m->code, needs_choice(m) ? " " : "");
    write_line(text);
}

// The row that is lit
static void pick(void) {
    if (marked >= row_count)
        return;
    CheatMatch match = rows[marked];
    page_sound(SOUND_OF_CHOOSING);
    if (needs_choice(&match)) {
        complete(&match);
        return;
    }
    cheat_do(&match, 0);
    leaves = cheat_leaves();
    said_something = true;
}

// A line that ends behind a code, "goto ", waits for a row; so does one while the arrows walk through the list
static bool row_is_meant(void) { return !typed[0] || marked > 0 || (row_count && typed[strlen(typed) - 1] == ' '); }

static void enter(void) {
    if (row_is_meant()) {
        remember();
        pick();
        return;
    }
    remember();
    bool done = cheat_do_typed(typed, marked < row_count ? &rows[marked] : NULL);
    leaves = done && cheat_leaves();
    page_sound(done ? SOUND_OF_CHOOSING : SOUND_OF_GOING_BACK);
    said_something = true;
    if (done) {
        write_line("");
        return;
    }
    is_marked = true;
    snprintf(offered, sizeof offered, "%s", cheat_offered());
}

static void leave(void) { leaves = true; }

static void step(void) {
    if (!leaves)
        return;
    leaves = false;
    typing_goes_to(NULL);
    page_back();
}

// Up on the first row brings back what was written before
static void up_or_down(int32_t by) {
    bool earlier = by < 0 && marked == 0 && before_at > 0, later = by > 0 && before_at < before_count;
    if (!earlier && !later) {
        mark(marked + by);
        return;
    }
    before_at += by;
    write_line(before_at < before_count ? before[before_at] : "");
}

static void key(uint16_t source, uint32_t character) {
    bool was_marked = is_marked, writes = character >= ' ' && character <= '~' && character != '`' && character != '~';
    if (source != KEY_ENTER && source != KEY_ENTER_OF_NUMBERS)
        said_something = is_marked = false;
    if (was_marked && writes)
        write_line("");
    size_t length = strlen(typed);
    switch (source) {
    case KEY_ENTER: case KEY_ENTER_OF_NUMBERS:
        enter();
        return;
    case KEY_ESCAPE:
        typed[0] ? write_line("") : leave();
        return;
    case KEY_TAB:
        if (was_marked && offered[0])
            write_line(offered);
        else if (marked < row_count)
            complete(&rows[marked]);
        return;
    case KEY_UP: case KEY_DOWN:
        up_or_down(source == KEY_UP ? -1 : 1);
        return;
    case KEY_LEFT: case KEY_RIGHT:
        left_or_right(source == KEY_LEFT ? -1 : 1);
        return;
    case KEY_BACKSPACE:
        if (length)
            typed[length - 1] = '\0';
        break;
    default:
        if (!writes || length >= LONGEST)
            return;
        typed[length] = (char)character;
        typed[length + 1] = '\0';
    }
    find_rows();
}

static void open(void) {
    before_at = before_count;
    said_something = is_marked = leaves = false;
    write_line("");
    typing_goes_to(key);
}

// A controller's; the keyboard writes
static void press(uint16_t buttons) {
    if (buttons & PAD_CROSS)
        typed[0] ? write_line("") : leave();
    else if (buttons & (PAD_UP | PAD_DOWN))
        mark(marked + (buttons & PAD_UP ? -1 : 1));
    else if (buttons & (PAD_LEFT | PAD_RIGHT))
        left_or_right(buttons & PAD_LEFT ? -1 : 1);
    else if (buttons & (PAD_L1 | PAD_R1))
        turn_to(group + (buttons & PAD_L1 ? -1 : 1));
    else if (buttons & PAD_CIRCLE)
        pick();
}

// ---- How it looks ---------------------------------------------------------------------------------------------------------------------------------------------------------------

static Box name_box(int32_t i) { return (Box){LEFT, (float)(TOP + INSIDE + i * LINE + (LINE - NAME_HIGH) / 2), NAMES_WIDTH, NAME_HIGH}; }
static Box window_box(void) { return (Box){LEFT + NAMES_WIDTH + BETWEEN, TOP, ROWS_WIDTH + 2 * INSIDE, HIGH}; }
static Box row_box(int32_t i) { return (Box){window_box().x + INSIDE, (float)(TOP + INSIDE + i * LINE + 1), ROWS_WIDTH, LINE - 2}; }

static void draw_row(int32_t i) {
    const CheatMatch *m = &rows[first + i];
    Box box = row_box(i);
    float middle = box.y + box.height / 2, right = box.x + box.width;
    bool lit = first + i == marked;
    if (lit)
        part_lit_box(box, 1);
    draw_words(m->name, box.x + INDENT, middle, WORDS_LEFT, &PLAIN_WORDS, lit ? LIGHT : PALE, 1);
    if (cheat_rows[m->cheat].kind == IS_SWITCH)
        draw_words(cheat_is_on(m->cheat) ? "On" : "Off", right - STATE_IN, middle, WORDS_CENTRE, &PLAIN_WORDS, cheat_is_on(m->cheat) ? GREEN : lit ? LIGHT : PALE, 1);
    int32_t look, looks = cheat_looks(m, &look);
    if (looks > 1) {
        char text[40];
        snprintf(text, sizeof text, lit ? "{left} Version %d of %d {right}" : "%d versions", lit ? (int)look + 1 : (int)looks, (int)looks);
        draw_words(text, right - CODE_IN, middle, WORDS_RIGHT, &SMALL, lit ? LIGHT : PALE, lit ? 1 : 0.85f);
    }
    if (m->which < 0)
        draw_words(m->code, right - CODE_IN, middle, WORDS_RIGHT, &SMALL, lit ? LIGHT : PALE, 0.85f);
}

static void draw(void) {
    const KeyHint keys[] = {{"{circle} OK", PAD_CIRCLE}, has_looks(marked) ? (KeyHint){"{left}{right} Version", PAD_RIGHT} : (KeyHint){"{left}{right} Page", PAD_R1},
                            {"{cross} Back", PAD_CROSS}};
    draw_box((Box){-640, 0, 1920, 448}, 0x000008, 0.35f);
    part_heading("CHEATS", MIDDLE_X, HEADING_Y, HEADING_WIDTH);
    part_window(window_box());
    for (int32_t i = 0; i < SHOWN && first + i < row_count; i++)
        draw_row(i);
    for (int32_t i = 0; i < CHEAT_GROUPS; i++) {
        Box box = name_box(i);
        bool lit = i == group && !typed[0];
        if (lit)
            part_plate(box, WHITE, 1);
        else
            part_box(box, 1);
        draw_words(cheat_group_names[i], box.x + box.width / 2, box.y + box.height / 2, WORDS_CENTRE, &PLAIN_WORDS, lit ? LIGHT : PALE, 1);
    }
    draw_words(said_something ? cheat_said() : marked < row_count ? cheat_rows[rows[marked].cheat].help : "Nothing like that", MIDDLE_X, SAID_Y, WORDS_CENTRE, &PLAIN_WORDS, said_something ? LIGHT : PALE, 1);
    Box field = {LEFT, FIELD_Y, WIDTH, FIELD_HIGH};
    part_box(field, 1);
    float middle = field.y + field.height / 2, end = field.x + INDENT + words_width(typed, &PLAIN_WORDS);
    if (is_marked)
        draw_box((Box){field.x + INDENT - 3, field.y + 4, words_width(typed, &PLAIN_WORDS) + 6, field.height - 8}, 0x3850A0, 1);
    if (typed[0])
        draw_words(typed, field.x + INDENT, middle, WORDS_LEFT, &PLAIN_WORDS, LIGHT, 1);
    else
        draw_words("Type a code", field.x + INDENT + 8, middle, WORDS_LEFT, &PLAIN_WORDS, DIM, 0.7f);
    if (game_step() / BLINK % 2 == 0)
        draw_box((Box){end + 2, field.y + 6, 2, field.height - 12}, LIGHT, 1);
    part_keys(keys, 3, MIDDLE_X, KEYS_Y, KEYS_WIDTH);
}

static void places(void) {
    for (int32_t i = 0; i < CHEAT_GROUPS; i++) {
        Box box = name_box(i);
        int32_t away = i - group;
        if (away || typed[0])
            page_place(0, box.x, box.y, box.width, box.height, POINT_BUTTON, away < 0 ? PAD_L1 : PAD_R1, away < 0 ? -away : away ? away : CHEAT_GROUPS);
    }
    for (int32_t i = 0; i < SHOWN && first + i < row_count; i++) {
        Box box = row_box(i);
        page_place(first + i, box.x, box.y, box.width, box.height, POINT_ROW, PAD_CIRCLE, 1);
        page_wheel(PAD_UP, PAD_DOWN);
    }
}

const Page cheats_page = {"cheats", MODE_TYPING, open, press, step, draw, places, mark, NULL};
