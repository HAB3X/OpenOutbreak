// Plays a list of events, as a player would make them: keys, the mouse, controllers, the window. Every event goes in where SDL's own do,
// so everything after that is what a player has. For tests; docs/TESTING_INPUT.md has the words it knows; "places"
// is one more, for our own tests: it lists what the mouse could point at.
#pragma once

#include <stdbool.h>

#include "../input/aim.h"
#include "../input/mode.h"
#include "../input/pad.h"

void events_file_open(const char *file, const char *pictures);
bool events_file_plays(void);                 // not at its end yet
// At each refresh, before the window's events are taken. Without a list this and the next two do nothing.
void events_file_at_refresh(void);
// Each time the game reads its controller. `mode` may be changed: "pretend play" tries the keys of play without a scenario.
void events_file_mode(InputMode *mode);
void events_file_closes(void);                // the player closed the program
void events_file_sees(PadInput pad, Aim aim);
bool events_file_pretends(void);
