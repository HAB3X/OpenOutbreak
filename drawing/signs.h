// English signs in place of a part of a picture: made when one is first drawn, and again when the prompts change.
#pragma once

#include "english_pictures.h"
#include "graphics.h"
#include "../port/drawing/renderer.h"

// The box is about to be drawn with `texture`. When this part of the picture has an English sign, answers the sign's texture and changes the
// corners to the sign's own place and size. `added`: the part itself is to be drawn as well, before the sign. `scale`: the game's dots for each of the 640 that menus count in.
GraphicsTexture *sign_texture(const Graphics *graphics, const EnglishPicture *picture, ShapeCorner corners[2], float scale, GraphicsTexture *texture,
                              bool *added);
