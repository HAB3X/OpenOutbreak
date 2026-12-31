// A source is one thing a player can press, turn or push: a key, a mouse button, the wheel one way, a controller's button, trigger or
// stick one way. Keys count by their place on the keyboard, so the layout stays under the same fingers in every country.
#pragma once

#include <stdint.h>

typedef uint16_t Source;
enum {
    NO_SOURCE = 0,
    // 1 to 511: keys, by the numbers of the USB standard, which SDL's scancodes follow
    KEY_COUNT = 0x200,
    WITH_ALT = 0x200,                 // added to a key: that key pressed while Alt is held
    WITH_COMMAND = 0x400,             // the same for the Mac's Command, or Windows' own key
    MOUSE_LEFT = 0x600, MOUSE_RIGHT, MOUSE_MIDDLE, MOUSE_BACK, MOUSE_FORWARD, WHEEL_UP, WHEEL_DOWN,
    PAD_SOURCES = 0x610,              // a controller's buttons, in SDL's order
    PAD_AXES = 0x630,                 // two for each axis, in SDL's order: towards the lower end, then towards the higher
    SOURCE_COUNT = 0x640,
};

// The name in the settings file: "W", "Left Shift", "Mouse Right", "Pad A". Null for a source that has none.
const char *source_name(Source source, char *room, unsigned size);
// Upper and lower case do not matter. NO_SOURCE when nothing has this name.
Source source_named(const char *name);
