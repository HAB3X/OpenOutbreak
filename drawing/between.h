// Pictures between two steps of the game. The game takes 30 steps a second; when a step is drawn, everything it drew is known, and so is everything the
// step before drew. A picture between has this step's things, each part of the way from where it was (docs/SMOOTH.md).
#pragma once

#include "mesh_list.h"
#include "shapes.h"

typedef struct PictureLists {
    const ShapeList *shapes;
    MeshList *meshes;
} PictureLists;

// `part` of the way from the step before to this one, above 0 and at most 1. At 1 it is the step's own picture. The answer holds until the next call.
PictureLists between_at(const ShapeList *before, ShapeList *now, float part);
// This step's lists are over; the next call of between_at has another one.
void between_next(void);
