// Shadow quality (the Display tab's row): how the drop shadows of the players, partners and enemies are laid over the picture when it is
// drawn at more than the PS2's resolution.
//
// The game draws the shadows' volumes into a buffer of their own, then draws that buffer over the frame as a texture, a texel a pixel
// (Shadow_DrawQueued and the two functions it calls, in the decomp's engine/drawing/ingame.c). Its overlay is half a texel wider than
// the sprite it is drawn on: on the PS2 no pixel reads another texel for it, but at 4x the shadow lands up to two pixels off where
// its volumes were drawn, and the picture's top and left edges get a thin dark line from the buffer's edge texels.
// "Original" draws the overlay as the game's coordinates say. "Sharp" makes it a copy, sample for sample (the runtime's
// hw/hw/hwgs.h, HardwareSetSharpShadows). The Original gate (src/original.h) holds the row at "Original".
#pragma once

namespace ShadowQuality
{
// The row, added once before the game starts
void AddSettings();
// Once a frame, from the game's side: the renderer told the choice as it counts now
void Frame();
}
