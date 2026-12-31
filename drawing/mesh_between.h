// The meshes of a picture between two steps: each on its way from where the step before drew it to where this one does.
#pragma once

#include "mesh_list.h"

// Finds everything of this step again in the one before. Needed once, before the first picture between them.
void mesh_between_start(const MeshList *before, const MeshList *now);
// `part` of the way from the step before, above 0 and at most 1. The answers below are for this moment.
void mesh_between_at(float part);
// Adds number `draw` of this step's draws to a list, with what is left of its triangles that are cut at the edge of the view, which come
// before it: *cut is then that draw's record, else null. Answers the mesh's own. Both hold until the list grows again.
const MeshDraw *mesh_between_add(uint32_t draw, MeshList *list, const MeshDraw **cut);
// Which of the step before's draws this one is mixed with, or -1.
int32_t mesh_between_partner(uint32_t draw);
// One of this step's cameras at that moment, and whether it has cut to another place in this step.
const StepCamera *mesh_between_camera(uint32_t camera);
bool mesh_between_camera_cut(uint32_t camera);
