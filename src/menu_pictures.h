// The menus' pictures shown a step sooner. The PS2 draws each picture while the game makes the next one: a picture made in one step is
// sent to be drawn at the end of the next, and is on the screen a step after that, two steps (67 ms) from the pointer or the button
// that changed it. In the menus that is most of the wait between moving the mouse and seeing the highlight move. This machine draws a
// menu's picture long before its step is over, so there each picture is sent as soon as it is made and shown at the step's own end,
// one step (33 ms) sooner.
//
// The game's steps are not touched: it still waits for the same vertical blanks, 30 steps a second, and only the order of two things
// at a step's end changes (the picture sent, then the wait for the screen to swap pictures; the PS2 has them the other way round).
//
// Only outside a scenario. A scenario's scene names the buffer to draw parts of itself in (its shadows and what follows them) by
// which one is on the screen while the picture is made, counting on the PS2's order: sent sooner, those parts land in the wrong
// buffer (seen: the sky and the trees gone every other picture as File 2's status screen closed). So the status screen, the map and
// the pause keep the PS2's order, as play and a Classic (PS2) scenario do. The frame's order is in docs/research/sixty-fps.md; both
// games: each one's layout is in src/file1.cpp and src/file2.cpp.
#pragma once

#include "ps2/recomp.h"

#include <cstdint>

namespace MenuPictures
{
struct Layout
{
    // The game's own pieces, as recompiled: the picture made is sent to be drawn; the sound's work of the wait for the swap (taking
    // 1); the wait for a vertical blank (taking 0), and the one that lets a movie work meanwhile
    Ps2Function send, soundStep, waitBlank, waitBlankInMovie;
    uint32_t vblanksSinceFrame; // u32: the vertical blanks counted since the frame's end
    uint32_t flipInterval;      // u32 x2: the blanks a picture is held for, less one: now, and from the next swap on
    uint32_t movieOn;           // u32: not 0 while a movie streams from the disc
};

void Use(const Layout& layout);

// The frame's end's wait for the swap, and its sending of the picture made (`original` as recompiled)
void WaitFlip(Ps2Cpu* c, Ps2Function original);
void Send(Ps2Cpu* c, Ps2Function original);
}
