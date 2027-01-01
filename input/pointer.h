// The mouse in the game's own menus. At each step the game's side says what is on the screen: places, and what each stands for. The
// pointer over a place puts the menu's own cursor there. A click counts when the button comes up over the place it went down on: it marks
// that place and presses the button that chooses, in the same step, so the game can never act on another row than the one that is lit.
//
// Places are in the picture the game draws in, 640 across and 448 down.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "../port/menus/pointer.h"      // the menu's states and the kinds of place, shared with the game's side

typedef struct PointerPlace {
    int32_t item;                       // the game side's own number for it
    int32_t x, y, width, height;
    int32_t kind;                       // POINT_ numbers
    int32_t click;                      // PAD_ bits that a click presses, POINT_GOES_BACK or POINT_STICK, and
    int32_t times;                      // how often, one after another
    uint16_t wheel_up, wheel_down;      // PAD_ bits; 0: what the whole menu does
    bool outline;                       // only the dots that its picture fills count
    bool lifts;                         // what lies there can be picked up with the button down and dropped somewhere else
    int32_t grip, grip_length;          // POINT_SCROLL: where the bar's grip begins, down the picture, and its length
} PointerPlace;

// The game's side
typedef struct PointerGame {
    void (*mark)(int32_t item);                          // puts the menu's cursor there, with its sound if it moved
    void (*drag)(int32_t item, int32_t part);            // a slider or a bar is at this part of its way, 0 to 1000
    void (*scroll)(int32_t lines);                       // a long list moves on, or back when less than 0
    uint16_t (*back)(void);                              // readies the menu for going back; the PAD_ bits that do it
    void (*drop)(int32_t item, int32_t x, int32_t y);    // the thing of this place was let go of there
    bool (*is_solid)(int32_t item, int32_t x, int32_t y);    // for a place with an outline
} PointerGame;

// ---- What the game's side says, once a step -------------------------------------------------------------------------------------

void pointer_begin(const PointerGame *game, uint32_t now);                                 // `now` counts game steps
void pointer_menu(int32_t name, MenuState state, uint16_t wheel_up, uint16_t wheel_down, uint16_t click_elsewhere);
void pointer_scrolls(void);                              // the wheel moves its list, not its cursor
void pointer_question(bool changes_much, int32_t marked);                // see point_question in port/menus/pointer.h
void pointer_place(const PointerPlace *place);           // the first that holds the pointer counts
// For tests: the places of the menu that is up, one after another; null after the last.
const PointerPlace *pointer_place_at(int i);

// ---- What the mouse does; x and y may lie outside the picture ---------------------------------------------------------------------

MenuState pointer_state(void);
bool pointer_asks(void);                                 // whether pointer_question was said
uint16_t pointer_back(void);                             // for the keys that go back
int32_t pointer_menu_name(void);                         // 0 for none
void pointer_went(float x, float y);                     // the mouse really moved, and
const PointerPlace *pointer_over(void);                  // the place a click would take now; null for none
bool pointer_crossed(int32_t x, int32_t y, int32_t width, int32_t height);     // whether it lies on the place with this box, or went over it in this step
void pointer_moved(float x, float y);                    // what it now does there: once a step is enough
void pointer_rests(float x, float y);                    // marks what lies under it, though it did not move
void pointer_pressed(float x, float y);                  // the left button goes down
void pointer_let_go(float x, float y);                   // and comes up
void pointer_wheel(int notches, float x, float y);       // more than 0: away from the player

// A thing that was picked up from its place, and where the pointer has it now. It is put back by itself when its menu goes or takes no more
// input, and by pointer_put_back.
bool pointer_lifted(int32_t *item, float *x, float *y);
void pointer_put_back(void);

// True while an earlier click still has buttons to press: the next click waits.
bool pointer_is_busy(void);
int pointer_take_rest(void);                              // the presses that a click still owes; whoever asks carries them out at once
// The buttons for this step. Call it once a step, after the mouse's events.
uint16_t pointer_buttons(void);
// The stick's way (input/actions.h) that is held by a click on an arrow; 0 for none.
int pointer_stick(void);
// A click has only brought the pointer or the window back: until the mouse moves, no click answers a question that changes much.
void pointer_woken(float x, float y);
void pointer_forget(void);                               // the window was left, or the menu mode ended
