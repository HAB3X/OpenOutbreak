#include "input.h"

#include <math.h>
#include <string.h>

#include "controls.h"

enum {
    MOST_EVENTS = 256,
    MOST_NOTCHES = 60,           // of the wheel, waiting
    MOST_TAPS = 4,               // where a notch is a key press: a spin of a free wheel must not run on for seconds
    LISTENS_NOT = 16,            // refreshes without a step, about a quarter of a second: the game was loading
    MENU_WAIT = 24,              // refreshes a press waits for a menu to open
    TURN_WAIT = 90,              // and for one to carry out the presses before: about as many as a player still has in mind
};
static const float PRESSED = 0.5f, LET_GO = 0.4f;       // of a stick's way; apart, so that a shaky one does not flicker
static const float TRIGGER_PRESSED = 0.15f, TRIGGER_LET_GO = 0.1f;     // the PS2's L2 and R2 are buttons, down at a touch

typedef enum EventKind { EVENT_BUTTON, EVENT_AXIS, EVENT_MOVED, EVENT_WHEEL, EVENT_DEVICE_GONE } EventKind;
typedef struct Event {
    EventKind kind;
    int device;
    Source source;
    bool down;
    float x, y, amount;
    uint32_t time;
} Event;

static Event events[MOST_EVENTS];
static unsigned first_event, event_count;
static uint32_t time_now, last_step_time;

static uint16_t held_by[SOURCE_COUNT];                  // a bit for each device
static float amounts[MOST_DEVICES][SOURCE_COUNT - PAD_AXES];
static bool changed[SOURCE_COUNT], went_down[SOURCE_COUNT];         // in this step
static bool spent[SOURCE_COUNT];                        // held since another mode, where it did something else
static bool switched_on[ACTION_COUNT];
static bool holds_alt[2], holds_command[2];             // as they are now, left and right
static Source went_down_with[KEY_COUNT];                // WITH_ALT or WITH_COMMAND, for a key that went down so
static bool plays_original;
static uint16_t back_buttons;                           // what the key for going back presses, while it is held
static InputMode last_mode;

static float mouse_x = -1, mouse_y = -1, motion_across, motion_down, wheel_part;
static int last_device;
static bool mouse_last, pointer_now, catching;
static bool kept_down[SOURCE_COUNT];                    // held since play was left for a menu
static bool returned;                                   // the window is in front again, and the mouse has not moved yet
static bool swallowed[MOUSE_FORWARD - MOUSE_LEFT + 1];  // this mouse button only woke the pointer or the window
static bool mark_waits;                                 // the row under the pointer is still to be marked: the menu was not ready
static int32_t last_menu;
static Source caught;

static bool is_trigger(Source source) { return source > PAD_AXES + 8 && source < SOURCE_COUNT; }
static float pressed_from(Source source) { return is_trigger(source) ? TRIGGER_PRESSED : PRESSED; }
static float let_go_under(Source source) { return is_trigger(source) ? TRIGGER_LET_GO : LET_GO; }

// ---- Events, as they come -------------------------------------------------------------------------------------------------------

static bool turns_at(const Event *e) { return e->amount > pressed_from(e->source); }

static void add(Event event) {
    event.time = time_now;
    Event *last = event_count ? &events[(first_event + event_count - 1) % MOST_EVENTS] : NULL;
    bool same = last && last->kind == event.kind && last->source == event.source && last->device == event.device;
    bool goes_on = event.kind == EVENT_MOVED || (event.kind == EVENT_AXIS && turns_at(&event) == (last && turns_at(last)));
    if (same && event.kind == EVENT_WHEEL) {
        last->amount = fminf(last->amount + event.amount, MOST_NOTCHES);
        return;
    }
    if (same && goes_on) {
        *last = event;                  // only where it ended counts
        return;
    }
    if (event_count == MOST_EVENTS) {   // far more than fingers can do in the time; the oldest goes
        first_event = (first_event + 1) % MOST_EVENTS;
        event_count--;
    }
    events[(first_event + event_count++) % MOST_EVENTS] = event;
}

static void used(int device, bool mouse) {
    last_device = device;
    mouse_last = mouse;
}

static bool catch(Source source) {
    if (!catching)
        return false;
    caught = source;
    catching = false;
    return true;
}

// Alt or Command with a key is a key of its own, but only where the player's controls have it.
static Source with_others(Source key, bool down) {
    enum { LEFT_ALT = 226, LEFT_COMMAND, RIGHT_ALT = 230, RIGHT_COMMAND };
    if (key == LEFT_ALT || key == RIGHT_ALT)
        holds_alt[key == RIGHT_ALT] = down;
    if (key == LEFT_COMMAND || key == RIGHT_COMMAND)
        holds_command[key == RIGHT_COMMAND] = down;
    if (down) {
        Source added = holds_alt[0] || holds_alt[1] ? WITH_ALT : holds_command[0] || holds_command[1] ? WITH_COMMAND : 0;
        went_down_with[key] = 0;
        for (int i = 0; added && i < ACTION_COUNT * SOURCES_EACH; i++)
            if (controls.sources[i / SOURCES_EACH][i % SOURCES_EACH] == key + added)
                went_down_with[key] = added;
    }
    return (Source)(key + went_down_with[key]);
}

static bool takes_digits;
static int32_t digits[8];
static unsigned digit_count;

void input_take_digits(bool take) {
    takes_digits = take;
    digit_count = 0;
}

int32_t input_next_digit(void) {
    if (!digit_count)
        return NO_DIGIT;
    int32_t first = digits[0];
    memmove(digits, digits + 1, --digit_count * sizeof *digits);
    return first;
}

static bool take_digit(int device, Source source) {
    enum { KEY_1 = 30, KEY_0 = 39, KEY_RUB_OUT = 42, PAD_KEY_1 = 89, PAD_KEY_0 = 98 };          // as USB counts them
    bool in_row = source >= KEY_1 && source <= KEY_0, in_block = source >= PAD_KEY_1 && source <= PAD_KEY_0;
    if (!takes_digits || device >= FIRST_CONTROLLER || !(in_row || in_block || source == KEY_RUB_OUT))
        return false;
    if (digit_count < sizeof digits / sizeof *digits)
        digits[digit_count++] = source == KEY_RUB_OUT ? RUBBED_OUT : (source - (in_row ? KEY_1 : PAD_KEY_1) + 1) % 10;
    return true;
}

static void button(int device, Source source, bool down, float x, float y) {
    if (down && (catch(source) || take_digit(device, source)))
        return;
    add((Event){.kind = EVENT_BUTTON, .device = device, .source = source, .down = down, .x = x, .y = y});
}

void input_button(int device, Source source, bool down) {
    if (down)
        used(device, false);
    button(device, source < KEY_COUNT ? with_others(source, down) : source, down, 0, 0);
}

void input_axis(int device, Source source, float amount) {
    if (amount > pressed_from(source)) {
        used(device, false);
        if (catch(source))
            return;
    }
    add((Event){.kind = EVENT_AXIS, .device = device, .source = source, .amount = amount});
}

// A click while no pointer can be seen brings it back and chooses nothing; nor does the click that brings the window to the front. Only
// where a click anywhere counts, at the title and in films, there is nothing to choose by mistake.
static bool only_wakes(Source source) {
    bool hidden = source == MOUSE_LEFT && pointer_now && !mouse_last && last_mode != MODE_TITLE && last_mode != MODE_SCENE;
    bool wakes = hidden || returned;
    returned = false;
    return wakes;
}

void input_mouse_button(Source source, bool down, float x, float y) {
    unsigned i = source - MOUSE_LEFT;
    if (down) {
        swallowed[i] = only_wakes(source);
        if (swallowed[i])
            pointer_woken(x, y);
        used(KEYBOARD_AND_MOUSE, true);
    }
    if (!swallowed[i])
        button(KEYBOARD_AND_MOUSE, source, down, x, y);
}

void input_mouse_moved(float x, float y, float across, float down) {
    if (across == 0 && down == 0)
        return;
    returned = false;
    used(KEYBOARD_AND_MOUSE, true);
    motion_across += across;
    motion_down += down;
    add((Event){.kind = EVENT_MOVED, .x = x, .y = y});
}

static bool in_menus(InputMode mode) { return (IN_LISTS | IN_MESSAGE) >> mode & 1; }
static bool wheel_goes_by_rows(InputMode mode) { return in_menus(mode) || IN_TYPING >> mode & 1; }

void input_wheel(float lines, float x, float y) {
    if (lines * wheel_part < 0)
        wheel_part = 0;
    wheel_part += lines;
    float notches = truncf(wheel_part);
    if (notches == 0)
        return;
    Source source = notches > 0 ? WHEEL_UP : WHEEL_DOWN;
    wheel_part -= notches;
    used(KEYBOARD_AND_MOUSE, true);
    if (!catch(source))
        add((Event){.kind = EVENT_WHEEL, .source = source, .down = true, .x = x, .y = y, .amount = fminf(fabsf(notches), MOST_NOTCHES)});
}

// In its order with what the device did before, so that a last press still counts
void input_device_gone(int device) { add((Event){.kind = EVENT_DEVICE_GONE, .device = device}); }

void input_window_left(void) {
    event_count = 0;
    memset(held_by, 0, sizeof held_by);
    memset(amounts, 0, sizeof amounts);
    memset(switched_on, 0, sizeof switched_on);
    memset(spent, 0, sizeof spent);
    motion_across = motion_down = wheel_part = 0;
    memset(holds_alt, 0, sizeof holds_alt);
    memset(holds_command, 0, sizeof holds_command);
    pointer_forget();
}

void input_window_back(void) { returned = true; }

void input_clock(uint32_t refreshes) { time_now = refreshes; }

// ---- What the game takes ----------------------------------------------------------------------------------------------------------

static bool has_pointer(InputMode mode) { return !plays_original && (IN_LISTS | IN_TITLE | IN_SCENE | IN_TYPING | IN_MAP | IN_MESSAGE) >> mode & 1; }

static int partner(int action, int one, int other) { return action == one ? other : action == other ? one : action; }

// The action whose keys these are: two pairs of a controller's buttons can change places.
static int keys_of(int action, InputMode mode) {
    static int choose, back, start, select, circle, cross;
    if (!choose) {
        choose = action_named("pad_choose");
        back = action_named("pad_back");
        circle = action_named("pad_circle");
        cross = action_named("pad_cross");
        start = action_named("pad_start");
        select = action_named("pad_select");
    }
    if (plays_original || controls.right_button_chooses)
        action = partner(action, choose, back);
    else if (mode == MODE_PLAY)
        action = partner(action, circle, cross);             // what chooses in menus acts in play
    if (!plays_original && controls.start_pauses && (IN_PLAY | IN_STATUS | IN_ITEM | IN_MAP | IN_PAUSE | IN_QUESTION) >> mode & 1)
        action = partner(action, start, select);
    return action;
}

static bool counts(int action, Source source, InputMode mode) {
    return controls_counts(keys_of(action, mode), source, mode, plays_original);
}

static uint16_t buttons_of(Source source, InputMode mode) {
    uint16_t buttons = 0;
    for (int i = 0; i < ACTION_COUNT; i++)
        if (counts(i, source, mode))
            buttons |= actions[i].special == GO_BACK ? PAD_CROSS : actions[i].buttons;
    return buttons;
}

// What is done for as long as its key is held goes on after a menu: running, with the key held all the while or pressed in the menu.
static bool lasts(unsigned source) {
    for (int i = 0; i < ACTION_COUNT; i++)
        if (actions[i].held && counts(i, (Source)source, MODE_PLAY))
            return true;
    return kept_down[source] && buttons_of((Source)source, MODE_PLAY) & (PAD_CROSS | PAD_R1 | PAD_R2 | PAD_L2);
}

// Whether it closes the menu of this mode
static bool closes_menu(Source source, InputMode mode) {
    for (int i = 0; i < ACTION_COUNT; i++)
        if (actions[i].special == CLOSES && actions[i].modes & 1 << mode && counts(i, source, mode))
            return true;
    return false;
}

// A key still held from before must not do its new work by accident: Escape that closed a menu would open the pause. It counts again
// once it has been let go, or if it does the same as before; but the press that opened a menu never closes it. Walking goes on at once.
static void change_mode(InputMode mode) {
    for (unsigned source = 1; source < SOURCE_COUNT; source++) {
        uint16_t gave = spent[source] ? 0 : buttons_of((Source)source, last_mode);
        if (last_mode == MODE_PLAY)
            kept_down[source] = held_by[source] && !spent[source];
        spent[source] = held_by[source] && (buttons_of((Source)source, mode) & ~gave || closes_menu((Source)source, mode)) && !(mode == MODE_PLAY && lasts(source));
    }
    // One who has switched running on runs on behind the next door or after a look at the map. A weapon comes down
    for (int i = 0; i < ACTION_COUNT; i++)
        switched_on[i] &= actions[i].buttons == PAD_CROSS;
    pointer_forget();
    last_mode = mode;
}

static void hold(int device, Source source, bool down) {
    bool before = held_by[source] != 0;
    held_by[source] = (uint16_t)(down ? held_by[source] | 1u << device : held_by[source] & ~(1u << device));
    bool after = held_by[source] != 0;
    if (before == after)
        return;
    changed[source] = !spent[source];      // the end of a press the game never saw does not hold up the next
    went_down[source] = after;
    if (!after)
        spent[source] = kept_down[source] = false;
}

// Whether taking this event would turn something on that is off, or off that is on
static bool turns(const Event *e, bool *down) {
    bool held = held_by[e->source] >> e->device & 1;
    *down = e->kind == EVENT_BUTTON ? e->down : e->amount > (held ? let_go_under(e->source) : pressed_from(e->source));
    return *down != held;
}

// False: the device has something that changed in this step already, so its end has to wait.
static bool let_device_go(int device) {
    for (unsigned source = 1; source < SOURCE_COUNT; source++)
        if (held_by[source] >> device & 1 && changed[source])
            return false;
    for (unsigned source = 1; source < SOURCE_COUNT; source++)
        if (held_by[source] >> device & 1)
            hold(device, (Source)source, false);
    memset(amounts[device], 0, sizeof amounts[device]);
    return true;
}

typedef struct Taking {
    InputMode mode;
    bool pointer;                // the mouse points at menus
    bool pressed, clicked, moved, turned;
} Taking;

// A menu answers one press a step, and none while it moves; the next press waits for it, but not for long.
static bool must_wait(const Event *e, const Taking *t, bool is_press) {
    bool of_pointer = t->pointer && (e->kind == EVENT_WHEEL || e->source == MOUSE_LEFT);
    if (!is_press || !(in_menus(t->mode) || of_pointer))
        return false;
    uint32_t waits = !t->pointer ? 0 : pointer_state() == MENU_BUSY ? MENU_WAIT : pointer_state() == MENU_TURNING ? TURN_WAIT : 0;
    return t->pressed || (of_pointer && pointer_is_busy()) || time_now - e->time < waits;
}

// A press that waited for a turning wheel longer than a player has it in mind is forgotten, and holds up none of those after it.
// In a menu the wheel moves only while it turns: what has piled up behind the moves of the last moment is forgotten too.
static bool comes_too_late(const Event *e, const Taking *t) {
    enum { WHEEL_WAITS = 18 };               // refreshes: three tenths of a second
    if (e->kind == EVENT_WHEEL)
        return e->down && wheel_goes_by_rows(t->mode) && time_now - e->time >= WHEEL_WAITS;
    return t->pointer && in_menus(t->mode) && pointer_state() == MENU_TURNING && time_now - e->time >= TURN_WAIT;
}

// Whether the player has made a notch of the wheel the key that closes this screen
static bool wheel_closes(Source source, InputMode mode) {
    for (int i = 0; i < ACTION_COUNT; i++)
        if (actions[i].special == CLOSES && counts(i, source, mode))
            return true;
    return false;
}

static bool take_wheel(Event *e, Taking *t) {
    int notches = (int)e->amount;
    // A map has its own keys for the wheel; and what went down as a key comes up as one, though a screen has opened meanwhile
    if (t->pointer && t->mode != MODE_MAP && e->down && !wheel_closes(e->source, t->mode)) {
        if (comes_too_late(e, t))
            return true;
        if (must_wait(e, t, true))
            return false;
        pointer_wheel(e->source == WHEEL_UP ? notches : -notches, e->x, e->y);
        t->pressed = true;
        t->turned = true;
        return true;
    }
    if (changed[e->source])
        return false;
    // Each notch is a tap: down in one step, up in the next
    hold(KEYBOARD_AND_MOUSE, e->source, e->down);
    if (!e->down)
        e->amount = fminf((float)notches, MOST_TAPS) - 1;
    e->down = !e->down;
    return e->amount < 1;
}

// Takes the oldest event. False: it has to wait for the next step, and so has everything after it.
static bool take(Event *e, Taking *t) {
    bool down = false;
    switch (e->kind) {
    case EVENT_DEVICE_GONE:
        return let_device_go(e->device);
    case EVENT_MOVED:
        if (t->clicked)          // the game has yet to act on what was clicked
            return false;
        mouse_x = e->x;
        mouse_y = e->y;
        t->moved = true;
        pointer_went(mouse_x, mouse_y);
        return true;
    case EVENT_WHEEL:
        return take_wheel(e, t);
    case EVENT_AXIS:
    case EVENT_BUTTON:
        if (turns(e, &down)) {
            if (changed[e->source] || must_wait(e, t, down))
                return false;
            hold(e->device, e->source, down);
            if (down && comes_too_late(e, t)) {
                spent[e->source] = true;
                changed[e->source] = went_down[e->source] = false;
                return true;
            }
            bool clicks = t->pointer && e->source == MOUSE_LEFT;
            if (clicks && down)
                pointer_pressed(e->x, e->y);
            else if (clicks)
                pointer_let_go(e->x, e->y);
            t->clicked |= clicks;
            t->pressed |= down && (clicks || buttons_of(e->source, t->mode));
        }
        if (e->kind == EVENT_AXIS)
            amounts[e->device][e->source - PAD_AXES] = e->amount;
        return true;
    }
    return true;
}

static void next_event(void) {
    first_event = (first_event + 1) % MOST_EVENTS;
    event_count--;
}

// What was pressed and let go while the game did not listen is over. What is still held counts.
static void drop_old_presses(void) {
    if (time_now - last_step_time <= LISTENS_NOT)
        return;
    while (event_count && time_now - events[first_event].time > LISTENS_NOT) {
        Event *e = &events[first_event];
        bool down;
        if (e->kind == EVENT_DEVICE_GONE)
            let_device_go(e->device);
        else if ((e->kind == EVENT_BUTTON || e->kind == EVENT_AXIS) && turns(e, &down))
            hold(e->device, e->source, down);
        if (e->kind == EVENT_AXIS)
            amounts[e->device][e->source - PAD_AXES] = e->amount;
        next_event();
    }
    memset(changed, 0, sizeof changed);
}

static float strength(Source source) {
    if (spent[source])
        return 0;
    if (source < PAD_AXES)
        return held_by[source] ? 1 : 0;
    float most = 0;
    for (int d = 0; d < MOST_DEVICES; d++)
        most = fmaxf(most, amounts[d][source - PAD_AXES]);
    return most;
}

static uint8_t stick_byte(float less, float more) {
    float way = more - less;
    return (uint8_t)lrintf(128 + way * (way < 0 ? 128 : 127));
}

// The map comes along with the mouse while its left button is held: the left stick the other way, the further the faster the mouse.
static void drag_map(float ways[STICK_WAYS], float across, float down) {
    const float FULL = 6;                // dots in one step
    ways[LEFT_LEFT] = fminf(1, fmaxf(0, across / FULL));
    ways[LEFT_RIGHT] = fminf(1, fmaxf(0, -across / FULL));
    ways[LEFT_UP] = fminf(1, fmaxf(0, down / FULL));
    ways[LEFT_DOWN] = fminf(1, fmaxf(0, -down / FULL));
}

// Two keys at once push no further than one: a stick has a round edge.
static void set_stick(uint8_t bytes[2], const float *ways) {
    float up = ways[0], down = ways[1], left = ways[2], right = ways[3];
    float length = hypotf(right - left, down - up), scale = length > 1 ? 1 / length : 1;
    bytes[0] = stick_byte(left * scale, right * scale);
    bytes[1] = stick_byte(up * scale, down * scale);
}

// The game walks from three tenths of a push on. What the player calls a push begins there, and what is less is a stick that rests.
static void from_rest(float *ways) {
    static const float WALKS = 0.3f;
    float rest = (float)controls.stick_rest / 100, push = hypotf(ways[3] - ways[2], ways[1] - ways[0]);
    if (push <= 0 || push >= 1)
        return;
    float scale = push <= rest ? 0 : (WALKS + (1 - WALKS) * (push - rest) / (1 - rest)) / push;
    for (int i = 0; i < 4; i++)
        ways[i] *= scale;
}

// Left and right together, or up and down, cannot be pressed on a real controller, and the game does not expect it.
static uint16_t without_opposites(uint16_t buttons) {
    if ((buttons & PAD_LEFT) && (buttons & PAD_RIGHT))
        buttons &= (uint16_t)~(PAD_LEFT | PAD_RIGHT);
    if ((buttons & PAD_UP) && (buttons & PAD_DOWN))
        buttons &= (uint16_t)~(PAD_UP | PAD_DOWN);
    return buttons;
}

// In menus a stick is four directions, each reaching half way to the next.
static uint16_t stick_as_buttons(const float *ways) {
    static uint16_t last;
    float across = ways[3] - ways[2], down = ways[1] - ways[0];
    bool sideways = fabsf(across) > fabsf(down);
    uint16_t button = sideways ? (across > 0 ? PAD_RIGHT : PAD_LEFT) : down > 0 ? PAD_DOWN : PAD_UP;
    float push = hypotf(across, down);
    last = push > (last ? LET_GO : PRESSED) ? button : 0;
    return last;
}

// "Press any button": any key at all, but not those held for others, nor full screen and closing.
static bool any_key(void) {
    enum { LEFT_ALT = 226, LEFT_COMMAND, RIGHT_ALT = 230, RIGHT_COMMAND };
    for (unsigned i = 1; i < SOURCE_COUNT; i++)
        if (went_down[i] && i != LEFT_ALT && i != RIGHT_ALT && i != LEFT_COMMAND && i != RIGHT_COMMAND && i != MOUSE_LEFT &&
            !controls_counts(action_named("full_screen"), (Source)i, last_mode, false) &&
            !controls_counts(action_named("screenshot"), (Source)i, last_mode, false) &&
            !controls_counts(action_named("close_program"), (Source)i, last_mode, false))
            return true;
    return false;
}

static void do_special(InputStep *step, Special special, bool on, bool began) {
    if (special == GO_BACK && began)
        back_buttons = plays_original && last_mode != MODE_PAUSE ? PAD_CROSS : pointer_back();
    if (special == GO_BACK && on)
        step->pad.buttons |= back_buttons;
    step->weapon_turn += began ? (special == WEAPON_NEXT) - (special == WEAPON_BEFORE) : 0;
    step->zoom += began ? (special == CAMERA_FARTHER) - (special == CAMERA_NEARER) : 0;
    step->grows += began ? (special == LARGER) - (special == SMALLER) : 0;
    step->partner_orders |= special == PARTNER_ORDERS && on;
    step->show_allies |= special == SHOW_ALLIES && on;
    step->fast_forward |= special == FAST_FORWARD && on;
    step->talks |= special == TALK && on;
    step->full_screen |= special == FULL_SCREEN && began;
    step->screenshot |= special == SCREENSHOT && began;
    step->cheats |= special == CHEATS_PAGE && began;
    step->close_program |= special == CLOSE_PROGRAM && began;
}

// The action whose .switch line decides for this one: its own, or for a controller's button in play the action that does the same.
static int switch_of(int action, InputMode mode) {
    if (controls.switched[action])
        return action;
    for (int i = 0; mode == MODE_PLAY && action_is_controller(action) && i < ACTION_COUNT; i++)
        if (controls.switched[i] && actions[i].buttons == actions[action].buttons)
            return i;
    return -1;
}

static bool view_turns;
void input_view_turns(bool turns) { view_turns = turns; }

static StickWay call_of(uint16_t buttons) {
    return buttons == PAD_UP ? RIGHT_UP : buttons == PAD_DOWN ? RIGHT_DOWN : buttons == PAD_LEFT ? RIGHT_LEFT : buttons == PAD_RIGHT ? RIGHT_RIGHT : NO_STICK;
}

static void add_actions(InputStep *step, InputMode mode) {
    float look[STICK_WAYS] = {0};
    float ways[STICK_WAYS] = {0};
    bool attacks = false, walks = false;
    for (int i = 0; i < ACTION_COUNT; i++) {
        const Action *action = &actions[i];
        if (!(action->modes & 1 << mode))
            continue;
        float amount = 0;
        bool on = false, began = false;
        for (int k = 0; k < SOURCES_EACH; k++) {
            Source source = controls_in(keys_of(i, mode), mode)[k];
            if (!counts(i, source, mode))
                continue;
            amount = fmaxf(amount, strength(source));
            on |= held_by[source] && !spent[source];
            began |= went_down[source];
            step->key_presses += went_down[source] && !action_is_controller(i);
        }
        int its_switch = switch_of(i, mode);
        if (its_switch >= 0) {
            switched_on[its_switch] ^= began;
            on = switched_on[its_switch];
        }
        if (action->special == WITH_WEAPON) {
            attacks = on;
            continue;
        }
        if (view_turns && mode == MODE_PLAY && action_is_controller(i)) {
            StickWay call = call_of(action->buttons);
            if (action->stick >= RIGHT_UP && action->stick <= RIGHT_RIGHT) {
                look[action->stick] = amount;
                continue;
            }
            if (call != NO_STICK) {
                ways[call] = fmaxf(ways[call], amount);
                continue;
            }
        }
        if (on)
            step->pad.buttons |= action->buttons;
        if (on && !action_is_controller(i))
            step->keys |= action->buttons;
        ways[action->stick] = fmaxf(ways[action->stick], amount);
        if (action->special == USES_POCKET && began)
            step->pocket = action->name[strlen(action->name) - 1] - '0';
        walks |= action->special == WALKS && on;
        step->change_camera |= action->special == CHANGE_CAMERA && began;
        step->quick_turn |= action->special == QUICK_TURN && began;
        do_special(step, action->special, on, began);
    }
    if (mode == MODE_MAP && !plays_original && held_by[MOUSE_LEFT] && (step->aim_across != 0 || step->aim_down != 0))
        drag_map(ways, step->aim_across, step->aim_down);
    if (walks) {
        step->pad.buttons &= (uint16_t)~PAD_CROSS;
        step->keys &= (uint16_t)~PAD_CROSS;
    }
    if (step->pad.buttons & PAD_L2)
        for (int way = RIGHT_UP; way <= RIGHT_RIGHT; way++)
            ways[way] = fmaxf(ways[way], look[way]);
    else {
        step->look_across = look[RIGHT_RIGHT] - look[RIGHT_LEFT];
        step->look_down = look[RIGHT_DOWN] - look[RIGHT_UP];
    }
    step->attacks = attacks;
    if (attacks && step->pad.buttons & (PAD_R1 | PAD_R2)) {
        step->pad.buttons |= PAD_CIRCLE;
        step->keys |= PAD_CIRCLE;
    }
    if (IN_LISTS >> mode & 1 && !plays_original) {
        step->pad.buttons |= stick_as_buttons(&ways[LEFT_UP]);
        memset(&ways[LEFT_UP], 0, 4 * sizeof *ways);
    }
    if (mode == MODE_MESSAGE && any_key())
        step->pad.buttons |= PAD_CIRCLE;
    set_stick(step->pad.sticks, &ways[RIGHT_UP]);
    if (mode == MODE_PLAY && !plays_original)
        from_rest(&ways[LEFT_UP]);
    set_stick(step->pad.sticks + 2, &ways[LEFT_UP]);
    step->pad.buttons = without_opposites(step->pad.buttons);
}

// An arrow on the map that the mouse holds is a stick pushed all the way.
static void push_by_arrow(PadInput *pad, int way) {
    if (!way)
        return;
    bool left = way <= LEFT_RIGHT;
    int i = left ? way - LEFT_UP : way - RIGHT_UP;           // up, down, left, right
    pad->sticks[(left ? 2 : 0) + (i < 2)] = i % 2 ? 0xFF : 0;
}

InputStep input_take_step(InputMode mode, bool original) {
    InputStep step = {.aim_across = motion_across, .aim_down = motion_down};
    plays_original = original;
    if (original && mode == MODE_MESSAGE)
        mode = MODE_MENU;
    bool pointer = has_pointer(mode);
    Taking taking = {.mode = mode, .pointer = pointer};
    motion_across = motion_down = 0;
    pointer_now = pointer;
    memset(changed, 0, sizeof changed);
    memset(went_down, 0, sizeof went_down);
    if (mode != last_mode)
        change_mode(mode);
    drop_old_presses();
    last_step_time = time_now;
    while (event_count && take(&events[first_event], &taking))
        next_event();
    bool new_menu = pointer_menu_name() != last_menu;
    last_menu = pointer_menu_name();
    if (pointer && taking.moved && !taking.clicked)
        pointer_moved(mouse_x, mouse_y);
    mark_waits = pointer && mouse_last && (mark_waits || taking.moved || (new_menu && !pointer_asks())) && !taking.clicked;
    if (mark_waits && pointer_state() == MENU_READY) {
        pointer_rests(mouse_x, mouse_y);
        mark_waits = false;
    }
    // Another row has come under the pointer. With the next step its place is known.
    mark_waits |= taking.turned;
    if (pointer_asks())
        mark_waits = false;              // what moved before the question was there does not answer it
    add_actions(&step, mode);
    if (pointer) {
        step.pad.buttons |= pointer_buttons();
        push_by_arrow(&step.pad, pointer_stick());
    }
    return step;
}

// ---- For the window and a settings screen -----------------------------------------------------------------------------------------

bool input_pointer_shows(void) { return pointer_now && mouse_last; }
int input_last_device(void) { return last_device; }

int input_controller_action(uint16_t button, StickWay stick) {
    for (int i = 0; i < ACTION_COUNT; i++)
        if (action_is_controller(i) && actions[i].modes & IN_PLAY && actions[i].special == NOTHING_SPECIAL && actions[i].buttons == button && actions[i].stick == stick)
            return keys_of(i, MODE_PLAY);
    return -1;
}

Source input_prompt(uint16_t button, StickWay stick, InputMode mode) {
    bool controller = last_device >= FIRST_CONTROLLER;
    for (int i = 0; i < ACTION_COUNT; i++) {
        uint16_t buttons = actions[i].special == GO_BACK ? PAD_CROSS : actions[i].buttons;
        if (button ? !(buttons & button) : actions[i].stick != stick)
            continue;
        for (int k = 0; k < SOURCES_EACH; k++) {
            Source source = controls_in(keys_of(i, mode), mode)[k];
            if (counts(i, source, mode) && (source >= PAD_SOURCES) == controller)
                return source;
        }
    }
    return NO_SOURCE;
}

void input_catch_next(void) {
    catching = true;
    caught = NO_SOURCE;
}
void input_catch_nothing(void) { catching = false; }
Source input_caught(void) { return caught; }
