// HOST: the scenario's card at the left, which changes with the choice, and what the room is to be at the right.
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "../network/the_game.h"
#include "../platform/port.h"
#include "../port/menus/pointer.h"
#include "online_parts.h"
#include "pages.h"
#include "question.h"
#include "rules.h"
#include "written_line.h"

enum { MIDDLE_X = 320, HEADING_Y = 40, KEYS_Y = 420, CARD_X = 28, CARD_Y = 72, CARD_WIDTH = 296, CARD_HEIGHT = 222 };
enum { STORY_X = 28, STORY_Y = 302, STORY_WIDTH = 584, STORY_HEIGHT = 96, STORY_LINE = 22 };
enum { ROWS_X = 340, ROWS_Y = 70, ROWS_WIDTH = 272, APART = 26, HIGH = 25, INDENT = 14, OPENS_Y = 292 };
enum { SCENARIO_ROW, DIFFICULTY_ROW, RULES_ROW, PLAYERS_ROW, PASSWORD, VISIBILITY, VOICES, CREATE, ROWS };

static const char *const player_counts[] = {"2", "3", "4", NULL}, *const off_on[] = {"Off", "On", NULL}, *const passwords[] = {"None", NULL}, *const seen_by[] = {"Local", "Internet", "Code Only", "Server", NULL};
// What the player opens with it: said under the rows, before he does it
static const char *const opens[] = {"Open to Your Home Network", "Opens Your Router to This Computer", "Open to Anyone with the Code", ""};
static const struct { const char *name; const char *const *values; int32_t count; } rows[ROWS] = {                             // the scenarios are the game's own: scenario_name
    {"Scenario", difficulty_names, 0}, {"Difficulty", difficulty_names, DIFFICULTIES}, {"Rules", difficulty_names, 1}, {"Players", player_counts, 3},
    {"Password", passwords, 1}, {"Visibility", seen_by, SEEN_AT_SERVER}, {"Voice Chat", off_on, 2}, {"Create Room", NULL, 0},
};
static int32_t chosen[ROWS] = {[SCENARIO_ROW] = OUTBREAK, [DIFFICULTY_ROW] = NORMAL, [PLAYERS_ROW] = 2, [VOICES] = true};
static RuleSet rules;
static bool has_rules;
static int32_t marked;
static char password[20];

static void password_written(const char *text) { snprintf(password, sizeof password, "%s", text); }
static void understood(bool yes) { (void)yes; }

static void create(void);
static bool may_open;
static void may_be_opened(bool yes) {
    may_open = yes;
    if (yes)
        create();
    may_open = false;
}

static void create(void) {
    static const Question from_the_internet = {"Let players connect to this computer from the internet?", "It closes again when you leave the room.", "Open", "Cancel", 0, true, may_be_opened};
    static const Question no_room = {"The room could not be opened.", NULL, "OK", "Back", 0, true, understood};
    static Room looks_like;
    if (rooms_are_real() && chosen[VISIBILITY] == SEEN_FROM_THE_INTERNET && !may_open) {
        question_ask(&from_the_internet);
        return;
    }
    if (rooms_are_real() && !rooms_open(chosen[SCENARIO_ROW], chosen[DIFFICULTY_ROW], chosen[PLAYERS_ROW] + 2, password, (SeenBy)chosen[VISIBILITY], chosen[VOICES], &rules)) {
        question_ask(&no_room);
        return;
    }
    if (!rooms_are_real()) {
        looks_like = *made_up_rooms.at(LIST_ROOMS, 0);
        rules_pack(&rules, looks_like.rules);
        room_choose(&looks_like);
    }
    page_open(rooms_are_real() && chosen[VISIBILITY] == SEEN_AT_SERVER ? PAGE_JOINING : PAGE_ROOM);
}

// The game's own words about the scenario, as SCENARIO SELECT shows them.
uint32_t GAME_CALL g_get_scenario_description_lines(int32_t scenario);
static void draw_story(void) {
    const uint32_t *lines = game_pointer(g_get_scenario_description_lines(chosen[SCENARIO_ROW]));
    int32_t count = 0;
    while (lines[count])
        count++;
    float y = STORY_Y + STORY_HEIGHT / 2.0f - (float)((count - 1) * STORY_LINE) / 2;
    part_window((Box){STORY_X, STORY_Y, STORY_WIDTH, STORY_HEIGHT});
    for (int32_t i = 0; i < count; i++) {
        char line[128];
        snprintf(line, sizeof line, "%s", game_text(lines[i]));
        line[strcspn(line, "\n")] = '\0';                  // File 2's lines have their end in them
        draw_words(line, STORY_X + 28, y + (float)(i * STORY_LINE), WORDS_LEFT, &PLAIN_WORDS, PALE, 1);
    }
}

static int32_t values_of(int32_t row) {
    if (row == VOICES && chosen[VISIBILITY] == SEEN_AT_SERVER)
        return 1;                                          // there is none at a server
    return row == SCENARIO_ROW ? scenario_count() : row == VISIBILITY && rooms_are_real() && rooms_connected() ? SEEN_AT_SERVER + 1 : rows[row].count;
}

// The players of a server play by the game's own rules.
static bool may_have_rules(void) { return chosen[VISIBILITY] != SEEN_AT_SERVER; }

static void open(void) {
    if (!has_rules)
        rules = rules_normal();
    has_rules = true;
    marked = SCENARIO_ROW;
    if (rooms_are_real() && rooms_connected())
        chosen[VISIBILITY] = SEEN_AT_SERVER;
    else if (chosen[VISIBILITY] == SEEN_AT_SERVER)
        chosen[VISIBILITY] = SEEN_HERE;
}

static Box row_box(int32_t i) { return (Box){ROWS_X, (float)(ROWS_Y + i * APART + (i == CREATE ? 4 : 0)), ROWS_WIDTH, HIGH}; }

static void mark(int32_t item) {
    if (question_is_up()) {
        question_mark(item);
        return;
    }
    if (item != marked)
        page_sound(SOUND_OF_MOVING);
    marked = item;
}

static void change(int32_t by) {
    if (values_of(marked) < 2)
        return;
    chosen[marked] = (chosen[marked] + by + values_of(marked)) % values_of(marked);
    page_sound(SOUND_OF_MOVING);
}

static void press(uint16_t buttons) {
    if (question_is_up()) {
        question_press(buttons);
        return;
    }
    if (buttons & PAD_CROSS)
        page_back();
    else if (buttons & (PAD_UP | PAD_DOWN))
        mark((marked + (buttons & PAD_UP ? ROWS - 1 : 1)) % ROWS);
    else if (buttons & PAD_CIRCLE && !rows[marked].values) {
        page_sound(SOUND_OF_CHOOSING);
        create();
    } else if (marked == RULES_ROW && buttons & (PAD_CIRCLE | PAD_LEFT | PAD_RIGHT)) {
        if (may_have_rules()) {
            page_sound(SOUND_OF_CHOOSING);
            rules_for_room(chosen[SCENARIO_ROW], &rules, &chosen[DIFFICULTY_ROW]);
            page_open(PAGE_RULES);
        }
    } else if (buttons & PAD_CIRCLE && marked == PASSWORD) {
        page_sound(SOUND_OF_CHOOSING);
        written_line_ask(&(WrittenLine){"PASSWORD", password, sizeof password - 1, password_written, false, NULL});
    }
    else if (buttons & (PAD_LEFT | PAD_RIGHT | PAD_CIRCLE))
        change(buttons & PAD_LEFT ? -1 : 1);
}

static void draw(void) {
    static const KeyHint keys[] = {{"{up}{down} Select", 0}, {"{left}{right} Change", 0}, {"{circle} OK", PAD_CIRCLE}, {"{cross} Back", PAD_CROSS}};
    static const WordsLook small = {{.letters = LETTERS_TEXT, .colour = {0xFF, 0xFF, 0xFF, 0x80}, .edge = {0x04, 0x04, 0x10, 0x60}}, 0.8f};
    online_backdrop(chosen[SCENARIO_ROW]);
    if (question_is_up()) {
        question_draw();
        return;
    }
    part_heading("HOST", MIDDLE_X, HEADING_Y, 256);
    scenario_card(chosen[SCENARIO_ROW], (Box){CARD_X, CARD_Y, CARD_WIDTH, CARD_HEIGHT}, WHITE, 1);
    draw_story();
    for (int32_t i = 0; i < ROWS; i++) {
        Box box = row_box(i);
        float middle = box.y + box.height / 2;
        bool lit = i == marked;
        part_row(box, lit);
        if (!rows[i].values) {
            if (i == CREATE)
                draw_words(rows[i].name, box.x + box.width / 2, middle, WORDS_CENTRE, &PLAIN_WORDS, lit ? LIGHT : PALE, 1);
            else
                draw_words(rows[i].name, box.x + INDENT, middle, WORDS_LEFT, &PLAIN_WORDS, lit ? LIGHT : DIM, 1);
            continue;
        }
        draw_words(rows[i].name, box.x + INDENT, middle, WORDS_LEFT, &PLAIN_WORDS, lit ? LIGHT : DIM, 1);
        const char *value = i == PASSWORD && password[0] ? password : i == SCENARIO_ROW ? scenario_name(chosen[i]) : i == RULES_ROW ? (may_have_rules() ? rules_name(&rules) : "Normal") : rows[i].values[values_of(i) > 1 ? chosen[i] : 0];
        float right = box.x + box.width - INDENT - (lit ? 8 : 0);
        float room = right - box.x - INDENT - words_width(rows[i].name, &PLAIN_WORDS) - 30, width = words_width(value, &PLAIN_WORDS);
        draw_fitted(value, right, middle, room, WORDS_RIGHT, &PLAIN_WORDS, lit ? LIGHT : PALE);
        if (lit && i != PASSWORD && i != RULES_ROW) {
            part_arrow(ARROW_RIGHT, box.x + box.width - 14, middle, 1);
            part_arrow(ARROW_LEFT, right - (width < room ? width : room) - 10, middle, 1);
        }
    }
    draw_words(opens[chosen[VISIBILITY]], ROWS_X + ROWS_WIDTH / 2, OPENS_Y, WORDS_CENTRE, &small, DIM, 1);
    part_keys(keys, COUNT(keys), MIDDLE_X, KEYS_Y, 560);
}

static void places(void) {
    if (question_is_up()) {
        question_places();
        return;
    }
    for (int32_t i = 0; i < ROWS; i++) {
        Box box = row_box(i);
        page_place(i, box.x, box.y, box.width, box.height, POINT_ROW, !rows[i].values || i == PASSWORD || i == RULES_ROW ? PAD_CIRCLE : PAD_RIGHT, 1);
        page_wheel(PAD_RIGHT, PAD_LEFT);
    }
}

const Page host_page = {"host", MODE_MENU, open, press, NULL, draw, places, mark, NULL};
