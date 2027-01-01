// The input layer alone, without SDL and without the game: what a player does goes in, what the game would read comes out. The menus
// here are made up.
#include "../input/aim.h"
#include "../input/controller_keys.h"
#include "../input/controls.h"
#include "../input/input.h"
#include "../input/quick_turn.h"
#include "../input/remember.h"
#include "../input/typing.h"
#include "../input/view.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int passed, failed;
static uint32_t refreshes;
static const uint8_t MIDDLE[4] = {0x80, 0x80, 0x80, 0x80};

static void check(bool right, const char *what) {
    *(right ? &passed : &failed) += 1;
    if (!right)
        printf("FAIL %s\n", what);
}

static void key(const char *name, bool down) { input_button(KEYBOARD_AND_MOUSE, source_named(name), down); }
static void tap(const char *name) {
    key(name, true);
    key(name, false);
}

// ---- A menu ----------------------------------------------------------------------------------------------------------------------------

static struct { bool up; int32_t name; MenuState state; int32_t cursor, slider; int marks; bool asks, much, scrolls, lifts; int32_t first, grip; } menu;

static void mark(int32_t item) {
    menu.marks += menu.cursor != item;
    menu.cursor = item;
}
static void scroll(int32_t lines) { menu.first += lines; }
static void drag(int32_t item, int32_t part) {
    (void)item;
    menu.slider = part;
}

static struct { int drops; int32_t item, x, y; } dropped;
static void drop(int32_t item, int32_t x, int32_t y) {
    dropped.drops++;
    dropped.item = item;
    dropped.x = x;
    dropped.y = y;
}

// Three rows from 100 down, 20 apart; an arrow; something two presses away; a slider; an arrow that repeats; a bar with its grip
static void describe_menu(void) {
    static const PointerGame game = {.mark = mark, .drag = drag, .scroll = scroll, .drop = drop};
    static uint32_t steps;
    pointer_begin(&game, steps++);
    if (!menu.up)
        return;
    pointer_menu(menu.name, menu.state, PAD_LEFT, PAD_RIGHT, 0);
    if (menu.asks)
        pointer_question(menu.much, menu.cursor);
    if (menu.scrolls)
        pointer_scrolls();
    for (int32_t i = 0; i < 3; i++)
        pointer_place(&(PointerPlace){.item = i, .x = 100, .y = 100 + i * 20, .width = 200, .height = 20, .kind = POINT_ROW, .click = PAD_CIRCLE, .lifts = menu.lifts});
    pointer_place(&(PointerPlace){.x = 400, .y = 100, .width = 20, .height = 20, .kind = POINT_BUTTON, .click = PAD_RIGHT, .times = 2});
    pointer_place(&(PointerPlace){.item = 7, .x = 100, .y = 300, .width = 100, .height = 10, .kind = POINT_SLIDER});
    pointer_place(&(PointerPlace){.x = 400, .y = 200, .width = 20, .height = 20, .kind = POINT_HELD, .click = PAD_LEFT});
    pointer_place(&(PointerPlace){.item = 9, .x = 500, .y = 100, .width = 20, .height = 200, .kind = POINT_SCROLL, .grip = 100 + menu.grip,
                                  .grip_length = 50});
}

static bool original;

static InputStep step_with(InputMode mode) {
    refreshes += 2;
    input_clock(refreshes);
    describe_menu();
    return input_take_step(mode, original);
}
static uint16_t step(InputMode mode) { return step_with(mode).pad.buttons; }

static void wait_steps(InputMode mode, int count) {
    for (int i = 0; i < count; i++)
        step(mode);
}

// A menu that has been up for a while, with the pointer in sight on none of its places
static void afresh(InputMode mode) {
    controls_reset();
    input_window_left();
    memset(&menu, 0, sizeof menu);
    menu.up = mode == MODE_MENU;
    menu.name = 1;
    menu.state = MENU_READY;
    menu.cursor = -1;
    tap("F12");                          // it does nothing, and hides the pointer
    step(mode);
    step(mode);
    if (mode == MODE_MENU) {
        input_mouse_moved(1, 1, 1, 1);
        wait_steps(mode, 31);
    }
}

static void move(float x, float y) { input_mouse_moved(x, y, 1, 1); }
static void press(float x, float y) { input_mouse_button(MOUSE_LEFT, true, x, y); }
static void let_go(float x, float y) { input_mouse_button(MOUSE_LEFT, false, x, y); }
static void click(float x, float y) {
    press(x, y);
    let_go(x, y);
}

// ---- Keys ------------------------------------------------------------------------------------------------------------------------------

static void test_taps(void) {
    afresh(MODE_PLAY);
    tap("E");
    check(step(MODE_PLAY) == PAD_CIRCLE && step(MODE_PLAY) == 0, "a tap within one step is down for one step");
    tap("E");
    tap("E");
    check(step(MODE_PLAY) == PAD_CIRCLE && step(MODE_PLAY) == 0 && step(MODE_PLAY) == PAD_CIRCLE && step(MODE_PLAY) == 0,
          "two taps within one step are two presses");
    key("E", true);
    check(step(MODE_PLAY) == PAD_CIRCLE && step(MODE_PLAY) == PAD_CIRCLE, "a key held stays down");
    key("E", false);
    key("E", true);
    check(step(MODE_PLAY) == 0 && step(MODE_PLAY) == PAD_CIRCLE, "let go and pressed again within one step is seen as a new press");
    key("E", false);
    step(MODE_PLAY);
    key("F", true);
    key("1", true);
    InputStep both = step_with(MODE_PLAY);
    check(both.pad.buttons == PAD_L2 && both.pad.sticks[1] == 0, "in play, keys pressed together count together");
}

static void test_order_in_menus(void) {
    afresh(MODE_MENU);
    tap("Down");
    tap("Enter");
    check(step(MODE_MENU) == PAD_DOWN && step(MODE_MENU) == PAD_CIRCLE && step(MODE_MENU) == 0,
          "in a menu, Down and Return within one step count one after the other");
    menu.state = MENU_BUSY;
    tap("Right");
    check(step(MODE_MENU) == 0 && step(MODE_MENU) == 0, "a press waits while the menu moves");
    menu.state = MENU_READY;
    check(step(MODE_MENU) == PAD_RIGHT, "and counts when it is done");
    step(MODE_MENU);
    menu.state = MENU_BUSY;
    tap("Right");
    int waited = 0;
    while (waited < 30 && step(MODE_MENU) == 0)
        waited++;
    check(waited > 5 && waited < 20, "but it does not wait for ever");
}

static void test_modes(void) {
    afresh(MODE_MENU);
    key("Escape", true);
    check(step(MODE_MENU) == PAD_CROSS, "Escape is back in a menu");
    check(step(MODE_PLAY) == 0 && step(MODE_PLAY) == 0, "still held when play goes on, it does not open the pause");
    key("Escape", false);
    step(MODE_PLAY);
    key("Escape", true);
    check(step(MODE_PLAY) == PAD_SELECT, "pressed again it does");
    check(step(MODE_PAUSE) == 0, "in the pause that it opened it is back, but not before it is pressed again");
    key("Escape", false);
    key("W", true);
    step(MODE_PLAY);
    check(step(MODE_MENU) == 0, "W held from play does not move a menu's cursor");
    check(step_with(MODE_PLAY).pad.sticks[3] == 0, "and walks on when play goes on");
    afresh(MODE_MENU);
    input_mouse_button(MOUSE_RIGHT, true, 110, 110);
    check(step(MODE_MENU) == 0 && step(MODE_TITLE) == 0 && step(MODE_PAUSE) == 0, "the right mouse button does nothing in menus");
    input_mouse_button(MOUSE_RIGHT, false, 110, 110);
    step(MODE_PLAY);
    input_mouse_button(MOUSE_RIGHT, true, 110, 110);
    check(step(MODE_PLAY) == PAD_R1 && step(MODE_PLAY) == PAD_R1, "in play, held, it readies the weapon");
}

static void test_screens(void) {
    afresh(MODE_MENU);
    key("E", true);
    check(step(MODE_MENU) == PAD_CIRCLE, "E chooses in a menu");
    key("E", false);
    step(MODE_MENU);
    key("E", true);
    check(step(MODE_PAGES) == PAD_R1, "where there are pages it turns them, and does not choose");
    key("E", false);
    step(MODE_PAGES);
    tap("Space");
    check(step(MODE_TITLE) == PAD_START, "Space starts at the title");
    step(MODE_TITLE);
    tap("Escape");
    check(step(MODE_TITLE) == 0 && step(MODE_TITLE) == 0, "Escape does not");
    tap("Escape");
    check(step(MODE_SCENE) == PAD_START, "but skips a scene");
    tap("Left Shift");
    step(MODE_MENU);
    check(step(MODE_MENU) == 0, "Shift is not back");
    const Source a = source_named("Pad A"), b = source_named("Pad B");
    input_button(FIRST_CONTROLLER, a, true);
    check(step(MODE_MENU) == PAD_CIRCLE, "a controller's lower button chooses in menus");
    check(step(MODE_PLAY) == PAD_CIRCLE, "still held in play, it stays down, so the game sees no new press");
    input_button(FIRST_CONTROLLER, a, false);
    step(MODE_PLAY);
    input_button(FIRST_CONTROLLER, a, true);
    check(step(MODE_PLAY) == PAD_CIRCLE, "in play it acts");
    input_button(FIRST_CONTROLLER, a, false);
    step(MODE_PLAY);
    input_button(FIRST_CONTROLLER, b, true);
    check(step(MODE_PLAY) == PAD_CROSS, "and the right one runs");
    input_button(FIRST_CONTROLLER, b, false);
    step(MODE_PLAY);
    input_button(FIRST_CONTROLLER, a, true);
    input_button(FIRST_CONTROLLER, a, false);
    step(MODE_PLAY);
    controls.right_button_chooses = true;
    input_button(FIRST_CONTROLLER, b, true);
    check(step(MODE_MENU) == PAD_CIRCLE, "with the setting, the right button chooses");
    input_button(FIRST_CONTROLLER, b, false);
    step(MODE_PLAY);
    input_button(FIRST_CONTROLLER, b, true);
    check(step(MODE_PLAY) == PAD_CIRCLE, "and acts, as on the disc");
    input_button(FIRST_CONTROLLER, b, false);
    step(MODE_PLAY);
    controls_reset();
    input_button(FIRST_CONTROLLER, a, true);
    check(step(MODE_TITLE) == PAD_START, "at PRESS START a controller's lower button starts");
    original = true;
    check(step(MODE_TITLE) == PAD_CROSS, "but in original mode it is cross, which does nothing there");
    original = false;
    input_button(FIRST_CONTROLLER, a, false);
    step(MODE_PLAY);
    const Source start = source_named("Pad Start");
    input_button(FIRST_CONTROLLER, start, true);
    check(step(MODE_PLAY) == PAD_SELECT, "START is the pause in play");
    check(step(MODE_PAUSE) == PAD_SELECT, "and closes it");
    check(step(MODE_MENU) == 0, "but it is no reset on a settings page");
    input_button(FIRST_CONTROLLER, start, false);
    step(MODE_TITLE);
    input_button(FIRST_CONTROLLER, start, true);
    check(step(MODE_TITLE) == PAD_START && step(MODE_SCENE) == PAD_START, "at the title it still starts, and it skips a scene");
    original = true;
    step(MODE_MENU);
    input_button(FIRST_CONTROLLER, start, false);
    step(MODE_PLAY);
    input_button(FIRST_CONTROLLER, start, true);
    check(step(MODE_PLAY) == PAD_START, "in original mode it is the inventory, whatever the setting says");
    original = false;
    step(MODE_PLAY);
    input_button(FIRST_CONTROLLER, start, false);
    step(MODE_PLAY);
    controls.start_pauses = false;
    input_button(FIRST_CONTROLLER, start, true);
    check(step(MODE_PLAY) == PAD_START, "and the setting turns it back");
    input_button(FIRST_CONTROLLER, start, false);
    step(MODE_PLAY);
    key("Left Command", true);
    key("Q", true);
    InputStep s = step_with(MODE_PLAY);
    s = s.close_program ? s : step_with(MODE_PLAY);
    check(s.close_program && s.pad.buttons == 0, "Command and Q close the program and do not ready the weapon");
}

static void test_sticks(void) {
    afresh(MODE_PLAY);
    check(memcmp(step_with(MODE_PLAY).pad.sticks, MIDDLE, 4) == 0, "sticks rest in the middle");
    key("W", true);
    key("D", true);
    InputStep s = step_with(MODE_PLAY);
    check(s.pad.sticks[2] == 218 && s.pad.sticks[3] == 37, "two directions reach no further than one");
    key("A", true);
    s = step_with(MODE_PLAY);
    check(s.pad.sticks[2] == 0x80 && s.pad.sticks[3] == 0, "left and right together cancel");
    key("A", false);
    key("D", false);
    afresh(MODE_MENU);
    key("Up", true);
    step(MODE_MENU);
    key("Down", true);
    check(step(MODE_MENU) == 0, "up and down together cancel");
}

static void test_leaving(void) {
    afresh(MODE_PLAY);
    controls.switched[action_named("run")] = true;
    tap("Left Shift");
    check(step(MODE_PLAY) == PAD_CROSS && step(MODE_PLAY) == PAD_CROSS && step(MODE_PLAY) == PAD_CROSS, "a switched key stays on after a tap");
    tap("Left Shift");
    check(step(MODE_PLAY) == 0 && step(MODE_PLAY) == 0, "and ends with the next");
    tap("Left Shift");
    key("W", true);
    input_mouse_button(MOUSE_RIGHT, true, 0, 0);
    step(MODE_PLAY);
    input_window_left();
    InputStep s = step_with(MODE_PLAY);
    check(s.pad.buttons == 0 && memcmp(s.pad.sticks, MIDDLE, 4) == 0, "leaving the window lets everything go");
    key("W", false);
    check(step(MODE_PLAY) == 0, "a key let go elsewhere does no harm");
    key("W", true);
    check(step_with(MODE_PLAY).pad.sticks[3] == 0, "and works again");
}

static void test_controllers(void) {
    enum { FIRST = FIRST_CONTROLLER, SECOND };
    const Source a = source_named("Pad B"), up = source_named("Pad Left Stick Up"), trigger = source_named("Pad Left Trigger");
    afresh(MODE_PLAY);
    input_button(FIRST, a, true);
    input_button(SECOND, a, true);
    step(MODE_PLAY);
    input_button(FIRST, a, false);
    check(step(MODE_PLAY) == PAD_CROSS, "a button held on two controllers stays down when one lets go");
    input_axis(SECOND, up, 0.25f);
    input_axis(SECOND, trigger, 1);
    check(input_last_device() == SECOND, "the controller used last is known");
    InputStep s = step_with(MODE_PLAY);
    check(s.pad.buttons == (PAD_CROSS | PAD_L2) && s.pad.sticks[3] == 79, "a stick moves by degrees from where the game walks, a trigger is a button");
    input_axis(SECOND, trigger, 0.05f);
    s = step_with(MODE_PLAY);
    check(!(s.pad.buttons & PAD_L2), "a trigger that is nearly up is up");
    input_axis(SECOND, trigger, 0.2f);
    s = step_with(MODE_PLAY);
    check(s.pad.buttons & PAD_L2, "a touch of a trigger is a press, as on the PS2");
    input_device_gone(SECOND);
    s = step_with(MODE_PLAY);
    check(s.pad.buttons == 0 && s.pad.sticks[3] == 0x80, "a controller that is unplugged lets everything go");
    input_button(FIRST, a, true);
    input_button(FIRST, a, false);
    input_device_gone(FIRST);
    check(step(MODE_PLAY) == PAD_CROSS && step(MODE_PLAY) == 0, "its last tap still counts");
}

static void test_waiting(void) {
    afresh(MODE_MENU);
    tap("Enter");
    refreshes += 60;                     // the game loads
    check(step(MODE_MENU) == 0 && step(MODE_MENU) == 0, "a tap from before a long load is forgotten");
    key("Down", true);
    refreshes += 60;
    check(step(MODE_MENU) == PAD_DOWN, "a key still held counts");
}

static void test_full_screen(void) {
    afresh(MODE_MENU);
    key("Left Alt", true);
    tap("Enter");
    InputStep s = step_with(MODE_MENU);
    s = s.full_screen ? s : step_with(MODE_MENU);
    check(s.full_screen && s.pad.buttons == 0, "Alt with Return is full screen and nothing else");
    check(!step_with(MODE_MENU).full_screen, "once");
    tap("E");
    check(step(MODE_MENU) == PAD_CIRCLE, "Alt with a key that has nothing of its own is that key");
}

// ---- The mouse -------------------------------------------------------------------------------------------------------------------------

// What a click presses: its button goes down in one step and comes up in the next.
static uint16_t after_click(float x, float y) {
    click(x, y);
    uint16_t early = step(MODE_MENU);
    return early ? 0xFFFF : step(MODE_MENU);
}

static void test_pointer(void) {
    afresh(MODE_MENU);
    move(150, 130);
    step(MODE_MENU);
    check(menu.cursor == 1 && input_pointer_shows(), "pointing marks the row");
    move(150, 110);
    check(after_click(150, 150) == PAD_CIRCLE && menu.cursor == 2, "moved and clicked at once: the click's own place counts");
    step(MODE_MENU);
    click(150, 130);
    move(150, 150);
    step(MODE_MENU);
    check(step(MODE_MENU) == PAD_CIRCLE && menu.cursor == 1, "a move after a click does not carry it off");
    step(MODE_MENU);
    check(menu.cursor == 2, "it counts a step later");
    check(after_click(50, 50) == 0 && step(MODE_MENU) == 0, "a click beside every place does nothing");
    check(after_click(-20, 110) == 0 && step(MODE_MENU) == 0, "nor does one on the bars beside the picture");
    check(after_click(299.9f, 119.9f) == PAD_CIRCLE && menu.cursor == 0, "the last dot of a row is its own");
    step(MODE_MENU);
    press(150, 110);
    step(MODE_MENU);
    move(150, 150);
    step(MODE_MENU);
    let_go(150, 150);
    check(step(MODE_MENU) == 0 && step(MODE_MENU) == 0, "a press is taken back by letting go elsewhere");
    press(150, 110);
    step(MODE_MENU);
    move(150, 150);
    step(MODE_MENU);
    move(151, 111);
    step(MODE_MENU);
    let_go(151, 111);
    check(step(MODE_MENU) == PAD_CIRCLE && menu.cursor == 0, "come back to where it went down, it counts, and takes what is lit");
}

static void test_hidden_pointer(void) {
    afresh(MODE_MENU);
    move(150, 110);
    step(MODE_MENU);
    tap("Down");
    menu.cursor = 1;                     // as the game moves it
    menu.marks = 0;
    wait_steps(MODE_MENU, 2);
    check(menu.cursor == 1 && menu.marks == 0 && !input_pointer_shows(), "a resting pointer leaves the keys alone, and hides");
    check(after_click(150, 110) == 0 && step(MODE_MENU) == 0 && menu.cursor == 1 && input_pointer_shows(),
          "a click while no pointer is seen only brings it back");
    check(after_click(150, 110) == PAD_CIRCLE && menu.cursor == 0, "the next one chooses");
    wait_steps(MODE_MENU, 300);
    input_button(FIRST_CONTROLLER, source_named("Pad Down"), true);
    input_button(FIRST_CONTROLLER, source_named("Pad Down"), false);
    wait_steps(MODE_MENU, 300);
    check(after_click(150, 110) == 0, "after a controller too, however long ago");
    input_window_left();
    step(MODE_MENU);
    input_window_back();
    check(after_click(150, 110) == 0 && step(MODE_MENU) == 0, "the click that brings the window back chooses nothing");
    check(after_click(150, 110) == PAD_CIRCLE, "the one after it does");
    input_window_left();
    input_window_back();
    move(150, 112);
    check(after_click(150, 112) == PAD_CIRCLE, "so does one after the mouse has moved in the window");
    tap("Down");
    step(MODE_TITLE);
    click(5, 5);
    step(MODE_TITLE);
    check(input_pointer_shows(), "at the title a click counts at once");
}

static void test_presses_of_a_click(void) {
    afresh(MODE_MENU);
    check(after_click(410, 110) == PAD_RIGHT && step(MODE_MENU) == 0, "the first of two presses");
    menu.state = MENU_TURNING;
    check(step(MODE_MENU) == 0 && step(MODE_MENU) == 0, "the second waits while the menu turns");
    menu.state = MENU_READY;
    check(step(MODE_MENU) == PAD_RIGHT && step(MODE_MENU) == 0 && step(MODE_MENU) == 0, "and comes once");
    after_click(410, 110);
    menu.name = 2;
    check(step(MODE_MENU) == 0 && step(MODE_MENU) == 0, "for another menu it is dropped");
    wait_steps(MODE_MENU, 31);
    press(410, 210);
    check(step(MODE_MENU) == PAD_LEFT && step(MODE_MENU) == PAD_LEFT, "an arrow that repeats is held with the mouse");
    move(440, 210);
    check(step(MODE_MENU) == 0 && step(MODE_MENU) == 0, "not once the pointer has left it");
    move(410, 210);
    check(step(MODE_MENU) == PAD_LEFT, "again when it comes back");
    let_go(410, 210);
    check(step(MODE_MENU) == 0, "and let go with it");
}

static void test_double_click(void) {
    afresh(MODE_MENU);
    check(after_click(150, 110) == PAD_CIRCLE, "the first of a double click chooses");
    menu.name = 2;
    for (int i = 0; i < 28; i += 4)
        check(after_click(150, 110) == 0 && step(MODE_MENU) == 0 && step(MODE_MENU) == 0, "for a second no other chooses on the screen that opened");
    wait_steps(MODE_MENU, 5);
    check(after_click(150, 110) == PAD_CIRCLE, "a later click does");
    menu.name = 3;
    step(MODE_MENU);
    move(152, 111);
    step(MODE_MENU);
    check(after_click(152, 111) == 0, "a hand that shakes has not moved");
    move(150, 131);
    check(after_click(150, 131) == PAD_CIRCLE && menu.cursor == 1, "one that moves to a row and clicks at once has");
    menu.name = 4;
    menu.asks = menu.much = true;
    menu.cursor = 2;
    wait_steps(MODE_MENU, 900);
    check(after_click(150, 131) == 0 && menu.cursor == 2, "a question that buys or erases takes no click before the mouse has moved, however late");
    move(150, 110);
    check(after_click(150, 110) == PAD_CIRCLE && menu.cursor == 0, "then it does");
    // The question closes and opens again on the same step number
    menu.up = false;
    step(MODE_MENU);
    menu.up = true;
    wait_steps(MODE_MENU, 60);
    check(after_click(150, 110) == 0, "opened again, it asks for a move again");
}

static void test_drag(void) {
    afresh(MODE_MENU);
    press(125, 305);
    step(MODE_MENU);
    check(menu.cursor == 7 && menu.slider == 250, "a slider goes where it is clicked");
    move(180, 20);
    step(MODE_MENU);
    check(menu.slider == 800 && menu.cursor == 7, "and follows the mouse, even off it");
    move(900, 20);
    step(MODE_MENU);
    check(menu.slider == 1000, "up to its end");
    let_go(900, 20);
    move(110, 305);
    wait_steps(MODE_MENU, 2);
    check(menu.slider == 1000, "until the button is let go");

    menu.grip = 60;
    menu.slider = -1;
    step(MODE_MENU);
    press(510, 170);
    wait_steps(MODE_MENU, 3);
    let_go(510, 170);
    wait_steps(MODE_MENU, 2);
    check(menu.slider == -1, "a bar's grip that is only touched stays where it is");
    press(510, 209);
    step(MODE_MENU);
    move(510, 224);
    step(MODE_MENU);
    check(menu.slider == 500, "taken anywhere, it moves as far as the mouse");
    move(510, 0);
    let_go(510, 0);
    wait_steps(MODE_MENU, 2);
    check(menu.slider == 0, "up to the end");
    press(510, 275);
    step(MODE_MENU);
    check(menu.slider == 1000, "beside the grip, the bar comes to the pointer");
    let_go(510, 275);
    step(MODE_MENU);
}

static bool is_lifted(void) {
    int32_t item;
    float x, y;
    return pointer_lifted(&item, &x, &y);
}

static void lift_row(void) {
    afresh(MODE_MENU);
    memset(&dropped, 0, sizeof dropped);
    menu.lifts = true;
    step(MODE_MENU);
    press(150, 110);
    step(MODE_MENU);
    move(150, 135);
    step(MODE_MENU);
}

static void test_lifting(void) {
    lift_row();
    check(is_lifted() && menu.cursor == 0, "a thing moved with the button down is lifted, and nothing else is marked");
    let_go(420, 400);
    check(step(MODE_MENU) == 0 && step(MODE_MENU) == 0 && dropped.drops == 1 && dropped.item == 0 && dropped.x == 420 && dropped.y == 400,
          "it is dropped where the button comes up, and that is no click");
    afresh(MODE_MENU);
    menu.lifts = true;
    step(MODE_MENU);
    press(150, 110);
    move(153, 112);
    let_go(153, 112);
    uint16_t pressed = step(MODE_MENU);
    pressed |= step(MODE_MENU);
    check(pressed == PAD_CIRCLE && !is_lifted() && dropped.drops == 1, "a hand that shakes clicks");
    lift_row();
    let_go(150, 135);
    menu.name = 2;
    wait_steps(MODE_MENU, 2);
    click(150, 135);
    check((step(MODE_MENU) | step(MODE_MENU)) == PAD_CIRCLE, "a click right after a drop is meant, though the menu came up anew");
    menu.name = 1;
    lift_row();
    pointer_put_back();
    let_go(150, 135);
    check(!is_lifted() && step(MODE_MENU) == 0 && dropped.drops == 0, "put back, the button does nothing when it comes up");
    lift_row();
    menu.name = 2;
    step(MODE_MENU);
    check(!is_lifted(), "another menu puts it back");
    let_go(150, 135);
    check(step(MODE_MENU) == 0 && dropped.drops == 0, "and nothing is dropped or clicked there");
    lift_row();
    menu.lifts = false;
    let_go(150, 135);
    check(step(MODE_MENU) == 0 && dropped.drops == 0, "a thing that has gone from its place cannot be dropped");
    lift_row();
    input_window_left();
    let_go(150, 135);
    check(step(MODE_MENU) == 0 && !is_lifted() && dropped.drops == 0, "nor one that was on its way when the window was left");
    afresh(MODE_MENU);
    menu.lifts = true;
    step(MODE_MENU);
    press(150, 110);
    move(300, 300);
    let_go(300, 300);
    wait_steps(MODE_MENU, 2);
    check(dropped.drops == 1 && dropped.x == 300, "all at once it is dropped as well");
}

static void test_wheel(void) {
    afresh(MODE_MENU);
    input_wheel(1, 150, 110);
    check(step(MODE_MENU) == PAD_LEFT && step(MODE_MENU) == 0, "the wheel presses once a notch");
    input_wheel(-0.5f, 150, 110);
    check(step(MODE_MENU) == 0, "half a notch does nothing yet");
    input_wheel(-0.5f, 150, 110);
    check(step(MODE_MENU) == PAD_RIGHT, "two halves do");
    step(MODE_MENU);
    for (int i = 0; i < 5; i++)
        input_wheel(1, 150, 110);
    int presses = 0;
    for (int i = 0; i < 80; i++)
        presses += step(MODE_MENU) == PAD_LEFT;
    check(presses == 5, "five notches at once are five");
    input_wheel(300, 150, 110);
    for (presses = 0; presses < 100 && step(MODE_MENU) == PAD_LEFT; presses++)
        step(MODE_MENU);
    check(presses == 8, "a free wheel spun hard stops within a moment");
    move(150, 130);
    step(MODE_MENU);
    menu.scrolls = true;
    menu.first = 0;
    input_wheel(-50, 150, 130);
    step(MODE_MENU);
    menu.cursor = 0;                     // the game keeps it among the lines that show now
    check(menu.first == 50, "a long list moves by every notch");
    step(MODE_MENU);
    check(menu.cursor == 1, "and what lies under the pointer is lit again");
}

static void test_moving_menu(void) {
    afresh(MODE_MENU);
    menu.name = 5;
    menu.state = MENU_BUSY;
    move(150, 150);
    step(MODE_MENU);
    check(menu.cursor == -1, "a menu that still opens cannot be pointed at");
    menu.state = MENU_READY;
    step(MODE_MENU);
    check(menu.cursor == 2, "when it is open, the row under the pointer is marked");
    menu.name = 2;
    menu.cursor = 0;
    step(MODE_MENU);
    check(menu.cursor == 2, "so it is on a menu that opens under a resting pointer");
    tap("Down");
    step(MODE_MENU);
    menu.name = 3;
    menu.cursor = 0;
    step(MODE_MENU);
    check(menu.cursor == 0, "but not once keys are used");
    move(150, 150);
    menu.name = 4;
    menu.state = MENU_BUSY;
    menu.asks = true;
    menu.cursor = 1;
    step(MODE_MENU);
    menu.state = MENU_READY;
    wait_steps(MODE_MENU, 2);
    check(menu.cursor == 1, "a question that opens under the pointer keeps the game's own first choice");
    move(150, 151);
    step(MODE_MENU);
    check(menu.cursor == 2, "until the mouse moves on it");
}

// A wheel of pictures takes 8 steps to turn by one, and takes no key meanwhile.
static int turns_of_a_wheel(int presses, int between) {
    int turned = 0, busy = 0;
    for (int i = 0; i < 400; i++) {
        if (presses && i % between == 0) {
            tap("Right");
            presses--;
        }
        menu.state = busy ? MENU_TURNING : MENU_READY;
        uint16_t buttons = step(MODE_MENU);
        if (busy)
            busy--;
        else if (buttons == PAD_RIGHT) {
            turned++;
            busy = 8;
        }
    }
    return turned;
}

static void test_quick_presses(void) {
    afresh(MODE_MENU);
    check(turns_of_a_wheel(6, 5) == 6, "six quick presses turn a wheel six times");
    check(turns_of_a_wheel(6, 1) == 6, "even with no pause between them");
    int many = turns_of_a_wheel(40, 1);
    check(many >= 6 && many <= 12, "but it does not turn on for long after forty");
    original = true;
    check(turns_of_a_wheel(6, 5) < 6, "in original mode they are lost, as on the PS2");
    original = false;
}

static void test_sticks_in_menus(void) {
    const Source right = source_named("Pad Left Stick Right"), down = source_named("Pad Left Stick Down");
    afresh(MODE_MENU);
    for (int degrees = 0; degrees <= 90; degrees += 5) {
        float turn = (float)degrees * 3.14159265f / 180;
        input_axis(FIRST_CONTROLLER, right, sinf(turn) * 0.9f);
        input_axis(FIRST_CONTROLLER, down, cosf(turn) * 0.9f);
        InputStep s = step_with(MODE_MENU);
        s = step_with(MODE_MENU);
        if (degrees != 45)
            check(s.pad.buttons == (degrees < 45 ? PAD_DOWN : PAD_RIGHT) && memcmp(s.pad.sticks, MIDDLE, 4) == 0,
                  "a stick counts for the nearest direction, up to half way to the next");
        input_axis(FIRST_CONTROLLER, right, 0);
        input_axis(FIRST_CONTROLLER, down, 0);
        wait_steps(MODE_MENU, 3);
    }
    check(step(MODE_MENU) == 0, "and lets go");
}

static void test_any_key(void) {
    afresh(MODE_MESSAGE);
    static const char *const keys[] = {"X", "Down", "Left Shift", "F5", "M", "Keypad 0", "Escape"};
    for (unsigned i = 0; i < sizeof keys / sizeof *keys; i++) {
        tap(keys[i]);
        check(step(MODE_MESSAGE) == PAD_CIRCLE && step(MODE_MESSAGE) == 0, "any key ends a message");
    }
    tap("F11");
    InputStep s = step_with(MODE_MESSAGE);
    check(s.full_screen && s.pad.buttons == 0, "but not the one for full screen");
    step(MODE_MESSAGE);
}

// Testers 3 and 4, 30 December
static void test_woken_pointer(void) {
    afresh(MODE_MENU);
    menu.name = 6;
    menu.asks = menu.much = true;
    menu.cursor = 1;
    step(MODE_MENU);
    move(150, 110);
    wait_steps(MODE_MENU, 40);
    check(menu.cursor == 0 && pointer_over(), "the pointer lies on Yes");
    tap("Right");
    menu.cursor = 1;
    wait_steps(MODE_MENU, 3);
    for (int i = 0; i < 4; i++)
        check(after_click(150, 110) == 0 && step(MODE_MENU) == 0 && menu.cursor == 1, "clicks that found it hidden never answer such a question");
    check(!pointer_over(), "and the pointer does not promise that they do");
    move(150, 114);
    check(after_click(150, 114) == PAD_CIRCLE && menu.cursor == 0, "once the mouse has moved they do");
    move(150, 150);
    step(MODE_MENU);
    input_window_left();
    input_window_back();
    for (int i = 0; i < 3; i++)
        check(after_click(150, 150) == 0 && step(MODE_MENU) == 0, "the same after another window");
}

static void test_brushed_answer(void) {
    afresh(MODE_MENU);
    menu.name = 7;
    menu.asks = menu.much = true;
    menu.cursor = 2;
    wait_steps(MODE_MENU, 2);
    move(150, 110);
    step(MODE_MENU);
    check(menu.cursor == 0, "the pointer marks an answer");
    move(5, 5);
    step(MODE_MENU);
    check(menu.cursor == 2, "and leaves the game's own first choice when it goes on");
    tap("Left");
    menu.cursor = 0;
    step(MODE_MENU);
    move(8, 8);
    step(MODE_MENU);
    check(menu.cursor == 0, "but what the keys have marked stays");
}

static void test_map_in_original_mode(void) {
    const Source upper = source_named("Pad Y"), start = source_named("Pad Start");
    afresh(MODE_MAP);
    input_button(FIRST_CONTROLLER, start, true);
    check(step(MODE_MAP) == PAD_SELECT, "START leads from the map to the pause menu");
    input_button(FIRST_CONTROLLER, start, false);
    step(MODE_MAP);
    original = true;
    input_button(FIRST_CONTROLLER, upper, true);
    check(step(MODE_MAP) == PAD_TRIANGLE, "in original mode the upper button is triangle on the map too");
    input_button(FIRST_CONTROLLER, upper, false);
    step(MODE_MAP);
    original = false;
}

static void test_switch_for_controller(void) {
    const Source runs = source_named("Pad B");
    afresh(MODE_PLAY);
    controls_reset();
    controls.switched[action_named("run")] = true;
    for (int i = 0; i < 2; i++) {
        input_button(FIRST_CONTROLLER, runs, true);
        step(MODE_PLAY);
        input_button(FIRST_CONTROLLER, runs, false);
        step(MODE_PLAY);
        check(step(MODE_PLAY) == (i ? 0 : PAD_CROSS), "a switch counts for a controller too");
    }
    controls_reset();
}

static void test_walking(void) {
    afresh(MODE_PLAY);
    controls_reset();
    key("Left Shift", true);
    key("Left Ctrl", true);
    check(step(MODE_PLAY) == 0, "the walk key takes running away");
    key("Left Ctrl", false);
    check(step(MODE_PLAY) == PAD_CROSS, "and gives it back");
    key("Left Shift", false);
    step(MODE_PLAY);
    controls.switched[action_named("run")] = controls.switched[action_named("ready")] = true;
    tap("Left Shift");
    check(step(MODE_PLAY) == PAD_CROSS && step(MODE_PLAY) == PAD_CROSS, "running is switched on");
    key("Left Ctrl", true);
    check(step(MODE_PLAY) == 0 && step(MODE_PLAY) == 0, "the walk key holds it back");
    key("Left Ctrl", false);
    input_mouse_button(MOUSE_RIGHT, true, 0, 0);
    input_mouse_button(MOUSE_RIGHT, false, 0, 0);
    check(step(MODE_PLAY) == (PAD_CROSS | PAD_R1), "both are on");
    check(step(MODE_STATUS) == 0, "neither presses anything in a menu");
    step(MODE_PLAY);
    check(step(MODE_PLAY) == PAD_CROSS, "after it running goes on, and the weapon is down");
    controls_reset();
}

static void test_controller_keys(void) {
    const Source lb = source_named("Pad Left Shoulder"), x = source_named("Pad X"), y = source_named("Pad Y");
    int reload = action_named("reload"), turn = action_named("quick_turn");
    afresh(MODE_PLAY);
    controls_reset();
    check(controller_key_of(reload, PAD_L1) == lb && controller_key_of(turn, 0) == NO_SOURCE, "a controller has its buttons, and none for the quick turn");
    controller_key_set(reload, PAD_L1, x);
    check(controller_key_of(reload, PAD_L1) == x && controller_key_of(action_named("speak"), PAD_SQUARE) == lb, "a button that has work changes places");
    controller_key_set(turn, 0, y);
    input_button(FIRST_CONTROLLER, y, true);
    InputStep s = step_with(MODE_PLAY);
    check(s.quick_turn && !(s.pad.buttons & PAD_TRIANGLE), "the quick turn can have a button of a controller");
    input_button(FIRST_CONTROLLER, y, false);
    step(MODE_PLAY);
    step(MODE_PAGES);
    input_button(FIRST_CONTROLLER, lb, true);
    check(step(MODE_PAGES) & PAD_L1, "in menus the buttons stay where they were");
    input_button(FIRST_CONTROLLER, lb, false);
    step(MODE_PAGES);
    check(controls.sources[turn][0] == source_named("X"), "and the keyboard keeps its key");
    controls_reset();
}

static void test_own_camera(void) {
    enum { QUARTER = 0x4000 };
    const Source right = source_named("Pad Right Stick Right"), up = source_named("Pad Up"), l2 = source_named("Pad Left Trigger");
    afresh(MODE_PLAY);
    controls_reset();
    input_axis(FIRST_CONTROLLER, right, 1);
    InputStep s = step_with(MODE_PLAY);
    check(s.pad.sticks[0] == 0xFF && s.look_across == 0, "with the game's camera the right stick calls out");
    input_view_turns(true);
    s = step_with(MODE_PLAY);
    check(s.pad.sticks[0] == 0x80 && s.look_across == 1, "with one's own it turns the camera");
    input_axis(FIRST_CONTROLLER, l2, 1);
    s = step_with(MODE_PLAY);
    check(s.pad.sticks[0] == 0xFF && s.look_across == 0, "but with L2 it calls a partner");
    input_axis(FIRST_CONTROLLER, l2, 0);
    input_axis(FIRST_CONTROLLER, right, 0);
    input_button(FIRST_CONTROLLER, up, true);
    s = step_with(MODE_PLAY);
    check(s.pad.sticks[1] == 0 && !(s.pad.buttons & PAD_UP), "the direction buttons call out then");
    input_button(FIRST_CONTROLLER, up, false);
    input_view_turns(false);
    key("V", true);
    check(step_with(MODE_PLAY).change_camera && !step_with(MODE_PLAY).change_camera, "the key for the camera counts once");
    key("V", false);
    step(MODE_PLAY);
    int32_t turned = 0;
    for (int i = 0; i < 1500; i++)
        turned += view_turn(1, 0, 0, 0).right;
    check(abs(turned - QUARTER) <= 1, "a slow hand turns the camera as far as a quick one");
    check(view_turn(0, 0, 0.1f, 0).right == 0, "a stick that rests turns nothing");
}

// The key with a character that can turn from step `can` on. Answers the step in which the game sees down and a fresh press of run, or -1
static int turns_at(int can, bool runs) {
    bool before = runs;
    quick_turn_forget();
    PadInput running = {runs ? PAD_CROSS : 0, {0x80, 0x80, 0x80, 0}};
    quick_turn_step(&(PadInput){running.buttons, {0x80, 0x80, 0x80, 0}}, false, CHARACTER_CAN_TURN, PAD_CROSS);
    for (int i = 0; i < 30; i++) {
        PadInput pad = running;
        quick_turn_step(&pad, i == 0, i >= can ? CHARACTER_CAN_TURN : 0, PAD_CROSS);
        bool now = pad.buttons & PAD_CROSS;
        if (now && !before && pad.buttons & PAD_DOWN && pad.sticks[3] == 0x80)
            return i;
        before = now;
    }
    return -1;
}

static void test_quick_turn(void) {
    afresh(MODE_PLAY);
    controls_reset();
    key("X", true);
    check(step_with(MODE_PLAY).quick_turn && !step_with(MODE_PLAY).quick_turn, "the key for turning counts once");
    key("X", false);
    check(turns_at(0, false) == 0, "one who walks turns at once");
    check(turns_at(0, true) == 1, "one who runs lets go of the run button for a step first");
    check(turns_at(10, false) == 10, "an early press waits");
    check(turns_at(20, false) == -1, "but not for long");
    quick_turn_forget();
    PadInput pad = {0};
    for (int i = 0; i < 5; i++) {
        pad = (PadInput){PAD_CROSS, {0x80, 0x80, 0x80, 0}};
        quick_turn_step(&pad, i == 0, CHARACTER_CAN_TURN, PAD_CROSS);
    }
    check(pad.buttons == (PAD_CROSS | PAD_UP) && pad.sticks[3] == 0x80, "with the keys still held the character runs on the new way");
    pad = (PadInput){0, {0x80, 0x80, 0, 0x80}};
    quick_turn_step(&pad, false, CHARACTER_CAN_TURN, PAD_CROSS);
    check(pad.buttons == 0 && pad.sticks[2] == 0, "until they change");
}

// ---- A character, much simpler than the game's: a shot takes 20 steps, and lowering the weapon 5 ----------------------------------

static struct { int shots, shot_left, lowering, opened, stage; bool empty, walks, aims; uint16_t before; } person;

static void person_step(uint16_t buttons, bool pushes) {
    PadInput pad = {buttons, {0x80, 0x80, 0x80, (uint8_t)(pushes ? 0 : 0x80)}};
    bool stands = !person.walks && !person.aims && !person.lowering;
    bool ready = person.aims && person.shot_left == 0 && person.stage > 2;
    remember_step(&pad, (stands ? CHARACTER_CAN_OPEN : CHARACTER_COULD_STAND) | (person.aims && !person.shot_left ? CHARACTER_IS_READY : 0) |
                            person.stage << CHARACTER_STAGE, PAD_CIRCLE);
    uint16_t pressed = pad.buttons & ~person.before;
    person.before = pad.buttons;
    person.stage += person.stage < 100;
    if (pressed & PAD_START && stands)
        person.opened++;
    if (pressed & PAD_CIRCLE && ready) {
        person.shots++;
        person.shot_left = person.empty ? 0 : 20;
        person.stage = 0;
    }
    person.shot_left -= person.shot_left > 0;
    bool aims = pad.buttons & PAD_R1;
    person.lowering = person.aims && !aims ? 5 : person.lowering - (person.lowering > 0);
    if (aims && !person.aims)
        person.stage = 0;
    person.aims = aims;
    person.walks = pad.sticks[3] != 0x80;
}

static void new_person(void) {
    memset(&person, 0, sizeof person);
    remember_nothing();
    person_step(0, false);
}

static void test_early_presses(void) {
    new_person();
    for (int i = 0; i < 10; i++)
        person_step(0, true);
    person_step(PAD_START, true);
    for (int i = 0; i < 4 && !person.opened; i++)
        person_step(0, true);
    check(person.opened == 1, "Tab while walking opens the inventory at once");
    new_person();
    for (int i = 0; i < 20; i++)
        person_step(PAD_R1, false);
    person_step(PAD_R1 | PAD_START, false);
    for (int i = 0; i < 12; i++)
        person_step(PAD_R1, false);
    check(person.opened == 1 && person.shots == 0, "while aiming as soon as the weapon is down");

    new_person();
    person_step(PAD_R1, false);
    person_step(PAD_R1 | PAD_CIRCLE, false);
    for (int i = 0; i < 40; i++)
        person_step(PAD_R1, false);
    check(person.shots == 1, "a click just after the weapon goes up is one shot");
    for (int i = 0; i < 6; i++) {
        person_step(PAD_R1 | PAD_CIRCLE, false);
        person_step(PAD_R1, false);
    }
    for (int i = 0; i < 100; i++)
        person_step(PAD_R1, false);
    check(person.shots == 3, "six clicks in a moment are the shot and one ahead, never more");
    new_person();
    for (int i = 0; i < 100; i++)
        person_step(PAD_R1 | (i >= 10 ? PAD_CIRCLE : 0), false);
    check(person.shots == 1, "a button that is held fires once");
    new_person();
    person_step(PAD_R1, false);
    person_step(PAD_R1 | PAD_CIRCLE, false);
    for (int i = 0; i < 40; i++)
        person_step(0, false);
    check(person.shots == 0, "nothing is fired once the weapon is let go");
    new_person();
    person.empty = true;
    for (int i = 0; i < 100; i++)
        person_step(PAD_R1 | (i == 10 ? PAD_CIRCLE : 0), false);
    check(person.shots == 1, "an empty weapon clicks once");
}

// The game begins to load at a press while the character stands, and goes on as long as the button is held.
static int loaded_after(int early, int held, bool can) {
    int rounds = 0, loads = 0;
    bool before = true;
    remember_nothing();
    remember_step(&(PadInput){0, {0x80, 0x80, 0x80, 0x80}}, 0, PAD_CIRCLE);
    for (int i = 0; i < 90; i++) {
        PadInput pad = {i < held ? PAD_L1 : 0, {0x80, 0x80, 0x80, 0x80}};
        bool stands = i >= early && !loads;
        remember_step(&pad, (stands && can ? CHARACTER_CAN_LOAD : 0) | (loads ? CHARACTER_LOADS : 0), PAD_CIRCLE);
        bool down = pad.buttons & PAD_L1;
        if (stands && can && down && !before)
            loads = 1;
        else if (loads && ++loads % 10 == 0) {
            rounds++;
            loads = down ? 1 : 0;
            can = false;
        }
        before = down;
    }
    return rounds;
}

static int points_in_three_seconds(int every, int presses) {
    int points = 0;
    bool before = false;
    remember_nothing();
    remember_step(&(PadInput){0, {0x80, 0x80, 0x80, 0x80}}, 0, PAD_CIRCLE);
    for (int i = 0; i < 90; i++) {
        PadInput pad = {0, {0x80, 0x80, 0x80, 0x80}};
        struggle_step(&pad, i % every == 0 ? presses : 0, PAD_CIRCLE);
        bool down = pad.buttons & PAD_CIRCLE;
        points += down && !before ? 2 : 0;
        before = down;
    }
    return points;
}

static void test_struggle(void) {
    // Two thumbs on a controller come to about 80 in three seconds: the stick to and fro 8 times a second for 1, the buttons 9 times for 2
    check(points_in_three_seconds(4, 1) >= 80, "one key hammered 7 times a second is as good as a controller");
    check(points_in_three_seconds(1, 1) <= 92 && points_in_three_seconds(4, 3) <= 92, "and no haste makes it more than that");
    check(points_in_three_seconds(100, 1) == 4, "a key that is held is one press");
}

static void test_early_loading(void) {
    check(loaded_after(0, 1, true) == 1, "a press while standing loads");
    check(loaded_after(12, 90, true) >= 5, "held since before the end of a run, it loads and goes on");
    check(loaded_after(12, 2, true) == 1, "a short press during a run counts at its end");
    check(loaded_after(60, 2, true) == 0, "but not two seconds later");
    check(loaded_after(12, 90, false) == 0, "with nothing to load nothing happens");
}

static void test_play_goes_on(void) {
    afresh(MODE_PLAY);
    key("A", true);
    key("Left Shift", true);
    check(step(MODE_PLAY) == PAD_CROSS, "running");
    step(MODE_PAUSE);
    step(MODE_PAUSE);
    check(step(MODE_PLAY) == PAD_CROSS, "Shift still held after the pause is running");
    key("Left Shift", false);
    key("A", false);
    step(MODE_PLAY);
    const Source runs = source_named("Pad B");
    input_button(FIRST_CONTROLLER, runs, true);
    step(MODE_PLAY);
    step(MODE_PAUSE);
    check(step(MODE_PLAY) == PAD_CROSS, "with a controller too");
    input_button(FIRST_CONTROLLER, runs, false);
    step(MODE_PLAY);
    key("Escape", true);
    step(MODE_PLAY);
    step(MODE_PAUSE);
    check(step(MODE_PLAY) == 0, "but a key for one press is not pressed again by a menu that closes");
    key("Escape", false);
    step(MODE_PLAY);
}

static void test_wheel_as_key(void) {
    afresh(MODE_PLAY);
    controls_reset();
    controls_set(action_named("inventory"), 1, WHEEL_DOWN);
    for (int i = 0; i < 4; i++) {
        input_wheel(-1, 5, 5);
        check(step(MODE_PLAY) == PAD_START, "a notch opens the inventory");
        step(MODE_STATUS);
        step(MODE_STATUS);
        input_wheel(-1, 5, 5);
        check(step(MODE_STATUS) == PAD_START, "and the next closes it, every time");
        step(MODE_PLAY);
        step(MODE_PLAY);
    }
    controls_reset();
}

static void test_acceleration(void) {
    controls_reset();
    check(aim_gain(200, 0) == 1, "at first a quick hand aims no further than a slow one");
    controls.mouse_acceleration = true;
    check(aim_gain(5, 5) == 1 && aim_gain(30, 0) > 1.1f && aim_gain(0, -300) == 2.5f, "with acceleration it does, and a careful one stays exact");
    aim_step(true, true, 0, 0);
    int32_t quick = aim_step(true, true, 60, 0).turn, slow = 0;
    for (int i = 0; i < 10; i++)
        slow += aim_step(true, true, 6, 0).turn;
    check(quick > 2 * slow && slow > 0, "over the same way");
    aim_step(false, false, 0, 0);
    controls_reset();
}

static void test_aim_settings(const char *path) {
    FILE *file = fopen(path, "w");
    fputs("aim_at_pointer = on\naim_mark = Laser\nmouse_raw = off\nmouse_acceleration = on\n", file);
    fclose(file);
    check(controls_read(path, NULL) && controls.aims_at_pointer && controls.aim_mark == MARK_LASER, "the mark of the aim is read from the file");
    controls_write(path);
    controls_reset();
    check(!controls.aims_at_pointer && controls.aim_mark == MARK_CROSSHAIR, "at first the mouse's motion aims, and the mark is the crosshair");
    check(controls_read(path, NULL) && controls.aims_at_pointer && controls.aim_mark == MARK_LASER, "and it is written as it was");
    check(!controls.mouse_raw && controls.mouse_acceleration, "so are raw motion and acceleration");
    remove(path);
    controls_reset();
}

static void test_quick_keys(void) {
    afresh(MODE_PLAY);
    input_wheel(-1, 5, 5);
    check(step_with(MODE_PLAY).weapon_turn == 1 && step_with(MODE_PLAY).weapon_turn == 0, "a notch towards the player is the next weapon, once");
    input_wheel(1, 5, 5);
    InputStep now = step_with(MODE_PLAY);
    check(now.weapon_turn == -1 && now.pad.buttons == 0, "a notch away the one before, and the game sees no button");
    tap("7");
    check(step_with(MODE_PLAY).pocket == 3 && step_with(MODE_PLAY).pocket == 0, "7 is the third pocket, once");
    tap("F1");
    now = step_with(MODE_PLAY);
    check(now.pad.buttons == PAD_L2 && now.pad.sticks[0] == 0 && now.pad.sticks[1] == 0x80, "F1 is what F and 3 are together");
    tap("7");
    check(step_with(MODE_STATUS).pocket == 0, "none of it outside play");
    original = true;
    step(MODE_PLAY);
    input_wheel(-1, 5, 5);
    now = step_with(MODE_PLAY);
    check(now.pad.buttons == 0, "in original mode the wheel presses nothing");
    original = false;
}

static void test_items(void) {
    afresh(MODE_ITEM);
    tap("E");
    check(step(MODE_ITEM) == PAD_CIRCLE, "E chooses where no page can turn");
    step(MODE_ITEM);
    step(MODE_STATUS);
    tap("E");
    check(step(MODE_STATUS) == PAD_R1, "and turns the page where one can");
    step(MODE_STATUS);
}

static void test_changed_keys(void) {
    static const struct { const char *action, *key; InputMode opened; uint16_t closes; } screens[] = {
        {"inventory", "I", MODE_STATUS, PAD_START}, {"map", "N", MODE_MAP, PAD_CROSS}, {"pause", "P", MODE_PAUSE, PAD_SELECT},
    };
    for (unsigned i = 0; i < sizeof screens / sizeof *screens; i++) {
        afresh(MODE_PLAY);
        controls_reset();
        controls_set(action_named(screens[i].action), 0, source_named(screens[i].key));
        step(screens[i].opened);
        tap(screens[i].key);
        check(step(screens[i].opened) == screens[i].closes, "a changed key closes what it opened");
        step(screens[i].opened);
    }
    controls_reset();
}

static void test_original(void) {
    afresh(MODE_MENU);
    original = true;
    menu.state = MENU_BUSY;
    move(150, 150);
    press(150, 150);
    tap("Down");
    check(step_with(MODE_MENU).pad.buttons == PAD_DOWN && menu.cursor == -1 && !input_pointer_shows(),
          "in original mode there is no pointer, and no press waits for a menu");
    input_button(FIRST_CONTROLLER, source_named("Pad A"), true);
    check(step(MODE_MENU) == PAD_CROSS || step(MODE_MENU) == PAD_CROSS, "and a controller's lower button is cross");
    original = false;
}

static void test_aiming(void) {
    afresh(MODE_PLAY);
    input_mouse_moved(0, 0, 3, -2);
    input_mouse_moved(0, 0, 4, 1);
    InputStep s = step_with(MODE_PLAY);
    check(s.aim_across == 7 && s.aim_down == -1, "the mouse's motion between two steps is added up");
    s = step_with(MODE_PLAY);
    check(s.aim_across == 0 && s.aim_down == 0, "and given once");
}

static int32_t turn_all(int steps, float across) {
    int32_t all = 0;
    for (int i = 0; i < steps; i++)
        all += aim_step(true, true, across, 0).turn;
    return all;
}

static void test_aim_sums(void) {
    enum { QUARTER = 0x4000 };
    controls_reset();
    aim_step(false, false, 0, 0);
    Aim first = aim_step(true, true, 500, 500);
    check(first.turn == 0 && first.height == 0, "no jump as aiming begins: what the mouse did before does not count");
    int32_t slow = turn_all(6000, 0.25f), quick = turn_all(3, 500);
    check(abs(slow - quick) <= 1 && abs(quick - QUARTER) <= 1, "1500 dots are a quarter turn, slow or quick");
    check(abs(turn_all(6000, 0.25f) + turn_all(3, -500)) <= 1, "there and back ends where it began");
    check(turn_all(1000, 0) == 0, "a still mouse does not drift");
    controls.mouse_speed = 200;
    check(abs(turn_all(3, 500) - 2 * QUARTER) <= 1, "twice the speed, twice the turn");
    controls.mouse_speed_up_down = 50;
    check(turn_all(3, 500) == 2 * QUARTER, "the speed up and down leaves it alone");
    controls_reset();
    aim_step(true, true, 0, -200);
    check(aim_step(true, false, 0, 0).height == 1 && aim_step(true, true, 0, 0).height == 1, "a shot leaves it where it points");
    aim_step(true, true, 0, 200);
    check(aim_step(true, true, 0, -100).height == 0 && aim_step(true, true, 0, -100).height == 1, "pushed away far enough, the weapon points high");
    check(aim_step(true, true, 0, 30).height == 1 && aim_step(true, true, 0, -20).height == 1, "a shaking hand does not lower it");
    check(aim_step(true, true, 0, 150).height == 0 && aim_step(true, true, 0, 0).height == 0, "back again it is level");
    aim_step(true, true, 0, 5000);
    check(aim_step(true, true, 0, 0).height == -1 && aim_step(true, true, 0, -170).height == 0, "a wild pull does not take long to undo");
    aim_step(true, true, 0, 300);
    Aim after = aim_step(false, false, 400, 0);
    check(after.turn == 0 && after.height == 0, "nothing moves once the weapon is down");
    aim_step(true, true, 0, 0);
    check(aim_step(true, true, 0, 0).height == 0, "and it is level when it comes up again");
    controls.mouse_upside_down = true;
    aim_step(true, true, 0, -200);
    check(aim_step(true, true, 0, 0).height == -1, "upside down, pushing it away points low");
    controls_reset();
    aim_step(false, false, 0, 0);
}

static void test_map(void) {
    afresh(MODE_MAP);
    input_wheel(1, 100, 100);
    check(step_with(MODE_MAP).pad.sticks[1] == 0, "the wheel brings the map nearer");
    press(100, 100);
    step(MODE_MAP);
    input_mouse_moved(110, 100, 10, 0);
    InputStep s = step_with(MODE_MAP);
    check(s.pad.sticks[2] == 0 && s.pad.sticks[3] == 0x80, "the map follows the mouse with its button held");
    s = step_with(MODE_MAP);
    check(s.pad.sticks[2] == 0x80, "and stops with it");
    let_go(110, 100);
    step(MODE_MAP);
    input_mouse_moved(120, 100, 10, 0);
    check(step_with(MODE_MAP).pad.sticks[2] == 0x80, "without the button it stays");
}

// ---- Typing ------------------------------------------------------------------------------------------------------------------------------

// The keys of a Japanese keyboard, as the game's own table has them (kbd_han_moji in the online program), from key 0, plain and with Shift
static const char game_plain[] = "\\\\  abcdefghijklmnopqrstuvwxyz1234567890     -^@[ ];: ,./",
                  game_shifted[] = "_|  ABCDEFGHIJKLMNOPQRSTUVWXYZ!\"#$%&'()0     =~`{ }+* <>?";

static char letter_of(TypedKey key) {
    unsigned at = key.key == 135 ? 0 : key.key == 137 ? 1 : key.key;         // as hk_kbd_input_sub does
    return at < sizeof game_plain - 1 ? (key.modifiers & 2 ? game_shifted : game_plain)[at] : 0;
}

static void test_typing(void) {
    const Source z_on_american = source_named("Z");
    bool all = true;
    typing_forget();
    typing_next();
    for (char c = '!'; c <= '~'; c++) {
        all &= typing_key(z_on_american, (uint32_t)c, false, false) && letter_of(typing_next()) == c;
        typing_next();
    }
    check(all, "every letter and sign comes out as it was typed, whichever key made it");
    typing_key(source_named("Q"), 'a', false, false);           // a French keyboard
    typing_key(source_named("Q"), 'a', false, false);
    typing_key(source_named("S"), 's', false, false);
    check(letter_of(typing_next()) == 'a' && typing_next().key == 0 && letter_of(typing_next()) == 'a' && letter_of(typing_next()) == 's' &&
              typing_next().key == 0, "a letter typed twice has a pause between, others follow at once");
    check(!typing_key(source_named("A"), 0xE9, false, false) && !typing_key(source_named("V"), 'v', false, true), "e with an accent and Ctrl with V are left out");
    typing_key(source_named("Enter"), '\r', false, false);
    typing_key(source_named("Backspace"), '\b', false, true);
    TypedKey enter = typing_next(), back = typing_next();
    check(enter.key == 40 && back.key == 42 && back.modifiers == 1, "keys that write nothing go through as they are");
    typing_key(source_named("X"), 'x', false, false);
    typing_forget();
    check(typing_next().key == 0, "what waited is forgotten when the keyboard closes");
    afresh(MODE_TYPING);
    tap("E");
    tap("Escape");
    check(step(MODE_TYPING) == 0 && step(MODE_TYPING) == 0, "while typing, letters press no buttons");
}

// ---- The player's own keys ---------------------------------------------------------------------------------------------------------------

static int said;
static void count_line(const char *line) {
    (void)line;
    said++;
}

static bool read_text(const char *path, const char *text) {
    FILE *file = fopen(path, "wb");
    fputs(text, file);
    fclose(file);
    said = 0;
    return controls_read(path, count_line);
}

static bool same(const char *action, const char *first, const char *second) {
    const Source *sources = controls.sources[action_named(action)];
    return sources[0] == source_named(first) && sources[1] == source_named(second);
}

static bool file_is(const char *path, const char *text) {
    char found[2048];
    FILE *file = fopen(path, "rb");
    size_t size = file ? fread(found, 1, sizeof found, file) : 0;
    if (file)
        fclose(file);
    return size == strlen(text) && memcmp(found, text, size) == 0;
}

static void test_kinder_file(const char *path) {
    read_text(path, "run = Left Shift, Mouse Back, # with the thumb\nRELOAD = T\nMap.Switch = off\nspeak = B, Bee, V\n");
    check(same("run", "Left Shift", "Mouse Back") && same("reload", "T", "") && same("speak", "B", "V") && said == 2,
          "a remark behind the keys, a comma at the end, capitals; a wrong name costs only itself");
    read_text(path, "# mine\nrun = Lft Shift\nreload = 1, 2, 3, 4, 5\nmap = N\n");
    check(said == 2 && same("reload", "1", "2") && same("map", "N", "") && same("run", "Left Shift", ""), "a fifth key costs only itself");
    static const char marked[] = "# mine\n#! \"Lft Shift\" is not the name of a key; docs/CONTROLS.md has the names\nrun = Lft Shift\n"
                                 "#! \"5\" is one key too many: 4 can be given\nreload = 1, 2, 3, 4, 5\nmap = N\n";
    check(file_is(path, marked), "the file itself says what is wrong, above the line, and nothing else in it changes");
    controls_read(path, count_line);
    check(file_is(path, marked), "once, however often it is read");
    read_text(path, "#! \"Lft Shift\" is not the name of a key; docs/CONTROLS.md has the names\nrun = Left Shift\n");
    check(said == 0 && file_is(path, "run = Left Shift\n"), "and no more when the line is right");

    read_text(path, "reload = F9\nmap = N\nReload = F8\n");
    check(said == 1 && same("reload", "F8", "") && file_is(path, "#! \"reload\" comes again further down, and the last one counts\nreload = F9\nmap = N\nReload = F8\n"),
          "of two lines for one thing the last counts, and the first says so");
    static const char plain[] = "run = U\r\nmap = N\r\n";
    for (int high = 0; high <= 1; high++) {
        FILE *file = fopen(path, "wb");
        fwrite(high ? "\xFE\xFF" : "\xFF\xFE", 1, 2, file);
        for (const char *c = plain; *c; c++)
            fwrite((char[2]){high ? '\0' : *c, high ? *c : '\0'}, 1, 2, file);
        fclose(file);
        said = 0;
        check(controls_read(path, count_line) && said == 0 && same("run", "U", "") && same("map", "N", ""), "a file with two bytes a letter is read");
    }
}

static void test_file(void) {
    char path[] = "/tmp/controls-test-XXXXXX", old[64];
    close(mkstemp(path));
    snprintf(old, sizeof old, "%s.old", path);
    controls_reset();
    controls_set(action_named("run"), 1, source_named("Mouse Back"));
    controls_set(action_named("full_screen"), 0, NO_SOURCE);
    controls.switched[action_named("ready")] = true;
    controls.mouse_speed = 140;
    controls.mouse_upside_down = controls.right_button_chooses = true;
    controls.start_pauses = false;
    Controls before = controls;
    check(controls_write(path), "the file is written");
    controls_reset();
    said = 0;
    check(controls_read(path, count_line) && said == 0, "and read again");
    // A gap closes up: only the order of the keys counts
    before.sources[action_named("full_screen")][0] = before.sources[action_named("full_screen")][1];
    before.sources[action_named("full_screen")][1] = NO_SOURCE;
    check(memcmp(&before, &controls, sizeof before) == 0, "with everything as it was");

    read_text(path, "\xEF\xBB\xBFrun = left shift , MOUSE BACK\r\nmap =\r\n");
    check(said == 0 && same("run", "Left Shift", "Mouse Back") && same("map", "", ""), "capitals, spaces, Windows line ends, an empty line of keys");
    read_text(path, "run = Lft Shift\nfly = W\nmouse_speed = fast\nmouse_speed = 5\nreload = T\nspeak.switch = on\n\x01\x02\xFF\nrun.switch");
    check(said == 8 && same("run", "Left Shift", "") && same("reload", "T", "") && controls.mouse_speed == 100,
          "what cannot be read is said and left as at first; the rest counts");
    check(controls_write(path) && access(old, F_OK) == 0, "a damaged file is kept beside the new one");
    test_kinder_file(path);
    test_aim_settings(path);
    char *much = malloc(5001);
    memset(much, 'x', 5000);
    much[5000] = '\0';
    read_text(path, much);
    check(said == 1, "one endless line is one line");
    free(much);
    read_text(path, "action = R\n");
    check(same("reload", "", ""), "an older file: a new action does not take a key the player gave to another");
    check(!controls_read("/nowhere/controls.txt", count_line) && same("run", "Left Shift", ""), "without a file: the first keys");
    check(!controls_write("/nowhere/controls.txt"), "a place that cannot be written is said");
    unlink(path);
    unlink(old);

    bool all_known = true;
    for (int i = 0; i < ACTION_COUNT; i++) {
        controls_reset_action(i);
        if (actions[i].special == CLOSES)
            all_known &= action_named(actions[i].sources) >= 0;
        else for (const char *c = actions[i].sources; c; c = strchr(c + 1, ','))
            all_known &= controls.sources[i][0] != NO_SOURCE;
    }
    check(all_known, "every action's first keys have names that are known");
    controls_reset();
    bool alone = true;
    for (int i = 0; i < ACTION_COUNT; i++)
        for (int k = 0; k < SOURCES_EACH; k++)
            alone &= controls_other_action(i, controls.sources[i][k]) < 0;
    check(alone, "no key does two things at first");
}

static void test_prompts(void) {
    afresh(MODE_MENU);
    tap("Down");
    check(input_prompt(PAD_CIRCLE, NO_STICK, MODE_MENU) == source_named("Enter") && input_prompt(PAD_CROSS, NO_STICK, MODE_MENU) == source_named("Escape"),
          "after a key, prompts show keys");
    check(input_prompt(PAD_R1, NO_STICK, MODE_PAGES) == source_named("E") && input_prompt(PAD_R1, NO_STICK, MODE_PLAY) == MOUSE_RIGHT &&
              input_prompt(0, RIGHT_UP, MODE_PLAY) == source_named("1") && input_prompt(PAD_R3, NO_STICK, MODE_PLAY) == NO_SOURCE,
          "the ones for the screen that is up");
    input_button(FIRST_CONTROLLER, source_named("Pad Up"), true);
    check(input_prompt(PAD_CIRCLE, NO_STICK, MODE_MENU) == source_named("Pad A") && input_prompt(PAD_CIRCLE, NO_STICK, MODE_PLAY) == source_named("Pad A"),
          "after a controller's button, the controller's");
    controls_set(action_named("menu_choose"), 0, source_named("K"));
    tap("Down");
    check(input_prompt(PAD_CIRCLE, NO_STICK, MODE_MENU) == source_named("K"), "and the player's own keys");
}

static void test_own_keys(void) {
    afresh(MODE_PLAY);
    controls_set(action_named("reload"), 0, source_named("E"));
    check(controls_other_action(action_named("reload"), source_named("E")) == action_named("action"), "a key that has work already is told");
    key("E", true);
    check(step(MODE_PLAY) == (PAD_L1 | PAD_CIRCLE), "two actions on one key both happen");
    key("E", false);
    step(MODE_PLAY);
    input_catch_next();
    tap("K");
    check(input_caught() == source_named("K") && step(MODE_PLAY) == 0, "a key is caught for a new binding, and does nothing else");
    input_catch_next();
    input_wheel(-1, 0, 0);
    check(input_caught() == WHEEL_DOWN, "so is the wheel");
}

int main(void) {
    test_taps();
    test_order_in_menus();
    test_modes();
    test_screens();
    test_sticks();
    test_leaving();
    test_controllers();
    test_waiting();
    test_full_screen();
    test_pointer();
    test_presses_of_a_click();
    test_double_click();
    test_hidden_pointer();
    test_drag();
    test_lifting();
    test_wheel();
    test_quick_presses();
    test_sticks_in_menus();
    test_any_key();
    test_moving_menu();
    test_changed_keys();
    test_woken_pointer();
    test_brushed_answer();
    test_map_in_original_mode();
    test_play_goes_on();
    test_switch_for_controller();
    test_walking();
    test_quick_turn();
    test_own_camera();
    test_controller_keys();
    test_early_presses();
    test_early_loading();
    test_struggle();
    test_wheel_as_key();
    test_quick_keys();
    test_acceleration();
    test_items();
    test_original();
    test_aiming();
    test_aim_sums();
    test_map();
    test_typing();
    test_file();
    test_prompts();
    test_own_keys();
    printf("  input: %d checks, %d failed\n", passed, failed);
    return failed != 0;
}
