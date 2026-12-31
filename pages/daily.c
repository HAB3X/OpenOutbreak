// DAILY CHALLENGE, over SCENARIO SELECT: what today brings, and its start.
#include <stddef.h>
#include <stdio.h>
#include <time.h>

#include "../network/daily_challenge.h"
#include "../network/the_game.h"
#include "../platform/company.h"
#include "../platform/custom_rules.h"
#include "../platform/port.h"
#include "../port/menus/pointer.h"
#include "online_parts.h"
#include "pages.h"

enum { MIDDLE_X = 320, HEADING_Y = 40, HEADING_WIDTH = 288, KEYS_Y = 416, KEYS_WIDTH = 592 };
enum { LEFT = 40, WIDTH = 336, TOP = 76, LINE = 30, INSIDE = 10, INDENT = 10, MOST_LINES = 10, PORTRAIT_X = 392, PORTRAIT_Y = 128, PORTRAIT = 224 };
static Daily today;
static char date[32];

static void open(void) {
    time_t now = time(NULL);
    const struct tm *day = localtime(&now);
    if (!day)
        stop_program("this computer does not know its date");
    today = daily_of(day->tm_year + 1900, day->tm_mon + 1, day->tm_mday);
    strftime(date, sizeof date, "%B %d, %Y", day);
}

static void press(uint16_t buttons) {
    if (buttons & PAD_CROSS) {
        page_back();
    } else if (buttons & (PAD_CIRCLE | PAD_START)) {
        page_sound(SOUND_OF_CHOOSING);
        company.count = GAMES_CHOICE;        // the menus' own record brings the day's two partners
        custom_rules_choose(&today.rules);
        pages_leave(PAGES_DAILY);
    }
}

static void line(int32_t i, const char *name, const char *value, uint32_t colour) {
    float middle = (float)(TOP + INSIDE + i * LINE + LINE / 2);
    draw_words(name, LEFT + INSIDE + INDENT, middle, WORDS_LEFT, &PLAIN_WORDS, PALE, 1);
    draw_words(value, LEFT + WIDTH - INSIDE - INDENT, middle, WORDS_RIGHT, &PLAIN_WORDS, colour, 1);
}

static void draw(void) {
    static const KeyHint keys[] = {{"{circle} Start", PAD_CIRCLE}, {"{cross} Back", PAD_CROSS}};
    char partners[40], code[CODE_WORD];
    int32_t lines = 0;
    snprintf(partners, sizeof partners, "%s, %s", survivor_names[today.partners[0]], survivor_names[today.partners[1]]);
    code_to_word(today.rules.code, code);
    online_backdrop(today.scenario);
    part_heading("DAILY CHALLENGE", MIDDLE_X, HEADING_Y, HEADING_WIDTH);
    part_window((Box){LEFT, TOP, WIDTH, MOST_LINES * LINE + 2 * INSIDE});
    line(lines++, date, code, PALE);
    line(lines++, "Scenario", scenario_name(today.scenario), LIGHT);
    line(lines++, "Character", survivor_names[today.survivor], LIGHT);
    line(lines++, "Partners", partners, LIGHT);
    line(lines++, "Difficulty", difficulty_names[today.difficulty], LIGHT);
    for (int32_t i = 0; i < RULES && lines < MOST_LINES; i++) {
        const RuleRow *row = &rule_rows[i];
        int32_t choice = today.rules.choice[i];
        char percent[8];
        if (choice == row->normal)
            continue;
        snprintf(percent, sizeof percent, "%d%%", row->values[choice]);
        line(lines++, row->group == RULES_OF_ENEMIES ? (i == RULE_ENEMY_HEALTH ? "Enemy Health" : "Enemy Damage") : row->name, row->words[0] ? row->words[choice] : percent, GREEN);
    }
    survivor_portrait(today.survivor, (Box){PORTRAIT_X, PORTRAIT_Y, PORTRAIT, PORTRAIT}, WHITE, 1);
    part_keys(keys, COUNT(keys), MIDDLE_X, KEYS_Y, KEYS_WIDTH);
}

static void places(void) {}
static void mark(int32_t item) { (void)item; }

const Page daily_page = {"daily", MODE_MENU, open, press, NULL, draw, places, mark, NULL};

// ---- What the game calls: port/menus/daily_step.c -----------------------------------------------------------------------------------------------------------

int32_t GAME_CALL g_daily_scenario(void);
int32_t GAME_CALL g_daily_scenario(void) { return scenario_number(today.scenario); }
int32_t GAME_CALL g_daily_character(int32_t i);
int32_t GAME_CALL g_daily_character(int32_t i) { return i ? today.partners[i - 1] : today.survivor; }
int32_t GAME_CALL g_daily_difficulty(void);
int32_t GAME_CALL g_daily_difficulty(void) { return today.difficulty; }
