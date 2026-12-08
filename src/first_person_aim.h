// Free aiming in the first-person view: she aims where the crosshair points, up and down as well as sideways, and her shots leave
// along that line.
//
// What the game does without it (the decomp's Shot_Fire, charmot.c, and the hit queries, hits.c):
// - her gun's elevation (the s16 in her record) follows the stick's up and down, or the game's lock on a target; it bends her pose
//   but the shot ignores it;
// - a shot is a short-lived object (a "Shot") created with a copy of her model matrix and her feet position; its hit definition is a
//   segment (or a cone) in that matrix's own axes, so every bullet leaves flat along the way she faces, whatever her gun is doing.
// What this adds, only while the first-person view drives and she aims, and only when the setting is on:
// - her gun's elevation holds the view's pitch (within the game's own +-45 degrees), so her pose and the view agree;
// - the shot's matrix is turned so its segment starts where the game starts it (the muzzle: the hit definition's own offset) and
//   runs toward the point the crosshair's ray reaches (the nearest enemy hit sphere or wall, else far along the ray), and the
//   game's own hit test then decides what is hit;
// - the crosshair is drawn with the game's own boxes (src/hud.h), turning red over an enemy when that is on.
// The game's rate of fire, rounds, reloading, damage and range are untouched: the segment's length and the weapon's hit
// definition are the game's.
#pragma once

#include "modern_camera_game.h"

#include "ps2/recomp.h"

#include <cstdint>

namespace FirstPersonAim
{
// Where one game keeps what this reads: its list of attacks in progress (hits.c's D_0023BDA0) and its scene's first-hit segment
// query (collision.c: query_grid_b_first_list_with_triangle_segment_hit)
struct Layout
{
    uint32_t hitList;
    Ps2Function sceneQuery;
};
void Use(const Layout& layout);

// The Camera tab's rows for it and the crosshair's drawing
void AddSettings();

// The first-person view's aim for this game frame: set while she aims in her eyes, the eye and the view's direction (the
// crosshair's ray) and its pitch in degrees (+ up); retired when she lowers the gun or the view hands back
struct View
{
    bool aiming = false;
    float eye[3] = {};
    float dir[3] = {};
    float pitchDegrees = 0;
    uint32_t record = 0; // her record
};
void Publish(const ModernCamera::Layout& layout, const View& view);
void Retire();

// The look keys (the Controls tab's "Look left, right, up, down", J L I K to start with) added to the view's look input
void KeyboardLook(float* stickX, float* stickY);

// The settings (rows of the Camera tab)
bool FreeAim();
float Sensitivity(); // the look's speed while she aims, times this

// Her gun's elevation held at the view's pitch (the game's own function that eases it from the stick runs first)
void GunElevation(Ps2Cpu* c, Ps2Function original);
// The game's Shot_Fire: the shot it makes turned onto the crosshair's line
void Fire(Ps2Cpu* c, Ps2Function original);
}
