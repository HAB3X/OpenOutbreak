// The matrices and lights a graphics program is given, from where the mesh, the camera and the lights are. The game's own C does the same for each
// step (vu1_headers.c); the pictures between need it again. The sums are in the same order, so that the same places give the same numbers.
#pragma once

#include "mesh_list.h"

// `places` are the matrices of the mesh, one for each bit of moves->slots. Fills to_screen, to_clip and light, and the bones that the mesh uses.
void place_mesh(const GraphicsProgram *program, const MeshMoves *moves, const float (*places)[4][4], const StepCamera *camera, MeshConstants *constants,
                Bone *bones);
// The same for the lamps of a mesh whose light is worked out for each dot.
void place_lamps(const GraphicsProgram *program, const float (*places)[4][4], const StepCamera *camera, const Lamp *lamps, uint32_t count, MeshLamps *result);
