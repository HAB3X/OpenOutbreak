// The costume picker on the character select (both games). The select already keeps each character's costumes (the save's costume bits,
// one bit for Type B and one for Type C, and Type A always) and lets the pad's up and down step through the unlocked ones, drawing the
// chosen one's name under the highlighted figure. This lists them all there, in a box built from the game's own solid rectangles and
// font, and takes the pointer too: hovering a row chooses it, a click confirms the character in that costume, the wheel steps. It
// reads and writes the select's own choice (the title work's byte at `choice`), the one the game's up and down write and the one it
// copies into the setup block when the character is confirmed, so what the game does with it (offline, or telling a host and other
// players in a room) is exactly what it does for a costume chosen with the pad.
#pragma once

#include "pointer.h"

#include "ps2/recomp.h"

#include <cstdint>

namespace Costumes
{
// Where one game keeps what the picker reads. Both are work areas of the character select's tick (title work `w` in its first
// argument, select work `s` in its second)
struct Layout
{
    // In `s`: the step (1 while a character is being chosen), a 32-bit flag for each character's three costumes (A, B, C: set when
    // that one is unlocked), and how many of the three each character has
    uint32_t step, costumes, costumeCount;
    // In `w`: the highlighted character (0 to 7; 8 the extra characters) and the chosen costume among the unlocked ones (0 the first)
    uint32_t character, choice;
    // The game's sound function taking an event number (2 a move), as the select plays it for its up and down
    uint32_t sound;
};

// The picker's row in the PC settings (Gameplay), before the game starts
void AddSettings();
void Use(const Layout& layout);

// The select's tick (a0 `w`, a1 `s`), as recompiled in `original`: the game's own, then the picker drawn over its costume label
void Step(Ps2Cpu* c, Ps2Function original);

// The pointer's targets for the picker's rows, when it is up (the select's finder puts them first)
void Targets(Pointer::Screen& screen);
}
