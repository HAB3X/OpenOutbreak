// The Modern camera: an over-the-shoulder camera behind the player's character, turned with the mouse or the camera stick,
// with free aim, a crosshair and the room's walls in its way (the game's own collision test finds them). The game's camera
// functions run as the game has them and the camera is written over what they wrote; cutscenes, scripted cameras and every
// screen but play are the game's own. Chosen in the PC menus' Camera tab (View: Original, Modern, First person); the same hooks
// hold the game's camera for first person (src/first_person.h). docs/research/camera-decomp.md has what each was checked against.
#pragma once

#include "controls.h"
#include "modern_camera_game.h"

#include "ps2/recomp.h"

#include <cstdint>

namespace ModernCamera
{
// The game this program is: its camera's layout and its play's (the task list, from the PC controls)
void Use(const Layout& layout, const BiohazardControls::Layout& play);

// Once a game frame, at its end (src/mods.h): the view's state moved on and its camera written
void Frame(Ps2Cpu* c);

// The overrides (each `original` the game's function as recompiled)
void PadMap(Ps2Cpu* c, Ps2Function original);       // the button mapper (a0 a character's record)
void WalkStep(Ps2Cpu* c, Ps2Function original);     // a character's stick walking (a0 its record)
void CutHandler(Ps2Cpu* c, Ps2Function original);   // the fixed, rail and spline cuts' handlers: the camera is written over theirs
void Follow(Ps2Cpu* c, Ps2Function original);       // the follow task (a door, an item's use)
void GunElevation(Ps2Cpu* c, Ps2Function original); // the gun's elevation (a0 a record): free aim sets it from the view

// Ps2GameInfo::mouseStick while the camera drives in play: the mouse turns it (PS2_MOUSE_LOOK); otherwise the game's own
int MouseStick(uint32_t pressed, int (*game)(uint32_t));

// A camera of the native code's own (an RE4 object's authored cut: src/re4_cranks.cpp), held as Outbreak Studio's mailbox
// holds one: the eye and the point looked at (room coordinates) and the field of view (degrees), from the next frame on, the
// room's own cut nearest the eye borrowed so the game draws what suits it; Release hands the camera back
void Hold(const float (&eye)[3], const float (&look)[3], float fov);
void Release();
}
