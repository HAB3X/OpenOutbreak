#include "player.h"

#include <math.h>

#include <stddef.h>

#include "port.h"

#include "../drawing/renderer.h"
#include "../pages/rooms.h"
#include "../network/match.h"
#include "../network/lobby.h"
#include "../network/finder.h"
#include "../input/controls.h"
#include "../input/aim.h"
#include "../input/view.h"
#include "../input/input.h"
#include "../input/quick_turn.h"
#include "../input/remember.h"
#include "../input/typing.h"
#include "../network/our_room.h"
#include "../pages/arrange.h"
#include "../pages/fps_counter.h"
#include "../pages/pages.h"
#include "cheats.h"
#include "../pages/screenshot.h"
#include "../pages/server_rooms.h"
#include "../pages/voice_signs.h"
#include "comfort.h"
#include "events_file.h"
#include "pointer_aim.h"
#include "view_settings.h"
#include "voice_chat.h"
#include "prompt.h"
#include "settings.h"
#include "window.h"

PlayerSettings player_settings;

// The game's side, port/menus/menus.c
int32_t GAME_CALL g_port_input_mode(void);
void GAME_CALL g_port_find_menu(void);
void GAME_CALL g_port_mark_item(int32_t item);
void GAME_CALL g_port_drag_item(int32_t item, int32_t part);
int32_t GAME_CALL g_port_back_buttons(void);
void GAME_CALL g_port_scroll_list(int32_t lines);
int32_t GAME_CALL g_port_is_aiming(void);                 // port/play/
void GAME_CALL g_port_turn_player(int32_t turn);
int32_t GAME_CALL g_port_health(void);                  // port/play/play_state.c
int32_t GAME_CALL g_port_auto_aim(int32_t next, int32_t marks);
int32_t GAME_CALL g_port_view_counts(void);            // port/play/view.c
void GAME_CALL g_port_turn_view(int32_t right, int32_t down);
void GAME_CALL g_port_photo_fly(int32_t ahead, int32_t right, int32_t up, int32_t fast, int32_t turn, int32_t down, int32_t zoom, int32_t roll);
int32_t GAME_CALL g_port_buttons_for_layout(int32_t wanted);
int32_t GAME_CALL g_port_character(void);
int32_t GAME_CALL g_port_is_grabbed(void);
int32_t GAME_CALL g_port_can_pause(void);
int32_t GAME_CALL g_port_takes_no_back(void);
void GAME_CALL g_port_show_struggle(void);
int32_t GAME_CALL g_port_carry(int32_t item, int32_t x, int32_t y);
void GAME_CALL g_port_drop_item(int32_t item, int32_t x, int32_t y);
int32_t GAME_CALL g_port_put_item(void);
void GAME_CALL g_port_leave_item(void);
void GAME_CALL g_port_quick_items(int32_t turn, int32_t pocket);
void GAME_CALL g_port_no_quick_items(void);
int32_t GAME_CALL g_port_partner_orders(int32_t held, int32_t move);
void GAME_CALL g_port_no_partner_orders(void);
void GAME_CALL g_port_show_cheats_key(void);
int32_t GAME_CALL g_port_place_is_solid(int32_t item, int32_t x, int32_t y);

static InputMode mode_now;
static PointerPlace last_place;
static bool place_waits;

static void say(const char *line) { log_line("%s", line); }

static void draw_over_everything(void) {
    fps_counter_draw();
    voice_signs_draw();
    screenshot_draw();
}

void player_start(void) {
    renderer_draw_last(draw_over_everything);
    const char *file = player_settings.controls_file;
    controls_reset();
    // The original way knows no changed controls
    if (!file || player_settings.original || controls_read(file, say))
        return;
    if (!controls_write(file))
        log_line("controls: %s can be neither read nor made", file);
}

void player_controls_changed(void) {
    if (player_settings.controls_file && !controls_write(player_settings.controls_file))
        log_line("controls: %s cannot be changed", player_settings.controls_file);
}

// ---- What the game's side says of the menu that is up ------------------------------------------------------------------------------

static void add_waiting_place(void) {
    if (place_waits)
        pointer_place(&last_place);
    place_waits = false;
}

void GAME_CALL g_point_menu(int32_t name, int32_t state, int32_t wheel_up, int32_t wheel_down, int32_t elsewhere) {
    pointer_menu(name, (MenuState)state, (uint16_t)wheel_up, (uint16_t)wheel_down, (uint16_t)elsewhere);
}

int32_t GAME_CALL g_point_menu_up(void) { return pointer_menu_name(); }
void GAME_CALL g_point_scrolls(void) { pointer_scrolls(); }
void GAME_CALL g_point_question(int32_t changes_much, int32_t marked) { pointer_question(changes_much != 0, marked); }

void GAME_CALL g_point_grip(int32_t top, int32_t length) {
    last_place.grip = top;
    last_place.grip_length = length;
}

void GAME_CALL g_point_place(int32_t item, int32_t x, int32_t y, int32_t width, int32_t height, int32_t kind, int32_t click, int32_t times) {
    add_waiting_place();
    last_place = (PointerPlace){.item = item, .x = x, .y = y, .width = width, .height = height, .kind = kind, .click = click,
                                .times = times};
    place_waits = true;
}

void GAME_CALL g_point_outline(void) { last_place.outline = true; }
void GAME_CALL g_point_lifts(void) { last_place.lifts = true; }

void GAME_CALL g_point_wheel(int32_t up, int32_t down) {
    last_place.wheel_up = (uint16_t)up;
    last_place.wheel_down = (uint16_t)down;
}

int32_t GAME_CALL g_shows_as_on_disc(void) { return player_settings.original; }

// The sign for a button of the game's, "cross" or "pages:left", in the look that the player chose. 0 in original mode.
int32_t GAME_CALL g_key_sign(uint32_t button, uint32_t text, int32_t size) {
    if (player_settings.original || !window_is_open())
        return 0;
    prompt_in_text(game_text(button), settings.prompts, game_pointer(text), (size_t)size);
    return 1;
}

// Of the options that the game has itself; outside original mode ours go before the save's. NOT_SET for none.
int32_t GAME_CALL g_kept_option(int32_t which) { return player_settings.original || !window_is_open() ? NOT_SET : settings_game_option((GameOption)which); }
void GAME_CALL g_keep_option(int32_t which, int32_t value) {
    if (!player_settings.original && window_is_open())
        settings_keep_game_option((GameOption)which, value);
}

int32_t GAME_CALL g_our_pages_open(void) { return !player_settings.original && window_is_open(); }
int32_t GAME_CALL g_keyboard_is_used(void) { return input_last_device() < FIRST_CONTROLLER; }

// As on the disc in original mode, and for a script; else in play only.
int32_t GAME_CALL g_type_counts(int32_t in_play) {
    return player_settings.original || !window_is_open() || (in_play && mode_now == MODE_PLAY);
}

int32_t GAME_CALL g_online_program_is_loaded(void) { return program_is_loaded("netwk"); }

// Our own pages (pages/) lie over the game's menus and answer for themselves.
static void mark(int32_t item) { pages_are_up() ? pages_mark(item) : g_port_mark_item(item); }
static void drag(int32_t item, int32_t part) { pages_are_up() ? pages_drag(item, part) : g_port_drag_item(item, part); }
static void drop(int32_t item, int32_t x, int32_t y) {
    if (!pages_are_up())
        g_port_drop_item(item, x, y);
}
static bool is_solid(int32_t item, int32_t x, int32_t y) { return g_port_place_is_solid(item, x, y) != 0; }
static void scroll(int32_t lines) { g_port_scroll_list(lines); }
static uint16_t back(void) { return pages_are_up() ? pages_back_buttons() : (uint16_t)g_port_back_buttons(); }

// ---- A step ------------------------------------------------------------------------------------------------------------------------

static bool aims_by_itself;                     // Auto Aim is on, and the key for aiming is held

// Answers whether there is an enemy to aim at, and how high the weapon is to be held.
static bool auto_aim(int32_t *height) {
    enum { AGAIN_WITHIN = 30, NO_TARGET = 2 };
    static bool held;
    static int let_go_for = AGAIN_WITHIN;
    if (!aims_by_itself) {
        held = false;
        let_go_for += let_go_for < AGAIN_WITHIN;
        return false;
    }
    *height = g_port_auto_aim(!held && let_go_for < AGAIN_WITHIN, controls.aim_mark);
    held = true;
    let_go_for = 0;
    return *height != NO_TARGET;
}

// The mouse turns the character while the weapon is up, and moves it between the game's three heights with the direction buttons.
static Aim aim(InputStep *step) {
    if (g_port_view_counts() && !events_file_pretends())
        return (Aim){0, 0};                     // turn_view has done it
    bool ready = step->pad.buttons & (PAD_R1 | PAD_R2);
    bool held = mode_now == MODE_PLAY && !player_settings.original && ready;
    bool still = held && (events_file_pretends() || g_port_is_aiming());
    int32_t by_itself;
    if (held && auto_aim(&by_itself)) {
        pointer_aim(false, false, 0, 0);
        if (by_itself)
            step->pad.buttons |= by_itself > 0 ? PAD_UP : PAD_DOWN;
        return (Aim){0, by_itself};
    }
    Aim result = controls.aims_at_pointer && !events_file_pretends() ? pointer_aim(held, still, step->aim_across, step->aim_down)
                                                                     : aim_step(held, still, step->aim_across, step->aim_down);
    if (result.turn && !events_file_pretends())
        g_port_turn_player(result.turn);
    if (!(step->pad.buttons & (PAD_UP | PAD_DOWN)) && result.height)
        step->pad.buttons |= result.height > 0 ? PAD_UP : PAD_DOWN;
    return result;
}

// The inventory's key closes the inventory from every place in it. From some, an open bag among them, the game itself knows only the way back, so
// that is gone step by step: both buttons in turn, until play goes on. Only a new press closes it: the one that opened it may still be held.
static void close_inventory(PadInput *pad, bool now) {
    enum { LONGEST = 40 };                      // steps
    static int left;
    static bool held;
    bool pressed = pad->buttons & PAD_START && !held;
    held = pad->buttons & PAD_START;
    if (player_settings.original || (mode_now != MODE_ITEM && mode_now != MODE_STATUS)) {
        left = 0;
        return;
    }
    if ((now || pressed) && !left)
        left = LONGEST;
    if (!left)
        return;
    left--;
    pad->buttons = left % 2 == 0 ? 0 : left % 4 == 1 ? PAD_CROSS : PAD_START;
}

// The press that says No to "Combine them?" does not reach the game, nor does the rest of the time the button is down.
static void take_no_back(PadInput *pad) {
    static bool held, taken;
    bool down = pad->buttons & PAD_CIRCLE;
    if (mode_now == MODE_ITEM && !player_settings.original && down && !held)
        taken = g_port_takes_no_back();
    held = down;
    taken &= down;
    if (taken)
        pad->buttons &= (uint16_t)~PAD_CIRCLE;
}

// An item that the mouse has picked up. Any key puts it back; the one for going back does no more than that. Answers whether the pointer is over
// a place that takes the item. `closes`: the inventory is to be closed though the game is in the middle of something.
static bool carry_item(PadInput *pad, bool *closes) {
    static bool closing;
    int32_t item, takes = 0;
    float x, y;
    if (!(pad->buttons & PAD_CROSS))
        closing = false;
    bool carries = pointer_lifted(&item, &x, &y);
    if (pages_are_up()) {
        if (carries)
            arrange_carry(item, x, y);
        return carries;
    }
    if (carries) {
        closing = pad->buttons & PAD_CROSS;
        if (!pad->buttons)
            takes = g_port_carry(item, (int32_t)x, (int32_t)y);
        if (!takes)
            pointer_put_back();
    }
    if (closing)
        pad->buttons &= (uint16_t)~PAD_CROSS;
    int32_t presses = g_port_put_item();
    *closes = presses >= 0 && pad->buttons & PAD_START;
    if (*closes)
        g_port_leave_item();
    else if (presses >= 0)
        *pad = (PadInput){(uint16_t)presses, {0x80, 0x80, 0x80, 0x80}};
    return takes > 1;
}

static bool pause_waits, quits;
static bool restarts;
void player_quits(void) { quits = true; }
void player_restarts(void) { quits = restarts = true; }
bool player_wants_restart(void) { return restarts; }
static bool goes_fast;
bool player_goes_fast(void) { return goes_fast; }

// The disc's own OPTIONS has a row to leave original mode, when a setting has chosen it.
int32_t GAME_CALL g_original_by_setting(void) { return settings.original && window_is_open(); }
void GAME_CALL g_leave_original_mode(void) {
    settings_keep("original_mode", "off");
    player_restarts();
}
int32_t GAME_CALL g_skips_intro(void) { return settings.skip_intro && !player_settings.original && window_is_open(); }

bool player_is_at_ps2_server(void) { return lobby_state() != LOBBY_NONE && lobby_state() != LOBBY_OVER; }

int32_t GAME_CALL g_unlocks_everything(void) { return settings.unlock_everything && !player_settings.original && !player_is_at_ps2_server(); }

bool player_plays_original(void) { return player_settings.original; }

void player_leaves(void) { pause_waits = controls.pause_when_left && !player_settings.original; }
void player_is_back(void) { pause_waits = false; }

// Presses SELECT for a player who has gone, at the first moment the game takes it.
static void pause_for_player(PadInput *pad) {
    static bool pressed;
    if (mode_now == MODE_PAUSE)
        pause_waits = false;
    pressed = pause_waits && !pressed && g_port_can_pause();
    if (pause_waits)
        *pad = (PadInput){pressed ? PAD_SELECT : 0, {0x80, 0x80, 0x80, 0x80}};
}

// Quick Shot: the key for attacking alone raises the weapon and fires. The press waits for the weapon as any early one does (input/remember.h); then the
// weapon goes down again, unless the key is still held.
static void quick_shot(InputStep *step, int32_t character) {
    enum { LONGEST = 60 };                      // steps
    static bool attacked;
    static int left;
    static bool was_ready, fires;
    bool pressed = step->attacks && !attacked, ready = character & CHARACTER_IS_READY;
    attacked = step->attacks;
    if (!comfort_now(COMFORT_QUICK_SHOT) || (!left && step->pad.buttons & (PAD_R1 | PAD_R2))) {
        left = 0;                               // the player aims already
        return;
    }
    if (pressed && !left && character & (CHARACTER_CAN_OPEN | CHARACTER_COULD_STAND)) {
        left = LONGEST;
        was_ready = fires = false;
    }
    if (!left)
        return;
    fires |= was_ready && !ready;
    was_ready |= ready;
    left = fires && ready && !step->attacks ? 0 : step->attacks ? LONGEST : left - 1;
    if (!left)
        return;
    uint16_t buttons = PAD_R1 | (step->attacks ? PAD_CIRCLE : 0);
    step->pad.buttons |= buttons;
    step->keys |= buttons;
}

static bool shows_allies;
int32_t GAME_CALL g_allies_key_is_held(void) { return shows_allies; }

// While the choice of orders is up, the wheel and the keys for forward and back move its light, not the weapon and the character.
static void order_partners(InputStep *step) {
    enum { MIDDLE = 0x80, PUSHED = 0x40 };
    static int32_t last;
    int32_t push = step->pad.sticks[3] - MIDDLE, way = (push > PUSHED) - (push < -PUSHED);
    if (g_port_partner_orders(step->partner_orders, (way != last ? way : 0) + step->weapon_turn)) {
        step->pad.sticks[3] = MIDDLE;
        step->weapon_turn = 0;
    }
    last = way;
}

// In play the game's rules are a little hard on a PC player's hands: what they lack is added here, and none of it changes a rule.
static void help_in_play(InputStep *step) {
    uint16_t fire = (uint16_t)g_port_buttons_for_layout(PAD_CIRCLE);
    bool by_keys = input_last_device() == KEYBOARD_AND_MOUSE;
    // The pointer says at what, so the game is not to choose the nearest enemy
    bool own_view = g_port_view_counts();
    if (!g_port_is_grabbed())
        quick_shot(step, g_port_character());
    aims_by_itself = comfort_now(COMFORT_AUTO_AIM) && (step->keys & PAD_R1 || step->pad.buttons & ~step->keys & g_port_buttons_for_layout(PAD_R1));
    if ((controls.aims_at_pointer || aims_by_itself) && !own_view && step->keys & PAD_R1) {
        step->keys = (uint16_t)((step->keys & ~PAD_R1) | PAD_R2);
        step->pad.buttons = (uint16_t)((step->pad.buttons & ~PAD_R1) | PAD_R2);
    }
    step->pad.buttons = (uint16_t)((step->pad.buttons & ~step->keys) | g_port_buttons_for_layout(step->keys));
    // With the player's own camera the middle of the picture says it
    uint16_t at_nearest = (uint16_t)g_port_buttons_for_layout(PAD_R1);
    if ((own_view || aims_by_itself) && step->pad.buttons & at_nearest)
        step->pad.buttons = (uint16_t)((step->pad.buttons & ~at_nearest) | g_port_buttons_for_layout(PAD_R2));
    if (g_port_is_grabbed()) {
        remember_nothing();                     // what was pressed before is not wanted afterwards
        quick_turn_forget();
        g_port_no_quick_items();
        g_port_no_partner_orders();
        g_port_show_struggle();
        if (by_keys)
            struggle_step(&step->pad, step->key_presses, fire);
        return;
    }
    order_partners(step);
    if (!player_is_at_ps2_server())
        g_port_quick_items(step->weapon_turn, step->pocket);
    if (cheats_allowed())
        g_port_show_cheats_key();
    int32_t character = g_port_character();
    quick_turn_step(&step->pad, step->quick_turn, character, (uint16_t)g_port_buttons_for_layout(PAD_CROSS));
    remember_step(&step->pad, character, fire);
}

static void light_controller(void) {
    static const uint32_t colours[] = {0x00A020, 0xC08000, 0xC01000, 0xC01000};
    int32_t health = player_settings.original || !controls.light_bar || events_file_pretends() ? -1 : g_port_health();
    window_light(health < 0 ? 0 : colours[health < 3 ? health : 3]);
}

static void zoom_view(int notches) {
    enum { NOTCH = 20 };                                       // centimetres
    ViewRange range = view_setting_range(VIEW_DISTANCE);
    int32_t was = view_setting_number(VIEW_DISTANCE), now = was + notches * NOTCH;
    now = now < range.least ? range.least : now > range.most ? range.most : now;
    if (now != was)
        view_setting_keep(VIEW_DISTANCE, now);
}

// The mouse turns the player's own camera, and so does the right stick; the appeals that this stick calls out are then on the direction buttons (input/).
static void turn_view(InputStep *step) {
    if (mode_now != MODE_PLAY || events_file_pretends() || !g_port_view_counts())
        return;
    int32_t height;
    auto_aim(&height);
    ViewTurn turn = view_turn(step->aim_across, step->aim_down, step->look_across, step->look_down);
    g_port_turn_view(turn.right, turn.down);
}

// PHOTO MODE: the left stick flies, the mouse and the right stick look round.
static float pushed(uint8_t stick) {
    static const float RESTS = 0.2f;            // a stick that is let go is never quite in the middle
    float push = ((float)stick - 0x80) / 0x7F;
    return fabsf(push) < RESTS ? 0 : push;
}
static int32_t either(uint16_t buttons, uint16_t more, uint16_t less) { return (buttons & more ? 1 : 0) - (buttons & less ? 1 : 0); }
static void fly(const InputStep *step) {
    enum { WHOLE = 1000 };
    const uint8_t *sticks = step->pad.sticks;
    uint16_t buttons = step->pad.buttons;
    ViewTurn turn = view_turn(step->aim_across, step->aim_down, pushed(sticks[0]), pushed(sticks[1]));
    g_port_photo_fly((int32_t)(-pushed(sticks[3]) * WHOLE), (int32_t)(pushed(sticks[2]) * WHOLE), either(buttons, PAD_R1, PAD_L1) * WHOLE, (buttons & PAD_R2) != 0,
                     turn.right, turn.down, either(buttons, PAD_UP, PAD_DOWN), either(buttons, PAD_RIGHT, PAD_LEFT));
}

// Other computers can be reached only while the player is on the pages of NETWORK PLAY, in a room, at a server or in a match. Before and after, nothing listens,
// asks or sends.
static void online_step(void) {
    PageName page = page_on_top();
    bool on_its_pages = rooms_are_real() && (page == PAGE_NETWORK || page == PAGE_JOIN || page == PAGE_HOST || page == PAGE_JOINING || page == PAGE_ROOM || page == PAGE_LOST);
    bool in_room = room_state() != ROOM_NONE && room_state() != ROOM_OVER, at_server = lobby_state() != LOBBY_NONE && lobby_state() != LOBBY_OVER;
    if (page != PAGE_JOIN)
        finder_stop();
    network_allow_outside(on_its_pages || in_room || at_server || match_is_on());
    room_step();
    server_step();
}

PadInput player_input(void) {
    static const PointerGame game = {mark, drag, scroll, back, drop, is_solid};
    if (!window_is_open())
        return (PadInput){0, {0x80, 0x80, 0x80, 0x80}};
    online_step();
    pointer_begin(&game, game_step());
    g_port_find_menu();
    add_waiting_place();
    InputMode mode = (InputMode)g_port_input_mode();
    events_file_mode(&mode);
    if (mode != mode_now)
        typing_forget();
    mode_now = mode;
    input_view_turns(!player_settings.original && g_port_view_counts());
    controls_zoom(!player_settings.original && g_port_view_counts() && view_setting_number(VIEW_KIND) == VIEW_THIRD_PERSON);
    renderer_step_has_messages(!pages_are_up() && (mode == MODE_PLAY || mode == MODE_SCENE || mode == MODE_QUESTION || mode == MODE_MESSAGE));
    InputStep step = input_take_step(mode, player_settings.original);
    goes_fast = step.fast_forward;
    voice_chat_step(step.talks);
    if (step.full_screen) {
        window_change_full_screen();
        settings_keep("window", window_mode_names[window_mode()]);
    }
    if (step.screenshot && page_on_top() == PAGE_PHOTO)
        photo_page_take();
    else if (step.screenshot && !player_settings.original)
        screenshot_take();
    if (step.cheats && cheats_allowed() && g_port_can_pause()) {
        pages_want_cheats();
        step.pad.buttons |= PAD_SELECT;
    }
    shows_allies = mode == MODE_PLAY && !player_settings.original && step.show_allies;
    if (mode == MODE_PLAY && !player_settings.original && !events_file_pretends())
        help_in_play(&step);
    else {
        aims_by_itself = false;
        remember_nothing();
        quick_turn_forget();
        g_port_no_quick_items();
        g_port_no_partner_orders();
    }
    bool can_drop = false, closes = false;
    if (!events_file_pretends()) {
        can_drop = carry_item(&step.pad, &closes);
        take_no_back(&step.pad);
        close_inventory(&step.pad, closes);
        pause_for_player(&step.pad);
    }
    if (step.change_camera && !player_settings.original)
        view_setting_keep(VIEW_KIND, (view_setting_number(VIEW_KIND) + 1) % VIEW_KINDS);
    turn_view(&step);
    zoom_view(step.zoom);
    light_controller();
    Aim aimed = aim(&step);
    window_hold_mouse((mode == MODE_PLAY || mode == MODE_PHOTO) && !player_settings.original, controls.mouse_raw);
    window_show_pointer(input_pointer_shows());
    if (input_pointer_shows())
        window_point_with(can_drop || pointer_over() != NULL);
    if (page_on_top() == PAGE_PHOTO)
        fly(&step);
    if (pages_are_up()) {
        if (page_on_top() == PAGE_ARRANGE && step.grows)
            step.pad.buttons |= step.grows > 0 ? PAD_R1 : PAD_L1;
        pages_take(step.pad.buttons);
        step.pad = (PadInput){0, {0x80, 0x80, 0x80, 0x80}};
    }
    events_file_sees(step.pad, aimed);
    if (step.close_program || quits) {
        events_file_closes();
        end_run();
    }
    return step.pad;
}

bool player_is_typing(void) { return mode_now == MODE_TYPING; }

// The game's fonts have no letters with accents; a key that is called so goes by its place on the keyboard.
static bool can_be_written(const char *name) {
    for (; *name; name++)
        if (*name < ' ' || *name > '~')
            return false;
    return true;
}

const char *player_source_name(uint16_t source) {
    static char room[64];
    const char *name = !window_is_open() ? NULL : source < KEY_COUNT ? window_key_name(source) : window_button_name(input_last_device(), source);
    if (!name || !*name || !can_be_written(name))
        name = source_name(source, room, sizeof room);
    return name ? name : "";
}

