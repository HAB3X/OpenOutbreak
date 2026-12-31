#include "actions.h"

#include <string.h>
#include <strings.h>

#include "pad.h"

enum { MENUS = IN_LISTS | IN_MAP | IN_TYPING | IN_PHOTO, ELSEWHERE = ALWAYS & ~MENUS };

// The keys are those of today's PC games. What the game itself does with each button in play, with its first setting for the controller:
// circle acts and, with the weapon ready, attacks; cross runs; square speaks; triangle opens the map; L1 reloads; R1 readies the weapon
// at a target, R2 straight ahead; L2 calls a partner by name; the right stick's four ways are the appeals; SELECT is the pause menu and
// START the status screen. On the map the left stick moves it and the right one changes its size.
const Action actions[ACTION_COUNT] = {
    {"move_forward", "Walk forward", IN_PLAY, 0, LEFT_UP, 0, false, "W, Up"},
    {"move_back", "Walk back", IN_PLAY, 0, LEFT_DOWN, 0, false, "S, Down"},
    {"move_left", "Walk left", IN_PLAY, 0, LEFT_LEFT, 0, false, "A, Left"},
    {"move_right", "Walk right", IN_PLAY, 0, LEFT_RIGHT, 0, false, "D, Right"},
    {"run", "Run", IN_PLAY, PAD_CROSS, 0, 0, true, "Left Shift"},
    {"walk", "Walk for as long as it is held, though running is switched on", IN_PLAY, 0, 0, WALKS, false, "Left Ctrl"},
    {"change_camera", "Next camera: original, third person, first person", IN_PLAY, 0, 0, CHANGE_CAMERA, false, "V"},
    {"quick_turn", "Turn right round", IN_PLAY, 0, 0, QUICK_TURN, false, "X"},
    {"action", "Act, check, pick up", IN_PLAY, PAD_CIRCLE, 0, 0, false, "E, Enter, Keypad Enter"},
    {"ready", "Ready the weapon and aim", IN_PLAY, PAD_R1, 0, 0, true, "Mouse Right"},
    {"attack", "Attack, fire", IN_PLAY, PAD_CIRCLE, 0, WITH_WEAPON, false, "Mouse Left"},
    {"ready_ahead", "Ready the weapon straight ahead, at no target", IN_PLAY, PAD_R2, 0, 0, true, "Q"},
    {"reload", "Reload", IN_PLAY, PAD_L1, 0, 0, false, "R"},
    {"speak", "Speak (ad-lib)", IN_PLAY, PAD_SQUARE, 0, 0, false, "Space"},
    {"call_go", "Appeal: go", IN_PLAY, 0, RIGHT_UP, 0, false, "1"},
    {"call_come", "Appeal: this way", IN_PLAY, 0, RIGHT_DOWN, 0, false, "2"},
    {"call_help", "Appeal: help me", IN_PLAY, 0, RIGHT_LEFT, 0, false, "3"},
    {"call_thanks", "Appeal: thanks, sorry", IN_PLAY, 0, RIGHT_RIGHT, 0, false, "4"},
    {"call_partner", "Call a partner by name (held, with an appeal)", IN_PLAY, PAD_L2, 0, 0, true, "F"},
    {"call_partner_1", "Call the first partner", IN_PLAY, PAD_L2, RIGHT_LEFT, 0, false, "F1"},
    {"call_partner_2", "Call the second partner", IN_PLAY, PAD_L2, RIGHT_UP, 0, false, "F2"},
    {"call_partner_3", "Call the third partner", IN_PLAY, PAD_L2, RIGHT_RIGHT, 0, false, "F3"},
    {"partner_orders", "Order the partners (held), with Partner AI set to Smart", IN_PLAY, 0, 0, PARTNER_ORDERS, false, "T"},
    {"show_allies", "Show how the allies are (held)", IN_PLAY, 0, 0, SHOW_ALLIES, true, "C"},
    {"weapon_before", "Weapon before", IN_PLAY, 0, 0, WEAPON_BEFORE, false, "Wheel Up"},
    {"weapon_next", "Next weapon", IN_PLAY, 0, 0, WEAPON_NEXT, false, "Wheel Down, Z"},
    {"camera_nearer", "Third person: camera nearer", IN_PLAY, 0, 0, CAMERA_NEARER, false, "Wheel Up"},
    {"camera_farther", "Third person: camera farther", IN_PLAY, 0, 0, CAMERA_FARTHER, false, "Wheel Down"},
    {"pocket_1", "Use or equip what is in pocket 1", IN_PLAY, 0, 0, USES_POCKET, false, "5"},
    {"pocket_2", "Use or equip what is in pocket 2", IN_PLAY, 0, 0, USES_POCKET, false, "6"},
    {"pocket_3", "Use or equip what is in pocket 3", IN_PLAY, 0, 0, USES_POCKET, false, "7"},
    {"pocket_4", "Use or equip what is in pocket 4", IN_PLAY, 0, 0, USES_POCKET, false, "8"},
    {"fast_forward", "Fast forward, when OPTIONS allows it", IN_PLAY, 0, 0, FAST_FORWARD, false, "G"},
    {"inventory", "Inventory", IN_PLAY, PAD_START, 0, 0, false, "Tab"},
    {"cheats", "Cheats, when Custom has them on", IN_PLAY, 0, 0, CHEATS_PAGE, false, "Grave"},
    {"map", "Map", IN_PLAY, PAD_TRIANGLE, 0, 0, false, "M"},
    {"pause", "Pause menu", IN_PLAY, PAD_SELECT, 0, 0, false, "Escape"},

    {"menu_up", "Up", IN_LISTS, PAD_UP, 0, 0, false, "Up, W"},
    {"menu_down", "Down", IN_LISTS, PAD_DOWN, 0, 0, false, "Down, S"},
    {"menu_left", "Left, less", IN_LISTS, PAD_LEFT, 0, 0, false, "Left, A"},
    {"menu_right", "Right, more", IN_LISTS, PAD_RIGHT, 0, 0, false, "Right, D"},
    {"menu_choose", "Choose", IN_LISTS | IN_MAP, PAD_CIRCLE, 0, 0, false, "Enter, Space, E, Keypad Enter"},
    {"menu_back", "Back", IN_LISTS | IN_MAP | IN_PHOTO, 0, 0, GO_BACK, false, "Escape, Backspace"},
    {"page_before", "Page before", IN_PAGES | IN_STATUS | IN_MAP, PAD_L1, 0, TURN_PAGE, false, "Q, Page Up"},
    {"page_after", "Page after", IN_PAGES | IN_STATUS | IN_MAP, PAD_R1, 0, TURN_PAGE, false, "E, Page Down"},
    {"menu_list", "Show or close the list of things done", IN_MENU | IN_PAGES, PAD_TRIANGLE, 0, 0, false, "Tab"},
    {"menu_defaults", "Put this page back as it was at first", IN_MENU | IN_PAGES, PAD_SELECT, 0, 0, false, "R"},
    {"arrange_larger", "Arrange: larger", IN_MENU, 0, 0, LARGER, false, "Equals, Keypad Plus"},
    {"arrange_smaller", "Arrange: smaller", IN_MENU, 0, 0, SMALLER, false, "Minus, Keypad Minus"},
    {"page_remove", "Take what is lit off the list", IN_PAGES, PAD_SQUARE, 0, 0, false, "Delete"},
    {"page_begin", "Custom: start with these rules", IN_PAGES, PAD_START, 0, 0, false, "F5"},
    {"daily", "Daily Challenge, where a scenario is chosen", IN_MENU, PAD_SQUARE, 0, 0, false, "C"},
    {"item_hand_over", "Offer the item to a partner", IN_STATUS, PAD_SQUARE, 0, 0, false, "F"},
    {"inventory_close", "Close the inventory", IN_STATUS | IN_ITEM, PAD_START, 0, CLOSES, false, "inventory"},
    {"map_up", "Map: up", IN_MAP, 0, LEFT_UP, 0, false, "W, Up"},
    {"map_down", "Map: down", IN_MAP, 0, LEFT_DOWN, 0, false, "S, Down"},
    {"map_left", "Map: left", IN_MAP, 0, LEFT_LEFT, 0, false, "A, Left"},
    {"map_right", "Map: right", IN_MAP, 0, LEFT_RIGHT, 0, false, "D, Right"},
    {"map_nearer", "Map: nearer", IN_MAP, 0, RIGHT_UP, 0, false, "Wheel Up, Equals, Keypad Plus"},
    {"map_farther", "Map: farther", IN_MAP, 0, RIGHT_DOWN, 0, false, "Wheel Down, Minus, Keypad Minus"},
    {"map_close", "Close the map", IN_MAP, PAD_CROSS, 0, CLOSES, false, "map"},
    {"pause_close", "Close the pause menu", IN_PAUSE, PAD_SELECT, 0, CLOSES, false, "pause"},

    {"photo_forward", "Photo Mode: forward", IN_PHOTO, 0, LEFT_UP, 0, false, "W"},
    {"photo_back", "Photo Mode: back", IN_PHOTO, 0, LEFT_DOWN, 0, false, "S"},
    {"photo_left", "Photo Mode: left", IN_PHOTO, 0, LEFT_LEFT, 0, false, "A"},
    {"photo_right", "Photo Mode: right", IN_PHOTO, 0, LEFT_RIGHT, 0, false, "D"},
    {"photo_up", "Photo Mode: up", IN_PHOTO, PAD_R1, 0, 0, false, "E, Space"},
    {"photo_down", "Photo Mode: down", IN_PHOTO, PAD_L1, 0, 0, false, "Q, Left Ctrl"},
    {"photo_fast", "Photo Mode: faster", IN_PHOTO, PAD_R2, 0, 0, false, "Left Shift"},
    {"photo_nearer", "Photo Mode: zoom in", IN_PHOTO, PAD_UP, 0, 0, false, "Up, Wheel Up, Equals"},
    {"photo_farther", "Photo Mode: zoom out", IN_PHOTO, PAD_DOWN, 0, 0, false, "Down, Wheel Down, Minus"},
    {"photo_tilt_left", "Photo Mode: tilt left", IN_PHOTO, PAD_LEFT, 0, 0, false, "Left"},
    {"photo_tilt_right", "Photo Mode: tilt right", IN_PHOTO, PAD_RIGHT, 0, 0, false, "Right"},
    {"photo_take", "Photo Mode: take the picture", IN_PHOTO, PAD_CIRCLE, 0, 0, false, "Enter, Mouse Left, Keypad Enter"},
    {"photo_hide", "Photo Mode: hide or show the keys", IN_PHOTO, PAD_TRIANGLE, 0, 0, false, "Tab, H"},
    {"photo_reset", "Photo Mode: back to where it began", IN_PHOTO, PAD_SELECT, 0, 0, false, "R"},

    {"start", "Start", IN_TITLE | IN_SCENE, PAD_START, 0, 0, false, "Enter, Space, Keypad Enter"},
    {"skip", "Skip", IN_SCENE, PAD_START, 0, 0, false, "Escape, Backspace"},

    {"full_screen", "Full screen", ALWAYS, 0, 0, FULL_SCREEN, false, "F11, Alt+Enter"},
    {"screenshot", "Keep a picture of the game", ALWAYS, 0, 0, SCREENSHOT, false, "F12"},
    {"talk", "Voice chat: talk (held)", ALWAYS & ~IN_TYPING, 0, 0, TALK, false, "B, Pad Extra, Pad Touchpad"},
    {"close_program", "Close the program", ALWAYS, 0, 0, CLOSE_PROGRAM, false, "Alt+F4, Command+Q"},

    // A controller is the PS2's own, button for button, but for the lower and the right one: the lower one chooses and acts, the right one goes back
    // and runs, as on every controller today. The Japanese game has these two the other way round: controls.right_button_chooses. In play
    // START and SELECT change places as well: controls.start_pauses. Elsewhere both keep the work the game gives them.
    {"pad_choose", "Controller: choose", MENUS, PAD_CIRCLE, 0, 0, false, "Pad A"},
    {"pad_back", "Controller: back", MENUS, 0, 0, GO_BACK, false, "Pad B"},
    {"pad_begin", "Controller: start, skip", IN_TITLE | IN_SCENE, PAD_START, 0, NEW_WAY, false, "Pad A"},
    {"pad_skip", "Controller: skip", IN_SCENE, PAD_START, 0, NEW_WAY, false, "Pad B"},
    {"pad_cross", "Controller: cross", ELSEWHERE, PAD_CROSS, 0, 0, false, "Pad A"},
    {"pad_circle", "Controller: circle", ELSEWHERE, PAD_CIRCLE, 0, 0, false, "Pad B"},
    {"pad_map_close", "Controller: close the map", IN_MAP, PAD_CROSS, 0, CLOSES, false, "pad_triangle"},
    {"pad_square", "Controller: square", ALWAYS, PAD_SQUARE, 0, 0, false, "Pad X"},
    {"pad_triangle", "Controller: triangle", ALWAYS, PAD_TRIANGLE, 0, 0, false, "Pad Y"},
    {"pad_l1", "Controller: L1", ALWAYS, PAD_L1, 0, 0, false, "Pad Left Shoulder"},
    {"pad_r1", "Controller: R1", ALWAYS, PAD_R1, 0, 0, false, "Pad Right Shoulder"},
    {"pad_l2", "Controller: L2", ALWAYS, PAD_L2, 0, 0, false, "Pad Left Trigger"},
    {"pad_r2", "Controller: R2", ALWAYS, PAD_R2, 0, 0, false, "Pad Right Trigger"},
    {"pad_l3", "Controller: L3", ALWAYS, PAD_L3, 0, 0, false, "Pad Left Stick"},
    {"pad_r3", "Controller: R3", ALWAYS, PAD_R3, 0, 0, false, "Pad Right Stick"},
    {"pad_start", "Controller: START", ALWAYS, PAD_START, 0, 0, false, "Pad Start"},
    {"pad_select", "Controller: SELECT", ALWAYS, PAD_SELECT, 0, 0, false, "Pad Back"},
    {"pad_up", "Controller: up", ALWAYS, PAD_UP, 0, 0, false, "Pad Up"},
    {"pad_down", "Controller: down", ALWAYS, PAD_DOWN, 0, 0, false, "Pad Down"},
    {"pad_left", "Controller: left", ALWAYS, PAD_LEFT, 0, 0, false, "Pad Left"},
    {"pad_right", "Controller: right", ALWAYS, PAD_RIGHT, 0, 0, false, "Pad Right"},
    {"left_stick_up", "Controller: left stick up", ALWAYS, 0, LEFT_UP, 0, false, "Pad Left Stick Up"},
    {"left_stick_down", "Controller: left stick down", ALWAYS, 0, LEFT_DOWN, 0, false, "Pad Left Stick Down"},
    {"left_stick_left", "Controller: left stick left", ALWAYS, 0, LEFT_LEFT, 0, false, "Pad Left Stick Left"},
    {"left_stick_right", "Controller: left stick right", ALWAYS, 0, LEFT_RIGHT, 0, false, "Pad Left Stick Right"},
    {"right_stick_up", "Controller: right stick up", ALWAYS, 0, RIGHT_UP, 0, false, "Pad Right Stick Up"},
    {"right_stick_down", "Controller: right stick down", ALWAYS, 0, RIGHT_DOWN, 0, false, "Pad Right Stick Down"},
    {"right_stick_left", "Controller: right stick left", ALWAYS, 0, RIGHT_LEFT, 0, false, "Pad Right Stick Left"},
    {"right_stick_right", "Controller: right stick right", ALWAYS, 0, RIGHT_RIGHT, 0, false, "Pad Right Stick Right"},
};

bool action_is_controller(int action) { return strncmp(actions[action].label, "Controller: ", 12) == 0; }

int action_named(const char *name) {
    for (int i = 0; i < ACTION_COUNT; i++)
        if (strcasecmp(actions[i].name, name) == 0)
            return i;
    return -1;
}
