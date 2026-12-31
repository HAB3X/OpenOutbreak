// Turns what the window reports into what the game reads. Events are kept in their order; the game takes them a step at a time, 30 a
// second. Nothing is lost between two steps: a key that went down and up again is shown as down for one step.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "actions.h"
#include "pad.h"
#include "pointer.h"
#include "sources.h"

enum { KEYBOARD_AND_MOUSE, FIRST_CONTROLLER, MOST_DEVICES = 9 };

// ---- Events, as they come -------------------------------------------------------------------------------------------------------

// The time, in screen refreshes, 60 a second. Presses that waited while the game did not listen, as when it loads, are dropped.
void input_clock(uint32_t refreshes);
void input_button(int device, Source source, bool down);
void input_axis(int device, Source source, float amount);               // half an axis or a trigger, 0 to 1
void input_mouse_button(Source button, bool down, float x, float y);    // places are in the game's picture, 640 by 448
void input_mouse_moved(float x, float y, float across, float down);     // `across`, `down`: the motion, in the screen's own dots
void input_wheel(float lines, float x, float y);                        // more than 0: away from the player
void input_device_gone(int device);                                     // everything on it is let go
void input_window_left(void);                                           // everything is let go, and what still waits is forgotten
void input_window_back(void);

// ---- What the game takes -----------------------------------------------------------------------------------------------------------

typedef struct InputStep {
    PadInput pad;
    float aim_across, aim_down;              // the mouse's motion since the last step, in the screen's dots; only in play
    uint16_t keys;                           // which of the buttons come from the keyboard or the mouse
    bool attacks;                // the attack key is held; with the weapon ready the buttons have it already
    int zoom;                                // notches the camera goes away from the character; less than 0 nearer
    int weapon_turn, pocket;                 // the weapon that many further on is wanted; the thing in this pocket, 1 to 4, or 0
    bool change_camera;                      // its key went down
    bool quick_turn;                         // its key went down
    float look_across, look_down;            // a controller's right stick, -1 to 1, while it turns the camera
    int grows;                               // the key for larger went down, or, less than 0, the one for smaller
    bool partner_orders;                     // its key is held
    bool show_allies;                        // its key is held
    bool fast_forward;                       // its key is held
    bool talks;                              // the key for VOICE CHAT is held
    int key_presses;                         // how many keys and mouse buttons that do something in play went down in this step
    bool full_screen, close_program, screenshot, cheats; // the key for it was pressed
} InputStep;

// In menus the mouse points at what pointer.h was told of. `original`: as on the disc, without a pointer, and with the controller's
// buttons in their old places.
InputStep input_take_step(InputMode mode, bool original);

// While the player turns the camera, a controller's right stick does so in play, and the direction buttons call out what this stick calls otherwise.
// With L2 held, for calling a partner by name, the stick is the game's.
void input_view_turns(bool turns);

// ---- For the window and a settings screen ------------------------------------------------------------------------------------------

bool input_pointer_shows(void);              // the mouse was used last, and there is something to point at
int input_last_device(void);                 // the one used last
// What a prompt should show where the game shows a button of the PS2: the first key of the player's own for it on this kind of screen, or
// the controller's button when a controller was used last. `button` is one PAD_ bit, or 0 with a stick's way. NO_SOURCE: nothing does it.
Source input_prompt(uint16_t button, StickWay stick, InputMode mode);
// The controller's own action that has this button of the PS2, or this way of a stick, in play; -1: none.
int input_controller_action(uint16_t button, StickWay stick);
// The next thing pressed is caught for a new binding and does nothing else. NO_SOURCE until then.
void input_catch_next(void);
void input_catch_nothing(void);              // no longer
Source input_caught(void);
// While these are taken, the digits of the keyboard and its key for rubbing out do nothing else.
enum { NO_DIGIT = -1, RUBBED_OUT = 10 };
void input_take_digits(bool take);
int32_t input_next_digit(void);
