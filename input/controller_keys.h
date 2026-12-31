// A controller's buttons for what a player does. Most of it the game knows by a button of the PS2, and that button is on one of the controller's: `button`
// is the PS2's for it, by the TYPE that is chosen, or 0. What only a keyboard had, such as the next weapon, takes a button of its own.
#pragma once

#include "actions.h"
#include "sources.h"

Source controller_key_of(int action, uint16_t button);                     // NO_SOURCE: none
// Gives it another one. Who had that one before gets the old one. Answers that action, or -1.
int controller_key_set(int action, uint16_t button, Source source);
