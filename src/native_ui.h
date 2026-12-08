// The game's own drawing helpers, called as its own screens call them: a guest function with arguments, a solid rectangle and a line of text in the
// game's font. The native settings screen and the costume picker draw with these, so what they make is the game's own UI and nothing is an overlay.
#pragma once

#include "ps2/recomp.h"

#include <cstdint>
#include <string>

namespace NativeUi
{
// Where one game keeps its drawing helpers (main's code): the render state setter, the alpha blend, the solid rectangle (from a record of
// x0, y0, x1, y1 as s16 and a colour), the active font's setters and the string draw
struct Draw
{
    uint32_t setRenderState, setBlend, solidBox;
    uint32_t fontOrder, fontPalette, fontColour, fontSize, fontCursor, fontShadow, drawString;
};

void Use(const Draw& draw);

// A guest function called as the game would, the registers put back after
void Call(Ps2Cpu* c, uint32_t function, uint32_t a0 = 0, uint32_t a1 = 0, uint32_t a2 = 0);

// A solid rectangle (the picture is 640 x 448; alpha 0x80 is fully there), drawn as the game's fades are; the colour as the font takes
// it (RGBA, 0x80 a channel's own value)
void Box(Ps2Cpu* c, int x0, int y0, int x1, int y1, uint32_t rgba);

// A line of text in the game's font at (x, y), the colour as for Box. The font reads Shift-JIS: the multiplication sign becomes an x, any
// other sign outside ASCII a question mark
void Text(Ps2Cpu* c, int x, int y, uint32_t rgba, const std::string& shown, int size = 0x14);
}
