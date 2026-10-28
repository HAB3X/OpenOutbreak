// A room's ceilings for the RE4 enemies that walk them (tools/guest/re4_ceilings.py writes them: the room model's near-flat
// triangles over its floor, and the Studio's height for the room where the model has none), read from the RE4 pack's
// ceilings/ folder for the room being played (known by its walls file's header)
#pragma once

#include "collision_ray.h"

namespace Re4Ceilings
{
// The nearest ceiling triangle the segment a -> b crosses (the room's units); with none, the Studio's height when the segment
// crosses it. False for none, or a room without a ceilings file
bool Hit(const float (&a)[3], const float (&b)[3], CollisionRay::Hit& hit);
}  // namespace Re4Ceilings
