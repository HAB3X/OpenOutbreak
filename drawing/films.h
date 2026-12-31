// Films in a picture that is wider than the TV's. The disc's films are drawn for 4 by 3, most of them with black above and below. In a wider picture
// such a film grows evenly until it is as wide as the picture or its black is used up. docs/PICTURE.md
#pragma once

#include "shapes.h"

// How much larger a film of so many lines is in a picture of this shape (its width for a height of 1). 1: it stays as it is.
float film_growth(int32_t lines, float shape);
// Of the picture's shapes, what stands near the lower edge of the film goes down with it, and what stands near the upper edge up, both only
// as far as the picture goes. So a caption keeps its size and its distance to the edge.
// Black bars that the game lays above and below the film draw back with it.
void film_captions_follow(ShapeList *list, int32_t lines, float growth, const GraphicsTexture *film, float width);
