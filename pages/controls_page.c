// CONTROLS: every key for play, on two sheets: what the character does, and the partners. Q and E turn them. Enter, or a click, waits for the new one. A key that something else has goes to it in exchange, and both rows
// shine for a moment, so nothing is ever left without a key unseen.
#include <stddef.h>
#include <stdio.h>

#include "../input/controller_keys.h"
#include "../input/controls.h"
#include "../input/input.h"
#include "../platform/player.h"
#include "../platform/port.h"
#include "../port/menus/pointer.h"
#include "guide.h"
#include "pages.h"
#include "parts.h"

typedef struct Row { const char *action, *name; } Row;
static const Row character[] = {
    {"move_forward", "Forward"}, {"move_back", "Back"}, {"move_left", "Left"}, {"move_right", "Right"}, {"run", "Run"}, {"walk", "Walk"}, {"quick_turn", "Quick Turn"},
    {"ready", "Aim"}, {"attack", "Attack"}, {"ready_ahead", "Aim Ahead"}, {"reload", "Reload"}, {"action", "Action"},
    {"inventory", "Inventory"}, {"map", "Map"}, {"change_camera", "Camera"}, {"pause", "Pause"}, {"weapon_next", "Next Weapon"}, {"weapon_before", "Prev Weapon"},
    {"pocket_1", "Item 1"}, {"pocket_2", "Item 2"}, {"pocket_3", "Item 3"}, {"pocket_4", "Item 4"}, {"screenshot", "Screenshot"},
    {"fast_forward", "Fast Forward"},
};
static const Row partners[] = {
    {"call_go", "Go"}, {"call_come", "Come"}, {"call_help", "Help"}, {"call_thanks", "Thanks"}, {"speak", "Ad-Lib"},
    {"call_partner_1", "Call Partner 1"}, {"call_partner_2", "Call Partner 2"}, {"call_partner_3", "Call Partner 3"}, {"call_partner", "Call by Name"},
    {"partner_orders", "Orders"}, {"show_allies", "Show Allies"}, {"talk", "Voice Chat"},
};
static const struct { const Row *rows; int32_t count, in_column; } sheets[] = {{character, COUNT(character), 12}, {partners, COUNT(partners), 6}};
static const char *const tabs[] = {"CONTROLS", "PARTNERS", "MOVES", "SPECIALS"};
enum { SHEETS = COUNT(sheets), TABS = SHEETS + GUIDE_SHEETS, GUIDE_HIGH = 244 };         // after the sheets of keys the guide
enum { MIDDLE_X = 320, KEYS_Y = 420, KEYS_X = 270, TOP = 70, WIDTH = 508, LEFT = MIDDLE_X - WIDTH / 2, INSIDE = 14, APART = 27, BETWEEN = 12, COLUMN_WIDTH = (WIDTH - 2 * INSIDE - BETWEEN) / 2, INDENT = 14, SHINES_FOR = 40, WAITS_FOR = 150 };

static int32_t sheet, marked, waits_for = -1;
static bool waits_for_button;                 // of a controller, not for a key
static uint32_t waits_until;
static int changed[2] = {-1, -1};             // actions
static uint32_t shines_until;

static int action_of(int32_t row) { return action_named(sheets[sheet].rows[row].action); }
static bool uses_keyboard(void) { return input_last_device() < FIRST_CONTROLLER; }

// The key for this row in { }, as words are written. With a controller the game's TYPE decides which of the PS2's buttons does it.
int32_t GAME_CALL g_port_buttons_for_layout(int32_t wanted);
static uint16_t ps2_button(int action) { return (uint16_t)g_port_buttons_for_layout(actions[action].buttons); }
static void write_key(int32_t row, char *to, size_t room) {
    if (uses_keyboard()) {
        snprintf(to, room, controls.sources[action_of(row)][0] ? "{%s}" : "-", sheets[sheet].rows[row].action);
        return;
    }
    Source source = controller_key_of(action_of(row), ps2_button(action_of(row)));
    snprintf(to, room, source ? "{source %d}" : "-", source);
}

static Box row_box(int32_t i) {
    return (Box){(float)(LEFT + INSIDE + i / sheets[sheet].in_column * (COLUMN_WIDTH + BETWEEN)), (float)(TOP + i % sheets[sheet].in_column * APART), COLUMN_WIDTH, APART - 1};
}

static bool shows_guide(void) { return sheet >= SHEETS; }
static Box guide_box(void) { return (Box){LEFT, TOP - 10, WIDTH, GUIDE_HIGH}; }

static void open(void) {
    sheet = marked = 0;
    guide_open();
}

static void mark(int32_t item) {
    if (item != marked && waits_for < 0)
        page_sound(SOUND_OF_MOVING);
    marked = waits_for < 0 ? item : marked;
}

// ---- A new key ----------------------------------------------------------------------------------------------------------------------------------------------

static void give(int action, Source source) {
    Source old = controls.sources[action][0];
    controls_set(action, 0, source);                 // first: what is asked next counts only the keys that an action has
    int other = source == old ? -1 : controls_other_action(action, source);
    for (int k = 0; other >= 0 && k < SOURCES_EACH; k++)
        if (controls.sources[other][k] == source)
            controls_set(other, k, old);
    for (int k = 1; k < SOURCES_EACH; k++)
        if (controls.sources[action][k] == source)
            controls_set(action, k, old);
    changed[0] = action;
    changed[1] = other;
    shines_until = game_step() + SHINES_FOR;
    player_controls_changed();
    page_sound(SOUND_OF_CHOOSING);
}

static void give_button(int action, Source source) {
    changed[1] = controller_key_set(action, ps2_button(action), source);
    changed[0] = action;
    shines_until = game_step() + SHINES_FOR;
    player_controls_changed();
    page_sound(SOUND_OF_CHOOSING);
}

static void take_new_key(void) {
    enum { ESCAPE = 41 };
    // On a controller every button can be the new one, so none is left for thinking better of it: that goes by itself after five seconds
    if (waits_for >= 0 && waits_for_button && game_step() > waits_until) {
        input_catch_nothing();
        waits_for = -1;
        page_sound(SOUND_OF_GOING_BACK);
    }
    Source source = waits_for < 0 ? NO_SOURCE : input_caught();
    if (source == NO_SOURCE)
        return;
    int action = action_of(waits_for);
    waits_for = -1;
    // Escape leaves things as they are, but it can be put back to where it was at first
    if (waits_for_button ? source < PAD_SOURCES : source >= PAD_SOURCES || (source == ESCAPE && action != action_named("pause")))
        page_sound(SOUND_OF_GOING_BACK);
    else if (waits_for_button)
        give_button(action, source);
    else
        give(action, source);
}

// ---- The page -----------------------------------------------------------------------------------------------------------------------------------------------

static void press(uint16_t buttons) {
    if (waits_for >= 0)
        return;
    if (buttons & (PAD_L1 | PAD_R1)) {
        sheet = (sheet + (buttons & PAD_R1 ? 1 : TABS - 1)) % TABS;
        marked = 0;
        page_sound(SOUND_OF_MOVING);
        return;
    }
    if (shows_guide() && !(buttons & PAD_CROSS)) {
        if (sheet - SHEETS == GUIDE_CHARACTERS && buttons & (PAD_LEFT | PAD_RIGHT)) {
            guide_turn(buttons & PAD_RIGHT ? 1 : -1);
            page_sound(SOUND_OF_MOVING);
        }
        return;
    }
    if (buttons & PAD_CROSS) {
        page_back();
        return;
    }
    int32_t rows = sheets[sheet].count, lines = sheets[sheet].in_column;
    int32_t column = marked / lines, line = marked % lines, in_column = column ? rows - lines : lines;
    if (buttons & PAD_CIRCLE) {
        waits_for = marked;
        waits_for_button = !uses_keyboard();
        waits_until = game_step() + WAITS_FOR;
        input_catch_next();
        page_sound(SOUND_OF_CHOOSING);
    } else if (buttons & (PAD_UP | PAD_DOWN)) {
        mark(column * lines + (line + (buttons & PAD_UP ? in_column - 1 : 1)) % in_column);
    } else if (buttons & (PAD_LEFT | PAD_RIGHT)) {
        int32_t to = (column ? 0 : lines) + line;
        mark(to < rows ? to : rows - 1);
    }
}

static void draw(void) {
    static const KeyHint keyboard[] = {{"{circle} Change", PAD_CIRCLE}, {"{pages:l1} {pages:r1} Page", PAD_R1}, {"{cross} Back", PAD_CROSS}},
                         controller[] = {{"{circle} Change", PAD_CIRCLE}, {"{pages:l1} {pages:r1} Page", PAD_R1}, {"{cross} Back", PAD_CROSS}};
    WordsLook keys = PLAIN_WORDS;
    keys.style.short_names = true;               // the columns are narrow, so that the room stays free
    part_tabs(tabs, TABS, sheet);
    if (shows_guide()) {
        static const KeyHint reads[] = {{"{pages:l1} {pages:r1} Page", PAD_R1}, {"{cross} Back", PAD_CROSS}},
                             turns[] = {{"{left}{right} Character", 0}, {"{pages:l1} {pages:r1} Page", PAD_R1}, {"{cross} Back", PAD_CROSS}};
        bool of_characters = sheet - SHEETS == GUIDE_CHARACTERS;
        part_window(guide_box());
        guide_draw(sheet - SHEETS, guide_box());
        part_keys(of_characters ? turns : reads, of_characters ? COUNT(turns) : COUNT(reads), KEYS_X, KEYS_Y, 460);
        return;
    }
    part_window((Box){LEFT, TOP - 10, WIDTH, sheets[sheet].in_column * APART + 20});
    for (int32_t i = 0; i < sheets[sheet].count; i++) {
        Box box = row_box(i);
        float middle = box.y + box.height / 2;
        bool lit = i == marked;
        char key[40];
        write_key(i, key, sizeof key);
        if (lit)
            part_lit_box(box, 1);
        if (!lit && game_step() < shines_until && (action_of(i) == changed[0] || action_of(i) == changed[1] || (!uses_keyboard() && changed[1] >= 0 && input_controller_action(ps2_button(action_of(i)), actions[action_of(i)].stick) == changed[1])))
            part_shine(box, (float)(shines_until - game_step()) / SHINES_FOR);
        draw_words(sheets[sheet].rows[i].name, box.x + INDENT, middle, WORDS_LEFT, &PLAIN_WORDS, lit ? LIGHT : PALE, 1);
        if (i == waits_for)
            draw_words(waits_for_button ? "Press a Button" : "Press a Key", box.x + box.width - INDENT, middle, WORDS_RIGHT, &PLAIN_WORDS, GREEN, game_step() / 12 % 2 ? 1 : 0.6f);
        else
            draw_words(key, box.x + box.width - INDENT, middle, WORDS_RIGHT, &keys, lit ? LIGHT : PALE, 1);
    }
    if (uses_keyboard())
        part_keys(keyboard, COUNT(keyboard), KEYS_X, KEYS_Y, 500);
    else
        part_keys(controller, COUNT(controller), KEYS_X, KEYS_Y, 500);
}

static void places(void) {
    if (waits_for < 0)
        part_tabs_places(tabs, TABS, sheet);
    if (shows_guide()) {
        guide_places(sheet - SHEETS, guide_box());
        return;
    }
    for (int32_t i = 0; i < sheets[sheet].count && waits_for < 0; i++) {
        Box box = row_box(i);
        page_place(i, box.x, box.y, box.width, box.height, POINT_ROW, PAD_CIRCLE, 1);
    }
}

const Page controls_page = {"controls", MODE_PAGES, open, press, take_new_key, draw, places, mark, NULL};
