#include "guide.h"

#include <stddef.h>

#include "../platform/port.h"
#include "../port/menus/pointer.h"
#include "pages.h"
#include "parts.h"

int32_t GAME_CALL g_port_player_character(void);         // port/play/play_state.c; -1 outside of play

typedef struct Move { const char *name, *keys, *does; bool only_file_2; } Move;
static const Move moves[] = {
    {.name = "Attack", .keys = "{play:r1} + {attack}"}, {.name = "Next Enemy", .keys = "{play:r1} + {play:l1}"}, {.name = "Aim Ahead", .keys = "{play:r2}"}, {.name = "Special", .keys = "{play:r1} + {play:cross}"},
    {.name = "Reload", .keys = "{play:l1}"}, {.name = "Quick Turn", .keys = "Back + {play:cross}"},
    {.name = "Climb, Open, Take", .keys = "{play:circle}"}, {.name = "Lend a Shoulder", .keys = "{play:circle}"}, {.name = "Let Go", .keys = "{play:cross}"}, {.name = "Break Free", .keys = "Tap {play:circle}"},
    {.name = "Speak", .keys = "{play:square}"}, {.name = "Push", .keys = "Walk against it"},
};

// As the files about them say it in File 2's Training Ground. File 1 has none; what is marked was only found there.
enum { MOST_MOVES = 4 };
static const struct { const char *name; Move moves[MOST_MOVES]; } characters[] = {
    {"KEVIN", {{.name = "Kick", .keys = "{play:r1} + {play:cross}", .does = "Makes an enemy stagger"}, {.name = "Sure Shot", .keys = "{play:r1}, wait, {attack}", .does = "One well-aimed shot with a handgun"},
               {.name = "Elbow", .keys = "{play:r1} + {attack}", .does = "With empty hands: knocks an enemy down", .only_file_2 = true}}},
    {"MARK", {{.name = "Guard", .keys = "{play:r1} + {play:cross}", .does = "Most attacks hurt less"}, {.name = "Full Swing", .keys = "{play:r1}, wait, {attack}", .does = "One mighty blow with a pole or the like"},
              {.name = "Strong Arms", .keys = "Walk against it", .does = "Pushes alone what takes others two", .only_file_2 = true}}},
    {"JIM", {{.name = "Play Dead", .keys = "{play:r1} + {play:cross}, held", .does = "Enemies don't notice you. The virus spreads faster"}, {.name = "Swing On", .keys = "{play:r1} + {attack}, in time", .does = "Blow after blow with a pole or the like", .only_file_2 = true},
             {.name = "Item Search", .keys = "{play:triangle}", .does = "The map shows where items are", .only_file_2 = true}}},
    {"GEORGE", {{.name = "Dodge and Ram", .keys = "{play:r1} + {play:cross}, held", .does = "Draws back, then rams"}, {.name = "Medical Set", .keys = "{play:start}", .does = "Mixes herbs into medicine"}}},
    {"DAVID", {{.name = "Throw Spanner", .keys = "{play:r1} + {play:cross}", .does = "As long as there are spanners"}, {.name = "Knife Combo", .keys = "{play:r1} + {attack}, in time", .does = "Cut after cut, high or low", .only_file_2 = true},
               {.name = "Tool Box", .keys = "{play:start}", .does = "Mends broken items and makes weapons"}}},
    {"ALYSSA", {{.name = "Backstep", .keys = "{play:r1} + {play:cross}", .does = "Jumps back from an attack"}, {.name = "Sure Shot", .keys = "{play:r1}, wait, {attack}", .does = "One well-aimed shot with a handgun"},
                {.name = "Key Pick", .keys = "{play:start}", .does = "Opens locked doors"}}},
    {"YOKO", {{.name = "Escape", .keys = "{play:r1} + {play:cross}", .does = "Slips away from an attack"}, {.name = "Push", .keys = "{play:r1} + {attack}", .does = "With empty hands: pushes an enemy away", .only_file_2 = true},
              {.name = "Knapsack", .keys = "{play:start}", .does = "Holds four more items"}}},
    {"CINDY", {{.name = "Duck", .keys = "{play:r1} + {play:cross}", .does = "Crouches under an attack"}, {.name = "Treat", .keys = "{play:start}", .does = "A herb heals someone beside you on the spot", .only_file_2 = true},
               {.name = "Herb Case", .keys = "{play:start}", .does = "Holds herbs and mixes them"}}},
};
enum { EIGHT = COUNT(characters), INSIDE = 20, LINE = 27, IN_COLUMN = 6, INDENT = 14, NAME_HIGH = 34, MOVE_HIGH = 62, NAME_REACH = 74 };

static int32_t shown;

void guide_open(void) {
    int32_t now = g_port_player_character();
    shown = now >= 0 && now < EIGHT ? now : 0;
}

void guide_turn(int32_t by) { shown = (shown + by + EIGHT) % EIGHT; }

static WordsLook short_keys(void) {
    WordsLook look = PLAIN_WORDS;
    look.style.short_names = true;
    look.size *= 0.88f;
    return look;
}

static void draw_moves(Box where) {
    WordsLook keys = short_keys();
    float width = (where.width - 3 * INSIDE) / 2;
    for (int32_t i = 0; i < (int32_t)COUNT(moves); i++) {
        float x = where.x + INSIDE + (float)(i / IN_COLUMN) * (width + INSIDE), middle = where.y + 10 + LINE * ((float)(i % IN_COLUMN) + 0.5f);
        draw_words(moves[i].name, x, middle, WORDS_LEFT, &PLAIN_WORDS, PALE, 1);
        draw_words(moves[i].keys, x + width, middle, WORDS_RIGHT, &keys, LIGHT, 1);
    }
}

static void draw_character(Box where) {
    WordsLook keys = short_keys();
    float middle_x = where.x + where.width / 2, y = where.y + 10;
    draw_words(characters[shown].name, middle_x, y + NAME_HIGH / 2, WORDS_CENTRE, &HEADING_WORDS, LIGHT, 1);
    part_arrow(ARROW_LEFT, middle_x - NAME_REACH, y + NAME_HIGH / 2, 1);
    part_arrow(ARROW_RIGHT, middle_x + NAME_REACH, y + NAME_HIGH / 2, 1);
    y += NAME_HIGH + 4;
    for (int32_t i = 0; i < MOST_MOVES && characters[shown].moves[i].name; i++) {
        const Move *move = &characters[shown].moves[i];
        if (move->only_file_2 && game_number != 2)
            continue;
        draw_words(move->name, where.x + INSIDE + INDENT, y + LINE / 2, WORDS_LEFT, &PLAIN_WORDS, LIGHT, 1);
        draw_words(move->keys, where.x + where.width - INSIDE - INDENT, y + LINE / 2, WORDS_RIGHT, &keys, LIGHT, 1);
        draw_words(move->does, where.x + INSIDE + INDENT, y + LINE * 1.4f, WORDS_LEFT, &PLAIN_WORDS, DIM, 1);
        y += MOVE_HIGH;
    }
}

void guide_draw(int32_t sheet, Box where) { sheet == GUIDE_MOVES ? draw_moves(where) : draw_character(where); }

void guide_places(int32_t sheet, Box where) {
    if (sheet == GUIDE_MOVES)
        return;
    for (int32_t way = -1; way <= 1; way += 2)
        page_place(0, where.x + where.width / 2 + (float)(way * NAME_REACH) - ARROW, where.y + 10, 2 * ARROW, NAME_HIGH, POINT_BUTTON, way < 0 ? PAD_LEFT : PAD_RIGHT, 1);
}
