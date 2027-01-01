#include "pages.h"

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "../input/input.h"
#include "../input/pointer.h"
#include "../platform/port.h"
#include "../platform/player.h"
#include "larger_pages.h"
#include "parts.h"
#include "question.h"
#include "rooms.h"
#include "written_line.h"

enum { DEEPEST = 6, OPENS_IN = 6 };          // steps a page takes to come up
static const Page *const all[PAGE_COUNT] = {[PAGE_PAUSE] = &pause_page, [PAGE_OPTIONS] = &options_page, [PAGE_LIGHTING] = &lighting_page, [PAGE_ON_SCREEN] = &on_screen_page, [PAGE_ARRANGE] = &arrange_page, [PAGE_AIMING] = &aiming_page, [PAGE_PICTURE] = &picture_page, [PAGE_MOUSE] = &mouse_page, [PAGE_CONTROLLER] = &controller_page, [PAGE_RESOLUTION] = &resolution_page, [PAGE_CONTROLS] = &controls_page, [PAGE_NETWORK] = &network_page, [PAGE_JOIN] = &join_page, [PAGE_HOST] = &host_page, [PAGE_ROOM] = &room_page,
                                             [PAGE_RULES] = &rules_page, [PAGE_JOINING] = &joining_page, [PAGE_LOST] = &lost_page, [PAGE_PARTNERS] = &partners_page, [PAGE_EXIT] = &exit_page, [PAGE_JUKEBOX] = &jukebox_page, [PAGE_PHOTO] = &photo_page, [PAGE_CHEATS] = &cheats_page, [PAGE_DAILY] = &daily_page, [PAGE_VOICE_CHAT] = &voice_page};
static PageName open_pages[DEEPEST];
static int depth;
static int opened_for;                       // steps the page on top has been there
static uint16_t held;
static int repeat_in;
static PagesEnd end;
static bool over_play;

static const Page *top(void) { return depth ? all[open_pages[depth - 1]] : NULL; }
PageName page_on_top(void) { return depth ? open_pages[depth - 1] : NO_PAGE; }
bool pages_are_up(void) { return depth > 0; }

const char *pages_name(void) {
    static char name[40];
    snprintf(name, sizeof name, "%s%s", depth ? top()->name : "", question_is_up() && top() != &exit_page ? " question" : written_line_is_up() ? " line" : page_on_top() == PAGE_ROOM && room_all_ready() ? (room_players(rooms_now()) == rooms_now()->places ? " full" : " ready") :
             page_on_top() == PAGE_JOIN && rooms_are_real() && (rooms_source()->count(LIST_LOCAL) || rooms_source()->count(LIST_ROOMS)) ? " found" : "");
    return name;
}

InputMode pages_mode(void) { return written_line_is_up() ? MODE_TYPING : top()->mode; }

static void show_top(void) {
    opened_for = 0;
    if (depth && top()->open)
        top()->open();
}

void page_open(PageName name) {
    if (depth == DEEPEST)
        stop_program("more than %d of our pages lie over each other", DEEPEST);
    open_pages[depth++] = name;
    show_top();
}

void page_replace(PageName name) {
    open_pages[depth - 1] = name;
    show_top();
}

void pages_leave(PagesEnd why) {
    depth = 0;
    end = why;
}

void page_back(void) {
    page_sound(SOUND_OF_GOING_BACK);
    if (depth == 1) {
        pages_leave(PAGES_DONE);
        return;
    }
    depth--;
    opened_for = OPENS_IN;                   // it was there all the time
}

static void open_first(PageName name, bool in_play) {
    end = PAGES_STAY;
    held = 0xFFFF;                           // the key that opened it is still down
    over_play = in_play;
    page_open(name);
}

bool pages_open_named(const char *name) {
    for (int i = PAGE_PAUSE; i < PAGE_COUNT; i++)
        if (strcmp(all[i]->name, name) == 0) {
            open_first((PageName)i, false);
            return true;
        }
    return false;
}

// ---- The player's keys ---------------------------------------------------------------------------------------------------------------------------------

// The game's own times for a direction that is held (repeat_menu_directions).
static uint16_t repeated(uint16_t pressed) {
    enum { DIRECTIONS = PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT, FIRST = 12, NEXT = 2 };
    if (pressed & DIRECTIONS || !(held & DIRECTIONS)) {
        repeat_in = FIRST;
        return 0;
    }
    if (--repeat_in >= 0)
        return 0;
    repeat_in = NEXT;
    return held & DIRECTIONS;
}

// A click on a tab further on owes a press for each tab on the way. Our pages take them all at once, so that it opens straight away.
static void press_page(uint16_t pressed) {
    const Page *page = top();
    page->press(pressed);
    for (int rest = pressed == PAD_L1 || pressed == PAD_R1 ? pointer_take_rest() : 0; rest > 0 && depth && top() == page; rest--)
        page->press(pressed);
}

void pages_take(uint16_t buttons) {
    uint16_t pressed = buttons & (uint16_t)~held;
    held = buttons;
    pressed |= repeated(pressed);
    // The key that ended a line comes a few steps later as a button too. It must not answer what the page asks next; every other key counts at once.
    enum { DEAF_FOR = 10, ENDS_A_LINE = PAD_CIRCLE | PAD_CROSS | PAD_START };
    static int32_t deaf;
    if (written_line_is_up()) {
        deaf = DEAF_FOR;
    } else if (deaf) {
        pressed &= (uint16_t)~ENDS_A_LINE;
        deaf--;
    }
    if (written_line_is_up())
        written_line_press(pressed);
    else if (depth && pressed && opened_for >= OPENS_IN)
        press_page(pressed);
    question_step();
    if (depth && top()->step)
        top()->step();
    opened_for++;
}

// ---- The mouse -------------------------------------------------------------------------------------------------------------------------------------------

static PointerPlace last_place;
static bool place_waits;

static void give_waiting_place(void) {
    if (place_waits)
        pointer_place(&last_place);
    place_waits = false;
}

void page_place(int32_t item, float x, float y, float width, float height, int32_t kind, int32_t click, int32_t times) {
    give_waiting_place();
    Box b = larger_box((Box){x, y, width, height});
    x = b.x, y = b.y, width = b.width, height = b.height;
    last_place = (PointerPlace){.item = item, .x = (int32_t)floorf(x), .y = (int32_t)floorf(y), .width = (int32_t)ceilf(width), .height = (int32_t)ceilf(height),
                                .kind = kind, .click = click, .times = times};
    place_waits = true;
}

// Full while the mouse is there, and for a moment after it has gone: a button that is only brushed lights up too.
float page_shine(Box w) {
    enum { FADES_IN = 7, MOST_LIT = 24 };                                   // steps
    static struct { int32_t x, y, width, height; uint32_t lit_at; } lit[MOST_LIT];
    int32_t x = (int32_t)floorf(w.x), y = (int32_t)floorf(w.y), width = (int32_t)ceilf(w.width), height = (int32_t)ceilf(w.height);
    uint32_t now = game_step();
    int oldest = 0, own = -1;
    for (int i = 0; i < MOST_LIT; i++) {
        if (lit[i].x == x && lit[i].y == y && lit[i].width == width && lit[i].height == height)
            own = i;
        if (lit[i].lit_at < lit[oldest].lit_at)
            oldest = i;
    }
    if (input_pointer_shows() && pointer_crossed(x, y, width, height)) {
        own = own < 0 ? oldest : own;
        lit[own].x = x, lit[own].y = y, lit[own].width = width, lit[own].height = height;
        lit[own].lit_at = now + 1;                                          // 0 is never
    }
    uint32_t gone = own < 0 || !lit[own].lit_at ? FADES_IN : now + 1 - lit[own].lit_at;
    return gone >= FADES_IN ? 0 : 1 - (float)gone / FADES_IN;
}

void page_wheel(int32_t up, int32_t down) {
    last_place.wheel_up = (uint16_t)up;
    last_place.wheel_down = (uint16_t)down;
}

void page_lifts(void) { last_place.lifts = true; }

void pages_find(void) {
    pointer_menu(OUR_PAGES + (int32_t)open_pages[depth - 1], opened_for >= OPENS_IN ? MENU_READY : MENU_BUSY, 0, 0, 0);
    larger_begin();
    top()->places();
    part_keys_places();
    give_waiting_place();
    larger_end();
}

uint16_t pages_back_buttons(void) { return PAD_CROSS; }
void pages_mark(int32_t item) { top()->mark(item); }
void pages_drag(int32_t item, int32_t part) {
    if (top()->drag)
        top()->drag(item, part);
}

// ---- What the game calls (port/play/our_pause.c) -----------------------------------------------------------------------------------------------------------

void GAME_CALL g_our_page_sound(int32_t sound);
void page_sound(PageSound sound) {
    static int32_t played_at = -1;               // once a step is enough, however many presses it had
    if (played_at == (int32_t)game_step())
        return;
    played_at = (int32_t)game_step();
    g_our_page_sound((int32_t)sound);
}

// The key for CHEATS opens the game's menu as the one for PAUSE does; which page then comes is settled here.
static bool cheats_wanted;
void pages_want_cheats(void) { cheats_wanted = true; }
void GAME_CALL g_pages_open_pause(void) {
    open_first(cheats_wanted ? PAGE_CHEATS : PAGE_PAUSE, true);
    cheats_wanted = false;
}
void GAME_CALL g_pages_open_network(void) {
    rooms_use(&real_rooms);
    open_first(PAGE_NETWORK, false);
}
// After a match: the room still stands, and everybody is back in it.
int32_t GAME_CALL g_pages_open_room_again(void);
int32_t GAME_CALL g_pages_open_room_again(void) {
    bool at_server = rooms_come_back();
    if (!at_server && !room_is_open())
        return false;
    g_pages_open_network();
    page_open(at_server ? PAGE_JOIN : PAGE_ROOM);
    return true;
}
void pages_open_rules(void) { open_first(PAGE_RULES, false); }
void GAME_CALL g_pages_open_partners(void) { open_first(PAGE_PARTNERS, false); }
void GAME_CALL g_pages_open_daily(void);
void GAME_CALL g_pages_open_daily(void) { open_first(PAGE_DAILY, false); }
void GAME_CALL g_pages_open_exit(void) { open_first(PAGE_EXIT, false); }
void GAME_CALL g_pages_open_options(void) { open_first(PAGE_OPTIONS, false); }
bool pages_are_over_play(void) { return over_play; }

// PAGES_STAY while a page is up, and after it once why the last one went.
int32_t GAME_CALL g_pages_end(void) {
    PagesEnd why = end;
    end = PAGES_STAY;
    return why;
}

int32_t GAME_CALL g_pages_are_up(void) { return pages_are_up(); }
int32_t GAME_CALL g_pages_mode(void) { return pages_mode(); }
void GAME_CALL g_pages_find(void) { pages_find(); }

void GAME_CALL g_pages_draw(void) {
    if (!depth)
        return;
    float part = (float)opened_for / OPENS_IN;
    draw_solidity(part < 1 ? part : 1);
    larger_begin();
    top()->draw();
    larger_end();
    written_line_draw();
    draw_solidity(1);
}
