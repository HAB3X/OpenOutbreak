// The faces of the solids that shadows are counted from (shadows.c).
#pragma once

#include "../port/drawing/shadows.h"
#include "shapes.h"

// How a face is drawn, and its 3 or 4 corners as a shape's. `front`: the camera sees its front.
ShapeLook shadow_face(const ShadowCorner *from, int32_t count, bool front, ShapeCorner to[4]);
// Whether this is a draw of such faces.
static inline bool is_shadow_face(const Draw *draw) { return draw->into_second && draw->settings.depth_test == DEPTH_ABOVE; }
