// OPTIONS: at the left the categories as the buttons of PAUSE, at the right the rows of the one that is open. A change shows at once in the room behind.
// LIGHTING, PICTURE, MOUSE and CONTROLLER, each behind a row, are the same without categories. The first two stand in a corner, because there the room is what one looks at.
#include <math.h>
#include <stddef.h>
#include <stdio.h>

#include "../drawing/renderer.h"
#include "../platform/port.h"
#include "../port/menus/pointer.h"
#include "option_rows.h"
#include "pages.h"
#include "parts.h"
#include "question.h"
#include "resolution.h"

enum { MIDDLE_X = 320, HEADING_Y = 40, KEYS_Y = 416, KEYS_WIDTH = 500, KEYS_X = 270, HEADING_WIDTH = 224 };
enum { TOP = 68, NAMES_WIDTH = 128, NAME_HIGH = 26, LINE = 30, ROWS_WIDTH = 326, BETWEEN = 8, INSIDE = 10, AROUND_ROWS = 10, INDENT = 10, VALUE_END = 11, VALUE_REACH = 67, WIDE_REACH = 98,
       SLIDER_WIDTH = 108, FROM_THE_SIDE = 20, CORNER_BOTTOM = 396 };
enum { DRAG_WHOLE = 1000 };

static int32_t category, row, row_behind;             // row_behind: of OPTIONS, while a page behind one of its rows is up

static const OptionCategory *alone(void) {
    switch (page_on_top()) {
    case PAGE_LIGHTING: return &lighting_options;
    case PAGE_PICTURE: return &picture_options;
    case PAGE_ON_SCREEN: return &on_screen_options;
    case PAGE_AIMING: return &aiming_options;
    case PAGE_MOUSE: return &mouse_options;
    case PAGE_CONTROLLER: return &controller_options;
    case PAGE_VOICE_CHAT: return &voice_options;
    default: return NULL;
    }
}
static bool stands_alone(void) { return alone() != NULL; }
static bool is_in_corner(void) { return page_on_top() == PAGE_LIGHTING || page_on_top() == PAGE_PICTURE; }
static const OptionCategory *shown(void) { return stands_alone() ? alone() : &option_categories[category]; }

// The rows that are there now: some depend on the graphics card.
static const OptionRow *row_at(int32_t wanted) {
    for (int32_t i = 0; i < shown()->count; i++) {
        const OptionRow *r = &shown()->rows[i];
        if (option_is_there(r) && !wanted--)
            return r;
    }
    return NULL;
}

static int32_t rows_of(const OptionCategory *of) {
    int32_t count = 0;
    for (int32_t i = 0; i < of->count; i++)
        count += option_is_there(&of->rows[i]);
    return count;
}
static int32_t row_count(void) { return rows_of(shown()); }

// The window is as high as the longest category needs.
static int32_t most_rows(void) {
    int32_t most = CATEGORIES;
    for (int32_t i = 0; i < CATEGORIES; i++)
        most = rows_of(&option_categories[i]) > most ? rows_of(&option_categories[i]) : most;
    return most;
}

// ---- What a key does ---------------------------------------------------------------------------------------------------------------------------------------

static void turn_to(int32_t to) {
    category = (to + CATEGORIES) % CATEGORIES;
    row = 0;
    page_sound(SOUND_OF_MOVING);
}

static const OptionRow *to_keep;             // the row whose change is asked about, and what it was before
static int32_t value_before;

static void keep_answered(bool yes) {
    if (!yes)
        option_set(to_keep, value_before);
}

static void set(const OptionRow *r, int32_t value) {
    static const Question keep = {"Keep This Setting?", NULL, "Yes", "No", 10, false, keep_answered};
    if (value == option_value(r))
        return;
    to_keep = r;
    value_before = option_value(r);
    option_set(r, value);
    if (r->asks_to_keep)
        question_ask(&keep);
    page_sound(SOUND_OF_MOVING);
}

// A choice goes round, a slider stops at its ends.
static void change(int32_t by) {
    const OptionRow *r = row_at(row);
    if (option_leads_away(r))
        return;
    int32_t last = option_last(r), before = option_value(r), to = before;
    if (!option_words(r)) {
        to += by;
        set(r, to < 0 ? 0 : to > last ? last : to);
        return;
    }
    // A value that cannot be had now, such as Custom before anything was put together, is passed over
    do {
        to = (to + by + last + 1) % (last + 1);
        set(r, to);
    } while (to != before && option_value(r) == before && !question_is_up());
}

static void mark(int32_t item) {
    if (question_is_up()) {
        question_mark(item);
        return;
    }
    if (item != row)
        page_sound(SOUND_OF_MOVING);
    row = item;
}

static void reset_answered(bool yes) {
    if (yes)
        options_reset(shown());
}

static void ask_reset(void) {
    static Question reset;
    reset = (Question){shown()->reset, NULL, "Yes", "No", 0, false, reset_answered};
    question_ask(&reset);
}

static void leave(void) {
    if (stands_alone())
        row = row_behind;
    page_back();
}

// Its last value is lit and is the player's own to put together
static bool last_leads_away(const OptionRow *r) { return r->last_opens && option_value(r) == option_last(r); }

static void lead_away(const OptionRow *r) {
    page_sound(SOUND_OF_CHOOSING);
    if (r->opens || r->last_opens)
        page_open((PageName)(r->opens ? r->opens : r->last_opens));
    else
        pages_leave((PagesEnd)r->leaves);
}

static void press(uint16_t buttons) {
    if (question_is_up())
        question_press(buttons);
    else if (buttons & PAD_CROSS)
        leave();
    else if (buttons & PAD_CIRCLE && (option_leads_away(row_at(row)) || last_leads_away(row_at(row))))
        lead_away(row_at(row));
    else if (buttons & PAD_SELECT)
        ask_reset();
    else if (buttons & (PAD_L1 | PAD_R1) && !stands_alone())
        turn_to(category + (buttons & PAD_L1 ? -1 : 1));
    else if (buttons & (PAD_UP | PAD_DOWN))
        mark((row + (buttons & PAD_UP ? row_count() - 1 : 1)) % row_count());
    else if (buttons & (PAD_LEFT | PAD_RIGHT))
        change(buttons & PAD_LEFT ? -1 : 1);
    else if (buttons & PAD_CIRCLE && option_words(row_at(row)))
        change(1);
}

static void drag(int32_t item, int32_t part) {
    const OptionRow *r = row_at(item);
    row = item;
    set(r, (part * r->steps + DRAG_WHOLE / 2) / DRAG_WHOLE);
}

static void open(void) {
    row = category = 0;
    resolution_forget_choice();
}
static void open_alone(void) {
    row_behind = row;
    row = 0;
}

// ---- How it looks ------------------------------------------------------------------------------------------------------------------------------------------

static Box whole_box(void) {
    float width = (stands_alone() ? 0 : NAMES_WIDTH + BETWEEN) + ROWS_WIDTH + 2 * INSIDE, high = (float)((stands_alone() ? row_count() : most_rows()) * LINE + 2 * AROUND_ROWS);
    if (is_in_corner())
        return (Box){renderer_left_edge() + FROM_THE_SIDE, CORNER_BOTTOM - high, width, high};
    return (Box){MIDDLE_X - width / 2, TOP, width, high};
}
// The window goes round the rows only; the categories stand beside it.
static Box window_box(void) {
    Box whole = whole_box();
    float names = stands_alone() ? 0 : NAMES_WIDTH + BETWEEN;
    return (Box){whole.x + names, whole.y, whole.width - names, whole.height};
}
static Box name_box(int32_t i) { return (Box){whole_box().x, (float)(TOP + AROUND_ROWS + i * LINE + (LINE - NAME_HIGH) / 2), NAMES_WIDTH, NAME_HIGH}; }
static Box row_box(int32_t i) {
    Box whole = whole_box();
    return (Box){whole.x + whole.width - INSIDE - ROWS_WIDTH, whole.y + (float)(AROUND_ROWS + i * LINE + 1), ROWS_WIDTH, LINE - 2};
}
// The middle of a value, between its two arrows, and how far they stand from it.
static float value_reach(const OptionRow *r) { return r->is_wide ? WIDE_REACH : VALUE_REACH; }
static float value_middle(const OptionRow *r) { return row_box(0).x + ROWS_WIDTH - VALUE_END - value_reach(r); }
static Box slider_box(const OptionRow *r, int32_t i) { return (Box){value_middle(r) - SLIDER_WIDTH / 2, row_box(i).y + LINE / 2 - 8, SLIDER_WIDTH, 16}; }

// Where a click turns the value back, or on
static Box arrow_box(const OptionRow *r, int32_t i, ArrowWay way) {
    Box box = row_box(i);
    return (Box){value_middle(r) + (way == ARROW_LEFT ? -value_reach(r) : value_reach(r)) - ARROW, box.y, 2 * ARROW, box.height};
}

static void draw_value(const OptionRow *r, int32_t i, float middle) {
    if (option_leads_away(r))
        return;
    int32_t value = option_value(r);
    bool lit = i == row;
    if (!option_words(r)) {
        part_slider(slider_box(r, i), (float)value / (float)r->steps, r->first * 2 == r->steps, 1);
        return;
    }
    const char *word = option_words(r)[value];
    float room = 2 * value_reach(r) - ARROW;
    if (r->is_wide && words_width(word, &PLAIN_WORDS) > room)
        draw_name(word, value_middle(r) - room / 2, middle, room, 0, &PLAIN_WORDS, lit ? LIGHT : PALE);
    else
        draw_words(word, value_middle(r), middle, WORDS_CENTRE, &PLAIN_WORDS, lit ? LIGHT : PALE, 1);
    if (lit) {
        part_arrow_at(ARROW_LEFT, value_middle(r) - value_reach(r), middle, page_shine(arrow_box(r, i, ARROW_LEFT)));
        part_arrow_at(ARROW_RIGHT, value_middle(r) + value_reach(r), middle, page_shine(arrow_box(r, i, ARROW_RIGHT)));
    }
}

static void draw_rows(void) {
    const OptionRow *r;
    for (int32_t i = 0; (r = row_at(i)); i++) {
        Box box = row_box(i);
        float middle = box.y + box.height / 2;
        float shine = i == row ? 0 : page_shine(box);
        if (i == row)
            part_lit_box(box, 1);
        else if (shine > 0)
            part_pointed(box, shine);
        draw_words(r->name, box.x + INDENT, middle, WORDS_LEFT, &PLAIN_WORDS, i == row ? LIGHT : PALE, 1);
        draw_value(r, i, middle);
    }
}

static void draw_names(void) {
    for (int32_t i = 0; i < CATEGORIES; i++) {
        Box box = name_box(i);
        if (i == category)
            part_plate(box, WHITE, 1);
        else
            part_box(box, 1);
        float shine = i != category ? page_shine(box) : 0;
        if (shine > 0)
            part_pointed(box, shine);
        draw_words(option_categories[i].name, box.x + box.width / 2, box.y + box.height / 2, WORDS_CENTRE, &PLAIN_WORDS, i == category || shine > 0 ? LIGHT : PALE, 1);
    }
}

static void draw(void) {
    static const KeyHint of_options[] = {{"{left}{right} Change", 0}, {"{pages:l1} {pages:r1} Page", PAD_R1}, {"{select} Reset", PAD_SELECT},
                                         {"{cross} Back", PAD_CROSS}},
                         of_own_value[] = {{"{left}{right} Change", 0}, {"{circle} Edit", PAD_CIRCLE}, {"{select} Reset", PAD_SELECT}, {"{cross} Back", PAD_CROSS}},
                         of_page_alone[] = {{"{up}{down} Select", 0}, {"{left}{right} Change", 0}, {"{select} Reset", PAD_SELECT}, {"{cross} Back", PAD_CROSS}};
    if (!is_in_corner())
        part_heading(stands_alone() ? alone()->name : "OPTIONS", whole_box().x + whole_box().width / 2, HEADING_Y, HEADING_WIDTH);
    if (question_is_up()) {
        question_draw();
        return;
    }
    part_window(window_box());
    draw_rows();
    if (stands_alone()) {
        part_keys(of_page_alone, COUNT(of_page_alone), KEYS_X, KEYS_Y, KEYS_WIDTH);
        return;
    }
    draw_names();
    if (last_leads_away(row_at(row)))
        part_keys(of_own_value, COUNT(of_own_value), KEYS_X, KEYS_Y, KEYS_WIDTH);
    else
        part_keys(of_options, COUNT(of_options), KEYS_X, KEYS_Y, KEYS_WIDTH);
}

static void places(void) {
    if (question_is_up()) {
        question_places();
        return;
    }
    for (int32_t i = 0; i < CATEGORIES && !stands_alone(); i++) {
        Box box = name_box(i);
        int32_t away = i - category;
        if (away)
            page_place(0, box.x, box.y, box.width, box.height, POINT_BUTTON, away < 0 ? PAD_L1 : PAD_R1, away < 0 ? -away : away);
    }
    const OptionRow *r;
    for (int32_t i = 0; (r = row_at(i)); i++) {
        Box box = row_box(i), slider = slider_box(r, i);
        if (option_leads_away(r)) {
            page_place(i, box.x, box.y, box.width, box.height, POINT_ROW, PAD_CIRCLE, 1);
            continue;
        }
        if (option_words(r)) {
            Box back = arrow_box(r, i, ARROW_LEFT), on = arrow_box(r, i, ARROW_RIGHT);
            page_place(i, back.x, back.y, back.width, back.height, POINT_ROW, PAD_LEFT, 1);
            page_wheel(PAD_RIGHT, PAD_LEFT);
            page_place(i, on.x, on.y, on.width, on.height, POINT_ROW, PAD_RIGHT, 1);
            page_wheel(PAD_RIGHT, PAD_LEFT);
            page_place(i, box.x, box.y, box.width, box.height, POINT_ROW, last_leads_away(r) ? PAD_CIRCLE : PAD_RIGHT, 1);
        } else {
            page_place(i, slider.x, box.y, slider.width, box.height, POINT_SLIDER, 0, 1);
            page_wheel(PAD_RIGHT, PAD_LEFT);
            page_place(i, box.x, box.y, box.width, box.height, POINT_ROW, 0, 1);
        }
        page_wheel(PAD_RIGHT, PAD_LEFT);
    }
}

const Page options_page = {"options", MODE_PAGES, open, press, NULL, draw, places, mark, drag};
const Page on_screen_page = {"on screen", MODE_MENU, open_alone, press, NULL, draw, places, mark, drag};
const Page aiming_page = {"aiming", MODE_MENU, open_alone, press, NULL, draw, places, mark, drag};
const Page lighting_page = {"lighting", MODE_MENU, open_alone, press, NULL, draw, places, mark, drag};
const Page picture_page = {"picture", MODE_MENU, open_alone, press, NULL, draw, places, mark, drag};
const Page mouse_page = {"mouse", MODE_MENU, open_alone, press, NULL, draw, places, mark, drag};
const Page voice_page = {"voice chat", MODE_MENU, open_alone, press, NULL, draw, places, mark, drag};
const Page controller_page = {"controller", MODE_MENU, open_alone, press, NULL, draw, places, mark, drag};
