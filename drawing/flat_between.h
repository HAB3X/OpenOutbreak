// The flat pieces of a picture between two steps: the display, menus, fades and letters.
//
// The game does not say what such a piece is. It is known by its texture, the part of it that it shows, and its look.
#pragma once

#include "shapes.h"

// Finds this step's pieces again in the one before. Needed once, before the first picture between them. Notes in `now` how each has moved, which the next
// step asks for.
void flat_between_start(const ShapeList *before, ShapeList *now);
// All of this step's vertices, `part` of the way from the step before. They hold until the next call.
const Vertex *flat_between_at(float part);
