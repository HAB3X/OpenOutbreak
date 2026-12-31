#include "rules.h"

#include <stddef.h>
#include <stdio.h>

#include "../network/chance.h"
#include "../network/the_game.h"
#include "../platform/custom_rules.h"
#include "../platform/kept_rules.h"
#include "../platform/port.h"
#include "../port/menus/pointer.h"
#include "online_parts.h"
#include "pages.h"
#include "question.h"
#include "written_line.h"

enum { ROW_SET = RULES, ROW_DIFFICULTY, ROW_CODE };          // after the rules themselves
enum { GROUP_SETS, GROUPS = 1 + RULE_GROUPS, MOST_ROWS = 8 };
static const char *const group_names[GROUPS] = {"Rule Set", "Enemies", "Supplies", "Player", "Scenario", "Randomizer"};
enum { MIDDLE_X = 320, HEADING_Y = 40, HEADING_WIDTH = 224, KEYS_Y = 416, KEYS_WIDTH = 592 };
enum { TOP = 68, NAMES_WIDTH = 112, NAME_HIGH = 26, LINE = 30, ROWS_WIDTH = 342, BETWEEN = 8, INSIDE = 10, INDENT = 10, VALUE_IN = 86, VALUE_REACH = 66,
       WIDTH = NAMES_WIDTH + BETWEEN + ROWS_WIDTH + 2 * INSIDE, LEFT = MIDDLE_X - WIDTH / 2, HIGH = MOST_ROWS * LINE + 2 * INSIDE, START_LINE = MOST_ROWS - 1,
       HELP_Y = TOP + HIGH + 10, HELP_HIGH = 28 };
typedef enum { FOR_GAME, FOR_ROOM, TO_LOOK_AT } Use;

static Use use = FOR_GAME;
static int32_t rows[MOST_ROWS], row_count, marked, group, scenario = SAME_SCENARIO, difficulty = NORMAL;
static uint32_t difficulties = (1 << DIFFICULTIES) - 1;
static RuleSet set;
static bool is_ready;                        // one of the three functions below was called; a list of events opens the page without them
static RuleSet *rooms_set;
static int32_t *rooms_difficulty;

// A set that has cheats on goes into a room without.
static void leave_out_for_one(void) {
    if (use == FOR_ROOM)
        rules_leave_out_for_one(&set);
}

// Whoever turns the shuffles off and on again keeps the code.
static void settle_code(void) {
    static uint32_t last;
    if (set.code)
        last = set.code;
    if (!rules_need_code(&set))
        set.code = 0;
    else if (!set.code)
        set.code = last ? last : code_by_chance(chance_number());
}

static void prepare(Use what, int32_t of, const RuleSet *with, int32_t base) {
    use = what, scenario = of, set = *with, difficulty = base;
    is_ready = true;
    if (what != TO_LOOK_AT)
        settle_code();
    leave_out_for_one();
}

void rules_for_game(int32_t of, uint32_t may, int32_t base) {
    RuleSet last = kept_rules_last();
    difficulties = may;
    prepare(FOR_GAME, of, &last, base);
}

void rules_for_room(int32_t of, RuleSet *with, int32_t *base) {
    difficulties = (1 << DIFFICULTIES) - 1;
    rooms_set = with, rooms_difficulty = base;
    prepare(FOR_ROOM, of, with, *base);
}

void rules_to_look_at(int32_t of, const RuleSet *with, int32_t base) { prepare(TO_LOOK_AT, of, with, base); }

const char *rules_name(const RuleSet *of) {
    int32_t kept = kept_rules_find(of);
    return rules_are_normal(of) ? "Normal" : kept >= 0 ? kept_rules_name(kept) : "Custom";
}

static void turn_to(int32_t to) {
    group = (to + GROUPS) % GROUPS;
    row_count = marked = 0;
    if (group == GROUP_SETS) {
        rows[row_count++] = ROW_SET;
        rows[row_count++] = ROW_DIFFICULTY;
    }
    for (int32_t i = 0; i < RULES && row_count < MOST_ROWS; i++)
        if ((int32_t)rule_rows[i].group == group - 1 && rule_is_offered((Rule)i) && ((i != RULE_PARTNER_HEALTH && i != RULE_PARTNERS && !rule_is_for_one((Rule)i)) || use == FOR_GAME))        // online there are only players, and no rules for one
            rows[row_count++] = i;
    if (group == 1 + RULES_OF_CHANCE)
        rows[row_count++] = ROW_CODE;
}

static void open(void) {
    if (!is_ready) {
        RuleSet last = kept_rules_last();
        prepare(FOR_GAME, SAME_SCENARIO, &last, NORMAL);
    }
    is_ready = false;
    turn_to(GROUP_SETS);
}

static Box name_box(int32_t i) { return (Box){LEFT, (float)(TOP + INSIDE + i * LINE + (LINE - NAME_HIGH) / 2), NAMES_WIDTH, NAME_HIGH}; }
static Box window_box(void) { return (Box){LEFT + NAMES_WIDTH + BETWEEN, TOP, ROWS_WIDTH + 2 * INSIDE, HIGH}; }
static Box row_box(int32_t i) { return (Box){window_box().x + INSIDE, (float)(TOP + INSIDE + i * LINE + 1), ROWS_WIDTH, LINE - 2}; }
static float value_middle(void) { return row_box(0).x + ROWS_WIDTH - VALUE_IN; }

static void mark(int32_t item) {
    if (question_is_up()) {
        question_mark(item);
        return;
    }
    if (item != marked)
        page_sound(SOUND_OF_MOVING);
    marked = item;
}

// ---- What the keys do --------------------------------------------------------------------------------------------------------------------------------------------

// Normal, then the kept ones. Numbers that belong to none of them stand between the last and the first.
static void next_set(int32_t by) {
    int32_t count = kept_rules_count() + 1, at = rules_are_normal(&set) ? 0 : kept_rules_find(&set) + 1;
    if (!at && !rules_are_normal(&set))
        at = by > 0 ? -1 : count;
    at = (at + by + count) % count;
    set = at ? kept_rules_at(at - 1) : rules_normal();
    leave_out_for_one();
    settle_code();
}

static void code_written(const char *word) {
    if (!code_from_word(word, &set.code))
        page_sound(SOUND_OF_GOING_BACK);
}

static void write_code(void) {
    char word[CODE_WORD];
    code_to_word(set.code, word);
    page_sound(SOUND_OF_CHOOSING);
    written_line_ask(&(WrittenLine){"CODE", word, CODE_WORD - 1, code_written, false, NULL});
}

static void change(int32_t by) {
    int32_t row = rows[marked];
    if (row == ROW_SET) {
        next_set(by);
    } else if (row == ROW_DIFFICULTY) {
        do
            difficulty = (difficulty + by + DIFFICULTIES) % DIFFICULTIES;
        while (!(difficulties >> difficulty & 1));
    } else if (row == ROW_CODE) {
        if (!rules_need_code(&set))
            return;
        set.code = code_by_chance(chance_number());
    } else {
        int32_t count = rule_choices((Rule)row), to = set.choice[row] + by;
        if (rule_rows[row].words[0])
            to = (to + count) % count;           // what has names goes round, numbers stop at their ends
        if (to < 0 || to >= count)
            return;
        set.choice[row] = (int8_t)to;
        settle_code();
    }
    page_sound(SOUND_OF_MOVING);
}

static void named(const char *name) {
    if (!kept_rules_keep(name, &set))
        page_sound(SOUND_OF_GOING_BACK);
}

static void removed(bool yes) {
    int32_t kept = kept_rules_find(&set);
    if (yes && kept >= 0)
        kept_rules_remove(kept);
}
static const Question remove_set = {"Delete this rule set?", NULL, "Yes", "No", 0, false, removed};

static void leave_with_them(void) {
    page_sound(SOUND_OF_CHOOSING);
    kept_rules_used(&set);
    if (use == FOR_ROOM) {
        *rooms_set = set;
        *rooms_difficulty = difficulty;
        page_back();
    } else {
        custom_rules_choose(&set);
        pages_leave(PAGES_CUSTOM);
    }
}

static bool shows_kept_set(void) { return kept_rules_find(&set) >= READY_RULE_SETS; }        // one of the player's own

static void press(uint16_t buttons) {
    if (question_is_up()) {
        question_press(buttons);
        return;
    }
    if (buttons & PAD_CROSS)
        page_back();
    else if (buttons & (PAD_L1 | PAD_R1)) {
        turn_to(group + (buttons & PAD_L1 ? -1 : 1));
        page_sound(SOUND_OF_MOVING);
    } else if (buttons & (PAD_UP | PAD_DOWN))
        mark((marked + (buttons & PAD_UP ? row_count - 1 : 1)) % row_count);
    else if (use == TO_LOOK_AT)
        return;
    else if (buttons & PAD_START)
        leave_with_them();
    else if (buttons & PAD_CIRCLE && rows[marked] == ROW_CODE && rules_need_code(&set))
        write_code();
    else if (buttons & (PAD_LEFT | PAD_RIGHT | PAD_CIRCLE))
        change(buttons & PAD_LEFT ? -1 : 1);
    else if (buttons & PAD_SELECT) {
        set = rules_normal();
        page_sound(SOUND_OF_CHOOSING);
    } else if (buttons & PAD_TRIANGLE && !rules_are_normal(&set)) {
        page_sound(SOUND_OF_CHOOSING);
        written_line_ask(&(WrittenLine){"SET NAME", shows_kept_set() ? rules_name(&set) : "", RULE_SET_NAME - 1, named, false, NULL});
    } else if (buttons & PAD_SQUARE && shows_kept_set()) {
        page_sound(SOUND_OF_CHOOSING);
        question_ask(&remove_set);
    }
}

// ---- What it looks like -----------------------------------------------------------------------------------------------------------------------------------------------

static bool is_normal(int32_t row) { return row == ROW_DIFFICULTY || row == ROW_CODE || (row == ROW_SET ? rules_are_normal(&set) : set.choice[row] == rule_rows[row].normal); }

static const char *help_of_set(void) {
    int32_t kept = kept_rules_find(&set);
    return rules_are_normal(&set) ? "The game's own rules" : kept >= 0 ? kept_rules_help(kept) : "Your own rules";
}

static const char *help(int32_t row) { return row == ROW_SET ? help_of_set() : row == ROW_DIFFICULTY ? "What the rows leave as it is" : row == ROW_CODE ? "The same code deals the same game" : rule_rows[row].help; }

static void draw_row(int32_t i) {
    Box box = row_box(i);
    int32_t row = rows[i];
    float middle = box.y + box.height / 2, value = value_middle();
    bool lit = i == marked, changes = use != TO_LOOK_AT;
    char number[8], code[CODE_WORD];
    const char *shown = number;
    if (row == ROW_SET)
        shown = rules_name(&set);
    else if (row == ROW_DIFFICULTY)
        shown = difficulty_names[difficulty];
    else if (row == ROW_CODE) {
        code_to_word(set.code, code);
        shown = set.code ? code : "-";
    } else if (rule_rows[row].words[0])
        shown = rule_rows[row].words[set.choice[row]];
    else
        snprintf(number, sizeof number, "%d%%", rule_rows[row].values[set.choice[row]]);
    if (lit)
        part_lit_box(box, 1);
    if (lit && changes) {
        part_arrow(ARROW_LEFT, value - VALUE_REACH, middle, 1);
        part_arrow(ARROW_RIGHT, value + VALUE_REACH, middle, 1);
    }
    draw_words(row == ROW_SET ? "Set" : row == ROW_DIFFICULTY ? "Difficulty" : row == ROW_CODE ? "Code" : rule_rows[row].name, box.x + INDENT, middle, WORDS_LEFT, &PLAIN_WORDS, lit ? LIGHT : PALE, 1);
    draw_words(shown, value, middle, WORDS_CENTRE, &PLAIN_WORDS, !is_normal(row) ? GREEN : lit ? LIGHT : PALE, 1);
}

// Green, as a changed value is: in this group something is not the game's own.
static bool group_is_changed(int32_t of) {
    for (int32_t i = 0; i < RULES; i++)
        if ((int32_t)rule_rows[i].group == of - 1 && !is_normal(i))
            return true;
    return false;
}

static void draw_names(void) {
    for (int32_t i = 0; i < GROUPS; i++) {
        Box box = name_box(i);
        if (i == group)
            part_plate(box, WHITE, 1);
        else
            part_box(box, 1);
        draw_words(group_names[i], box.x + box.width / 2, box.y + box.height / 2, WORDS_CENTRE, &PLAIN_WORDS, group_is_changed(i) ? GREEN : i == group ? LIGHT : PALE, 1);
    }
    if (use == TO_LOOK_AT)
        return;
    Box start = name_box(START_LINE);
    part_box(start, 1);
    draw_words(use == FOR_ROOM ? "OK" : "Start", start.x + start.width / 2, start.y + start.height / 2, WORDS_CENTRE, &PLAIN_WORDS, LIGHT, 1);
}

static void draw(void) {
    KeyHint keys[7] = {{"{pages:l1} {pages:r1} Page", PAD_R1}};
    int32_t count = 1;
    if (use != TO_LOOK_AT) {
        keys[count++] = (KeyHint){"{triangle} Save", PAD_TRIANGLE};
        if (shows_kept_set())
            keys[count++] = (KeyHint){"{pages:square} Delete", PAD_SQUARE};
        keys[count++] = (KeyHint){"{select} Reset", PAD_SELECT};
        keys[count++] = (KeyHint){use == FOR_ROOM ? "{pages:start} OK" : "{pages:start} Start", PAD_START};
    }
    keys[count++] = (KeyHint){"{cross} Back", PAD_CROSS};
    online_backdrop(scenario);
    part_heading(use == FOR_GAME ? "CUSTOM" : "RULES", MIDDLE_X, HEADING_Y, HEADING_WIDTH);
    if (question_is_up()) {
        question_draw();
        return;
    }
    part_window(window_box());
    for (int32_t i = 0; i < row_count; i++)
        draw_row(i);
    draw_names();
    draw_words(help(rows[marked]), MIDDLE_X, HELP_Y + HELP_HIGH / 2, WORDS_CENTRE, &PLAIN_WORDS, PALE, 1);
    part_keys(keys, count, MIDDLE_X, KEYS_Y, KEYS_WIDTH);
}

// A guest who reads the rules must not miss the beginning: ROOM below takes over when anything happens.
static void step(void) {
    if (use == TO_LOOK_AT && rooms_are_real() && rooms_answer() != ANSWER_IN)
        page_back();
}

static void places(void) {
    if (question_is_up()) {
        question_places();
        return;
    }
    for (int32_t i = 0; i < GROUPS; i++) {
        Box box = name_box(i);
        int32_t away = i - group;
        if (away)
            page_place(0, box.x, box.y, box.width, box.height, POINT_BUTTON, away < 0 ? PAD_L1 : PAD_R1, away < 0 ? -away : away);
    }
    if (use != TO_LOOK_AT) {
        Box start = name_box(START_LINE);
        page_place(0, start.x, start.y, start.width, start.height, POINT_BUTTON, PAD_START, 1);
    }
    for (int32_t i = 0; i < row_count; i++) {
        Box box = row_box(i);
        if (use != TO_LOOK_AT) {
            page_place(i, value_middle() - VALUE_REACH - ARROW, box.y, 2 * ARROW, box.height, POINT_ROW, PAD_LEFT, 1);
            page_wheel(PAD_RIGHT, PAD_LEFT);
        }
        page_place(i, box.x, box.y, box.width, box.height, POINT_ROW, use == TO_LOOK_AT ? 0 : rows[i] == ROW_CODE ? PAD_CIRCLE : PAD_RIGHT, 1);
        page_wheel(PAD_RIGHT, PAD_LEFT);
    }
}

const Page rules_page = {"rules", MODE_PAGES, open, press, step, draw, places, mark, NULL};

// ---- What the game calls: port/menus/custom_difficulty.c -----------------------------------------------------------------------------------------------------------------

static int32_t place_in_list(int32_t number) {
    for (int32_t i = 0; i < scenario_count(); i++)
        if (scenario_number(i) == number)
            return i;
    return THE_TITLE;
}

void GAME_CALL g_pages_open_custom(int32_t scenario_of_game, int32_t may, int32_t base);
void GAME_CALL g_pages_open_custom(int32_t scenario_of_game, int32_t may, int32_t base) {
    rules_for_game(place_in_list(scenario_of_game), (uint32_t)may, base);
    pages_open_rules();
}
int32_t GAME_CALL g_custom_difficulty(void);
int32_t GAME_CALL g_custom_difficulty(void) { return difficulty; }
void GAME_CALL g_custom_not_chosen(void);
void GAME_CALL g_custom_not_chosen(void) { custom_rules_choose(NULL); }
