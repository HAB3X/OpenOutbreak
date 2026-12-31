// The controller in a script's hands: buttons, the left stick, walking to a place, and presses by chance.
#pragma once

#include "script.h"

void script_pad_hold(uint16_t buttons);                         // held from now on, whatever else is pressed
void script_pad_press(uint16_t buttons);                        // these and the rest until script_pad_let_go
void script_pad_stick(float across, float down);                // -1 to 1
void script_pad_walk_to(float x, float z, float near);          // steers our character there; see script_pad_has_arrived
bool script_pad_has_arrived(void);
void script_pad_by_chance(uint32_t seed);                       // presses made up from the seed
void script_pad_let_go(void);

// What is held down in this step. The host gives the character's place and the camera, for walking.
ScriptPad script_pad_now(const ScriptHost *host, uint32_t step);

ScriptPad script_pad_only(uint16_t buttons, float across, float down);      // this for one step, without a change to the rest
uint32_t script_pad_character(const ScriptHost *host);                      // where our character's record is in the game's memory
