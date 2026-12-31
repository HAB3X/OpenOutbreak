// PARTNERS, after CHARACTER SELECT: how many come along and who. "Game's Choice" stands first and leaves all of it to the disc.
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "../network/the_game.h"
#include "../platform/company.h"
#include "../platform/port.h"
#include "../port/menus/pointer.h"
#include "online_parts.h"
#include "pages.h"

enum { MIDDLE_X = 320, HEADING_Y = 40, KEYS_Y = 420, LEFT = 40, WIDTH = 336, TOP = 100, ROW_HIGH = 44, APART = 54, INDENT = 12, FACE = 36, VALUE_REACH = 76,
       PORTRAIT_X = 392, PORTRAIT_Y = 128, PORTRAIT = 224 };
enum { ROOMY_ROWS = 4, TIGHT_TOP = 92, TIGHT_HIGH = 34, TIGHT_APART = 39, TIGHT_FACE = 30 };       // more partners than three stand closer together
enum { ROW_COUNT, FIRST_PARTNER };
static int32_t marked, scenario;
static int32_t chosen[MOST_PARTNERS];        // places in the list of candidates

// `among`: so many of the first partners. The rows below keep whom they had, for when they show again.
static bool is_taken(int32_t candidate, int32_t but_for, int32_t among) {
    for (int32_t i = 0; i < among; i++)
        if (i != but_for && chosen[i] == candidate)
            return true;
    return false;
}

static int32_t next_free(int32_t from, int32_t by, int32_t partner, int32_t among) {
    do
        from = (from + by + candidate_count) % candidate_count;
    while (is_taken(from, partner, among));
    return from;
}

// Who was chosen the last time is there again, unless the player is that one now.
static void open(void) {
    marked = ROW_COUNT;
    for (int32_t i = 0; i < MOST_PARTNERS; i++)
        chosen[i] = -1;
    for (int32_t i = 0; i < MOST_PARTNERS; i++)
        for (int32_t c = 0; c < candidate_count && chosen[i] < 0; c++)
            if (company.who[i].name[0] && candidates[c].character == company.who[i].character && candidates[c].model == company.who[i].model && !is_taken(c, i, MOST_PARTNERS))
                chosen[i] = c;
    for (int32_t i = 0; i < MOST_PARTNERS; i++)
        if (chosen[i] < 0)
            chosen[i] = next_free(-1, 1, i, MOST_PARTNERS);
}

static int32_t rows_now(void) { return FIRST_PARTNER + (company.count > 0 ? company.count : 0); }
static bool is_tight(void) { return rows_now() > ROOMY_ROWS; }
static Box row_box(int32_t i) {
    return is_tight() ? (Box){LEFT, (float)(TIGHT_TOP + i * TIGHT_APART), WIDTH, TIGHT_HIGH} : (Box){LEFT, (float)(TOP + i * APART), WIDTH, ROW_HIGH};
}

static void mark(int32_t item) {
    if (item != marked)
        page_sound(SOUND_OF_MOVING);
    marked = item;
}

static void change(int32_t by) {
    page_sound(SOUND_OF_MOVING);
    enum { MOST_IN_FILE_2 = 3 };                // its item page cannot show more at once yet: docs/EIGHT.md
    int32_t choices = (game_number == 2 ? MOST_IN_FILE_2 : MOST_PARTNERS) + 2;       // the game's choice and nobody are two more
    if (marked != ROW_COUNT) {
        chosen[marked - FIRST_PARTNER] = next_free(chosen[marked - FIRST_PARTNER], by, marked - FIRST_PARTNER, company.count);
        return;
    }
    company.count = GAMES_CHOICE + (company.count - GAMES_CHOICE + by + choices) % choices;
    for (int32_t i = 0; i < company.count; i++)
        if (is_taken(chosen[i], i, i))
            chosen[i] = next_free(chosen[i], 1, i, i);
}

static void press(uint16_t buttons) {
    if (buttons & PAD_CROSS) {
        page_back();
    } else if (buttons & (PAD_UP | PAD_DOWN)) {
        mark((marked + (buttons & PAD_UP ? rows_now() - 1 : 1)) % rows_now());
    } else if (buttons & (PAD_LEFT | PAD_RIGHT)) {
        change(buttons & PAD_LEFT ? -1 : 1);
    } else if (buttons & PAD_CIRCLE) {
        for (int32_t i = 0; i < MOST_PARTNERS; i++)
            company.who[i] = candidates[chosen[i]];
        page_sound(SOUND_OF_CHOOSING);
        pages_leave(PAGES_PARTNERS);
    }
}

static int32_t face_of(int32_t i) { return candidates[chosen[i]].model ? NOBODY : candidates[chosen[i]].character; }

static void draw(void) {
    static const KeyHint keys[] = {{"{up}{down} Select", 0}, {"{left}{right} Change", 0}, {"{circle} OK", PAD_CIRCLE}, {"{cross} Back", PAD_CROSS}};
    static const char *const counts[MOST_PARTNERS + 2] = {"Game's Choice", "None", "1", "2", "3", "4", "5", "6", "7"};
    const float face = is_tight() ? TIGHT_FACE : FACE;
    online_backdrop(scenario);
    part_heading("PARTNERS", MIDDLE_X, HEADING_Y, 256);
    for (int32_t i = 0; i < rows_now(); i++) {
        Box box = row_box(i);
        float middle = box.y + box.height / 2, value = box.x + box.width - INDENT - VALUE_REACH - ARROW / 2;
        bool lit = i == marked;
        part_row(box, lit);
        if (lit) {
            part_arrow(ARROW_LEFT, value - VALUE_REACH, middle, 1);
            part_arrow(ARROW_RIGHT, value + VALUE_REACH, middle, 1);
        }
        if (i == ROW_COUNT) {
            draw_words("Partners", box.x + INDENT, middle, WORDS_LEFT, &PLAIN_WORDS, lit ? LIGHT : PALE, 1);
        } else {
            char number[4];
            snprintf(number, sizeof number, "%d", i);
            draw_words(number, box.x + INDENT, middle, WORDS_LEFT, &PLAIN_WORDS, lit ? LIGHT : DIM, 1);
            survivor_face(face_of(i - FIRST_PARTNER), (Box){box.x + 40, middle - face / 2, face, face}, lit, 1);
        }
        draw_words(i == ROW_COUNT ? counts[company.count - GAMES_CHOICE] : candidates[chosen[i - FIRST_PARTNER]].name, value, middle, WORDS_CENTRE, &PLAIN_WORDS,
                   lit ? LIGHT : PALE, 1);
    }
    int32_t shown = marked == ROW_COUNT ? 0 : marked - FIRST_PARTNER;
    if (company.count > 0 && face_of(shown) != NOBODY)
        survivor_portrait(face_of(shown), (Box){PORTRAIT_X, PORTRAIT_Y, PORTRAIT, PORTRAIT}, WHITE, 1);
    part_keys(keys, COUNT(keys), MIDDLE_X, KEYS_Y, 592);
}

static void places(void) {
    for (int32_t i = 0; i < rows_now(); i++) {
        Box box = row_box(i);
        page_place(i, box.x, box.y, box.width, box.height, POINT_ROW, PAD_RIGHT, 1);
        page_wheel(PAD_RIGHT, PAD_LEFT);
    }
}

const Page partners_page = {"company", MODE_MENU, open, press, NULL, draw, places, mark, NULL};

// `number`: the game's own of the scenario that was chosen.
void GAME_CALL g_partners_for(int32_t number) {
    scenario = THE_TITLE;
    for (int32_t i = 0; i < scenario_count(); i++)
        if (scenario_number(i) == number)
            scenario = i;
}
