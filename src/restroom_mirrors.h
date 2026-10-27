// J's Bar's restroom mirrors (File 1) while the Modern or the first-person camera drives. The two mirrors over the sinks are no
// mirrors: grimy glass panes (room object 46) in front of a mirrored copy of the room's door end and poster wall built behind
// the wall (objects 14 and 15) for the game's fixed camera of the sinks only; from any other eye the copy showed black glass and
// two posters floating in it. While one of our cameras drives there, the copy is left out of every cut (the artwork's drop,
// modern_camera_game.cpp) and the room is drawn once more mirrored about the glass's plane, clipped to the panes on the screen,
// before each object group's objects, so the walls and the glass drawn after it cover and tint it as they did the copy.
// Characters aren't reflected: the game's own mirror never reflected them either.
//
// Adapted from REO-FirstPerson 2.6.8 and REO-ModernCam by RaccoonRecomp (MIT): their mirror_* and glow_* code, every measure
// kept, on this disc's addresses (restroom_mirrors.cpp says where each was found). The mods drew at a mark the US build put
// inside the room's draw loop; here the loop's call just before each group's objects is overridden (game 0x680AB0).
#pragma once

#include "ps2/recomp.h"

#include <cstdint>

namespace RestroomMirrors
{
constexpr uint32_t MaskWords = 4;
// The objects the artwork leaves out of every cut while a camera of ours drives: the copy, in the restroom, once the room's
// draw has been seen (else nothing, and the copy stays)
void Drop(uint32_t drop[MaskWords]);
// Once a frame while a camera of ours drives with the artwork kept: the light bars' glow cards as the fixed camera shows them,
// the objects' bounds read (a few each frame)
void Frame();
// Handed back: the glow cards the game's again, nothing drawn
void Stop();
// Override of the call the room's draw loop makes before each object group's objects (game 0x680AB0)
void RoomGroup(Ps2Cpu* c, Ps2Function original);
}
