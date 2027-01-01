#include "pointer.h"

#include <math.h>
#include <stddef.h>

#include "pad.h"

enum { MOST_PLACES = 96, WHOLE = 1000, FIRST_SECOND = 30, MOST_PRESSES = 8 };
static const float REALLY_MOVED = 3;            // dots: a hand that clicks shakes
static const float LIFTED_AFTER = 8;

static PointerPlace places[MOST_PLACES];
static int place_count;
static struct {
    int32_t name;
    MenuState state;
    uint16_t wheel_up, wheel_down, elsewhere;
    bool scrolls, question, changes_much;
} menu;
static PointerGame game;
static bool marked_answer;                      // the pointer has marked an answer of a question and lies on it still
static uint32_t time_now;
static float now_x = -1, now_y = -1;            // the pointer
enum { MOST_STOPS = 32 };
static struct { float x, y; } went[MOST_STOPS];  // where it has been since the last step, the first of it where that step found it
static int stops;

// The menu as it opened, so that a click meant for the one before does not choose on it
static struct { int32_t name; bool ready; uint32_t since; float x, y; bool moved; bool asked; int32_t first_choice; } opened;

// The presses a click or the wheel still owes: one a step, each followed by a step without, and only while the menu takes them.
static struct { uint16_t buttons; int left; bool pause; int32_t menu; } owed;
static struct { bool any, on_place; int32_t menu; float x, y; PointerPlace place; } down;       // where the button went down
static struct { bool active; float into_grip; } dragged;                            // with down.place
static bool lifted;                             // down.place is on its way with the pointer
static bool dropped;                            // the last thing the mouse did: menus that come up now are its own doing

void pointer_begin(const PointerGame *with, uint32_t now) {
    if (menu.state == NO_MENU)
        opened.name = 0;                        // whatever comes next has opened anew
    game = *with;
    time_now = now;
    place_count = 0;
    went[0].x = now_x;
    went[0].y = now_y;
    stops = 1;
    menu.state = NO_MENU;
    menu.name = 0;
    menu.scrolls = menu.question = menu.changes_much = false;
}

void pointer_menu(int32_t name, MenuState state, uint16_t wheel_up, uint16_t wheel_down, uint16_t click_elsewhere) {
    menu.name = name;
    menu.state = state;
    menu.wheel_up = wheel_up;
    menu.wheel_down = wheel_down;
    menu.elsewhere = click_elsewhere;
    if (name != opened.name) {
        opened.name = name;
        opened.ready = opened.moved = opened.asked = marked_answer = false;
        opened.x = now_x;
        opened.y = now_y;
    }
    if (state == MENU_READY && !opened.ready) {
        opened.ready = true;
        opened.since = time_now;
    }
}

void pointer_scrolls(void) { menu.scrolls = true; }
void pointer_question(bool changes_much, int32_t marked) {
    if (!opened.asked) {
        opened.asked = true;
        opened.first_choice = marked;
    }
    menu.question = true;
    menu.changes_much = changes_much;
}

void pointer_place(const PointerPlace *place) {
    if (place_count < MOST_PLACES)
        places[place_count++] = *place;
}

const PointerPlace *pointer_place_at(int i) { return i < place_count ? &places[i] : NULL; }
uint16_t pointer_back(void) { return game.back ? game.back() : PAD_CROSS; }
MenuState pointer_state(void) { return menu.state; }
bool pointer_asks(void) { return menu.question; }
int32_t pointer_menu_name(void) { return menu.state == NO_MENU ? 0 : menu.name; }

// ---- Places -----------------------------------------------------------------------------------------------------------------------

static bool holds(const PointerPlace *p, float x, float y) {
    return x >= (float)p->x && x < (float)(p->x + p->width) && y >= (float)p->y && y < (float)(p->y + p->height) &&
           (!p->outline || game.is_solid(p->item, (int32_t)x, (int32_t)y));
}

static bool grip_holds(const PointerPlace *p, float x, float y) {
    return p->kind == POINT_SCROLL && x >= (float)p->x && x < (float)(p->x + p->width) && y >= (float)p->grip &&
           y < (float)(p->grip + p->grip_length);
}

static const PointerPlace *under(float x, float y) {
    if (menu.state != MENU_READY)
        return NULL;
    // A bar's grip at its end lies over the arrow there
    for (int i = 0; i < place_count; i++)
        if (grip_holds(&places[i], x, y))
            return &places[i];
    for (int i = 0; i < place_count; i++)
        if (holds(&places[i], x, y))
            return &places[i];
    return NULL;
}

static bool can_be_marked(const PointerPlace *p) { return p->kind == POINT_ROW || p->kind == POINT_SLIDER; }

static bool same(const PointerPlace *a, const PointerPlace *b) {
    return a->item == b->item && a->kind == b->kind && a->x == b->x && a->y == b->y && a->click == b->click;
}

static void mark(const PointerPlace *p) {
    if (p && can_be_marked(p))
        game.mark(p->item);
}

// Along the way the pointer went in this step, from its end back. A fast hand crosses whole rows between two steps.
static const PointerPlace *along_way(bool (*wanted)(const PointerPlace *p, const void *with), const void *with) {
    enum { STRIDE = 3 };
    for (int i = stops - 1; i > 0; i--) {
        float across = went[i - 1].x - went[i].x, down_by = went[i - 1].y - went[i].y;
        int parts = (int)(hypotf(across, down_by) / STRIDE) + 1;
        for (int part = 0; part < parts; part++) {
            const PointerPlace *p = under(went[i].x + across * (float)part / (float)parts, went[i].y + down_by * (float)part / (float)parts);
            if (p && wanted(p, with))
                return p;
        }
    }
    return NULL;
}

static bool is_markable(const PointerPlace *p, const void *with) {
    (void)with;
    return can_be_marked(p);
}

static bool is_box(const PointerPlace *p, const void *with) {
    const PointerPlace *box = with;
    return p->x == box->x && p->y == box->y && p->width == box->width && p->height == box->height;
}

// ---- Sliders and bars --------------------------------------------------------------------------------------------------------------

static void drag(const PointerPlace *p, float x, float y) {
    float part;
    if (p->kind == POINT_SLIDER) {
        part = (x - (float)p->x) / (float)p->width;
    } else {
        float way = (float)(p->height - p->grip_length);
        part = way > 0 ? (y - dragged.into_grip - (float)p->y) / way : 0;
    }
    game.drag(p->item, (int32_t)(fminf(fmaxf(part, 0), 1) * WHOLE + 0.5f));
}

// A grip is taken where it is touched and stays there until the mouse moves. Beside it, the bar comes to the pointer.
static void take_bar(const PointerPlace *p, float x, float y) {
    dragged.active = true;
    bool on_grip = grip_holds(p, x, y);
    dragged.into_grip = on_grip ? y - (float)p->grip : (float)p->grip_length / 2;
    if (!on_grip)
        drag(p, x, y);
}

// The bar as it is now, wherever the mouse has gone: it keeps the mouse until the button comes up.
static const PointerPlace *dragged_place(void) {
    for (int i = 0; i < place_count && menu.state == MENU_READY && menu.name == down.menu; i++)
        if (places[i].item == down.place.item && places[i].kind == down.place.kind)
            return &places[i];
    return NULL;
}

// ---- Things that are picked up --------------------------------------------------------------------------------------------------------

static bool is_picked_up(float x, float y) {
    return down.any && down.on_place && down.place.lifts && (lifted || hypotf(x - down.x, y - down.y) >= LIFTED_AFTER);
}

static bool still_there(void) {
    for (int i = 0; i < place_count && menu.state == MENU_READY && menu.name == down.menu; i++)
        if (places[i].lifts && same(&places[i], &down.place))
            return true;
    return false;
}

void pointer_put_back(void) {
    if (lifted)
        down.any = false;                       // the button is still down, but on nothing
    lifted = false;
}

bool pointer_lifted(int32_t *item, float *x, float *y) {
    if (lifted && !still_there())
        pointer_put_back();
    *item = down.place.item;
    *x = now_x;
    *y = now_y;
    return lifted;
}

// ---- The mouse -----------------------------------------------------------------------------------------------------------------------

void pointer_rests(float x, float y) {
    if (!down.any)
        mark(under(x, y));
}

void pointer_went(float x, float y) {
    now_x = x;
    now_y = y;
    stops += stops < MOST_STOPS;
    went[stops - 1].x = x;
    went[stops - 1].y = y;
    opened.moved |= hypotf(x - opened.x, y - opened.y) >= REALLY_MOVED;
}

void pointer_moved(float x, float y) {
    if (dragged.active) {
        const PointerPlace *p = dragged_place();
        if (p)
            drag(p, x, y);
        return;
    }
    if (is_picked_up(x, y)) {
        lifted = true;
        return;
    }
    // Only to brush Yes must not leave it marked for the next press of Enter
    const PointerPlace *p = under(x, y);
    bool on_answer = p && can_be_marked(p);
    if (menu.changes_much && marked_answer && !on_answer)
        game.mark(opened.first_choice);
    marked_answer = menu.changes_much && on_answer;
    if (!on_answer && !menu.question && !down.any)
        mark(along_way(is_markable, NULL));     // the last row it crossed, though it has left it again
    pointer_rests(x, y);
}

// A click that was meant for the screen before: this one has only just opened, and the mouse has not moved since.
static bool comes_too_soon(void) {
    return !opened.moved && (menu.changes_much || (!dropped && time_now - opened.since < FIRST_SECOND));
}

const PointerPlace *pointer_over(void) { return comes_too_soon() ? NULL : under(now_x, now_y); }

bool pointer_crossed(int32_t x, int32_t y, int32_t width, int32_t height) {
    const PointerPlace box = {.x = x, .y = y, .width = width, .height = height};
    const PointerPlace *over = pointer_over();
    return (over && is_box(over, &box)) || (!comes_too_soon() && along_way(is_box, &box));
}

void pointer_woken(float x, float y) {
    opened.moved = false;
    opened.x = now_x = x;
    opened.y = now_y = y;
}

void pointer_pressed(float x, float y) {
    now_x = x;
    now_y = y;
    down.any = down.on_place = false;
    if (menu.state != MENU_READY || comes_too_soon())
        return;
    const PointerPlace *p = under(x, y);
    dropped = false;
    down.any = true;
    down.on_place = p != NULL;
    down.menu = menu.name;
    down.x = x;
    down.y = y;
    if (!p)
        return;
    down.place = *p;
    mark(p);
    if (p->kind == POINT_SLIDER || p->kind == POINT_SCROLL)
        take_bar(p, x, y);
}

static void press(uint16_t buttons, int times) {
    owed.buttons = buttons;
    owed.left = !buttons ? 0 : times < MOST_PRESSES ? times : MOST_PRESSES;
    owed.menu = menu.name;
}

void pointer_let_go(float x, float y) {
    if (dragged.active && (x != down.x || y != down.y))
        pointer_moved(x, y);
    if (is_picked_up(x, y)) {
        down.any = lifted = false;
        if (still_there())
            game.drop(down.place.item, (int32_t)x, (int32_t)y);
        dropped = true;
        return;
    }
    bool click = down.any && !dragged.active && menu.state == MENU_READY && menu.name == down.menu;
    down.any = dragged.active = false;
    if (!click)
        return;
    const PointerPlace *p = under(x, y);
    if (!p && !down.on_place) {
        press(menu.elsewhere, 1);
    } else if (p && down.on_place && same(p, &down.place) && p->kind != POINT_HELD) {
        mark(p);
        press(p->click == POINT_GOES_BACK ? pointer_back() : (uint16_t)p->click, p->times > 0 ? p->times : 1);
    }
}

void pointer_wheel(int notches, float x, float y) {
    const PointerPlace *p = under(x, y);
    if (menu.state != MENU_READY || notches == 0)
        return;
    bool own = p && (p->wheel_up | p->wheel_down);
    if (menu.scrolls && !own) {
        game.scroll(-notches);
        return;
    }
    if (own)
        mark(p);
    uint16_t up = own ? p->wheel_up : menu.wheel_up, back = own ? p->wheel_down : menu.wheel_down;
    press(notches > 0 ? up : back, notches > 0 ? notches : -notches);
}

bool pointer_is_busy(void) { return owed.left > 0 || owed.pause; }
int pointer_take_rest(void) {
    int rest = owed.left;
    owed.left = 0;
    return rest;
}

// The arrow that the mouse button holds, for as long as the pointer stays on it
static const PointerPlace *held_place(void) {
    const PointerPlace *p = down.any && down.on_place && down.place.kind == POINT_HELD ? under(now_x, now_y) : NULL;
    return p && menu.name == down.menu && same(p, &down.place) ? p : NULL;
}

int pointer_stick(void) {
    const PointerPlace *p = held_place();
    return p && p->click > POINT_STICK ? p->click - POINT_STICK : 0;
}

uint16_t pointer_buttons(void) {
    // Presses for a menu that is gone are dropped
    if (menu.state == NO_MENU || menu.name != owed.menu)
        owed.left = 0;
    uint16_t buttons = 0;
    const PointerPlace *p = held_place();
    if (p && p->click < POINT_STICK)
        buttons = (uint16_t)p->click;
    if (owed.pause) {
        owed.pause = false;
    } else if (owed.left && menu.state == MENU_READY) {
        buttons |= owed.buttons;
        owed.left--;
        owed.pause = true;
    }
    return buttons;
}

void pointer_forget(void) {
    lifted = false;
    owed.left = 0;
    owed.pause = false;
    down.any = dragged.active = false;
}
