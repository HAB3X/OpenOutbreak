// The scripted player: a text file of buttons and moments that plays the game by itself, for tests. The same reader drives the port
// and, in tests/original/, the original game, so both are given the same presses. tests/scripts/README.md has the words it knows.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// What the script needs from the program it plays in.
typedef struct ScriptHost {
    uint32_t (*read)(uint32_t address);              // 4 bytes of the game's memory
    void (*write)(uint32_t address, uint32_t value);
    void (*picture)(const char *name);               // keep the picture of the step just finished: what the script waited for is in it
    void (*memory)(const char *name);                // write all of the game's memory to a file of this name
    void (*branch)(const char *script);       // go on with another script, in a copy of the program; null: cannot
    void (*say)(const char *text);                   // a line for the log
    void (*wrong)(const char *text);                 // the script cannot be read: does not come back
    void (*finished)(void);                          // after its last line
    bool (*setting)(const char *name, const char *value);    // how the picture is drawn from here on; null: the program has no settings
    void (*look)(float right, float down);                          // or null; degrees: the player's own camera
    void (*film)(const char *name, uint32_t rate);          // every picture from here on that a screen of this rate would show; null: none
    bool (*meet)(const char *name);          // says that this script is here, and whether those of the match's other players are too; null: no match
    void (*stall)(void);                     // from here on the step does not end; null: cannot
    void (*stray)(void);                     // has the game use memory that is not there; null: cannot
} ScriptHost;

void script_open(const char *file, const ScriptHost *host);
// What a controller sends: the buttons that are down, PAD_ numbers of window.h, and its sticks as in PadInput there.
typedef struct ScriptPad {
    uint16_t buttons;
    uint8_t sticks[4];
} ScriptPad;
// Each time the game reads its controller, which it does once a step at the same place: so two programs that are in the same state get
// the same presses. Answers what is held down.
ScriptPad script_at_pad_read(void);
// Whether the script leaves movies out of the picture ("hide-movie").
bool script_hides_movie(void);

#ifdef __cplusplus
}
#endif
