// High Contrast: something black behind each letter of the game.
#pragma once

#include "letters.h"
#include "shapes.h"

// Before the letters themselves. `look` is theirs; `dot` is how many dots of the picture one of the menus' 640 takes.
void contrast_behind_letters(ShapeList *list, const ShapeLook *look, const Letter *letters, uint32_t count, float dot);

// The same for words of our own pages (pages/draw.c): copies of them in black go to these places, in the menus' dots.
enum { EDGE_PLACES = 8 };
extern const float contrast_edge[EDGE_PLACES][2];
extern const float CONTRAST_BOX_SOLID;
