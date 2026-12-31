// Shadows in a body's shape, between two steps. The box on each bone goes its way, is dropped onto the floor again, and its faces are placed anew. Which
// of its points make the outline stays as the step has it: a box turns little in one step.
#pragma once

#include "shadows.h"

// A face the game has drawn, of the solid it told of last (g_renderer_shadow_solid).
void shadow_between_note_face(const ShadowCorner *corners, int32_t count);
// The step is over: its shadows become the ones before.
void shadow_between_next(void);
// After mesh_between_start and before the first picture between.
void shadow_between_start(void);
// Adds all faces to a list, `part` of the way. After mesh_between_at.
void shadow_between_add(ShapeList *list, float part);
