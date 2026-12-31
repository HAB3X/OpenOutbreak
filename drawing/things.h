// Who is being drawn. The game's functions that draw one thing say so when they start (port/things.txt), so that what is drawn next can be
// known again a step later.
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct Thing {
    uint32_t record;            // the game's record of it, an address; 0 for nobody known
    uint16_t kind;              // which of the functions draws it: one record can be drawn by several
    uint16_t life;              // goes up when the game lets go of the record and uses it for something else
} Thing;

// What was announced last.
Thing thing_now(void);
// Whether this is an effect. An effect may show another mesh in each step and is still the same, and many face the camera.
bool thing_is_effect(Thing thing);
// Whether this is the room itself.
bool thing_is_room(Thing thing);
bool things_are_same(Thing a, Thing b);
