// The room's lamps and flashes on a body, and flashes on the room.
//
// On a body: the game gives a body the two strongest of up to 64, and one jumps to the next when their order changes. With the
// setting lighting = enhanced a body has all of them that the game would choose from.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "../port/drawing/meshes.h"
#include "mesh_programs.h"

enum { LAMPS = 64 };

typedef struct Lamp {
    uint32_t number;                      // of the game's record of it
    float place[3];                       // in the room
    float reach;                          // its strength is this / the distance, at most 1
    float colour[3], ambient[3];          // 0 to 1, and 0 to 128. ambient: also where a surface faces away from it
    float range;                          // of a flash, the game's own; 0 for a lamp. A flash is far brighter beside the gun than the game has it, half as bright as
                                          // the game's full strength at 3/7 of its range, and a tenth at its range (shaders/mesh_lamps.glsl)
} Lamp;

// The game chooses two lamps for a body at this point, an address, in this part of the room.
void lamps_choose(uint32_t point, uint32_t group);
// Whether a flash is among them, and dynamic_lights is on.
bool lamps_have_flash(void);
// All lamps on that body, or none. False when the lights that a mesh has are others than the two chosen: then it keeps those.
bool lamps_on(const MeshPlace *lights, const MeshConstants *constants, const Lamp **lamps, uint32_t *count);

// The room, with dynamic_lights = low or high. Its painted light has all its lamps in it, and the game keeps what is not painted in a list of its own: flashes,
// and the light of a scene. The game gives a part of the room the strongest one; here it has all of them, and the flames that the game lets shine on bodies only.
void flashes_choose(uint32_t group);
// Those on the part that is drawn next. `lamps` may be null when it is only asked how many.
uint32_t flashes_on_room(const Lamp **lamps);
// For tests: flashes are there, but give no light.
void flashes_keep_dark(void);
