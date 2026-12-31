// Draws a step's list as one finished picture. With the settings of the original it is drawn in one go. Otherwise the room and what is in it are a
// layer of their own, with its own size and smooth edges, and the letters and menus in front of it are drawn at the screen's own size.
#pragma once

#include "graphics.h"
#include "mesh_list.h"
#include "picture_settings.h"
#include "shapes.h"

typedef struct FinishedPicture {
    GraphicsTexture *texture;             // belongs to layers.c; null before the first
    int32_t width, height;
} FinishedPicture;

// `game_width` and `game_height`: the game's picture, in its dots. It takes the middle `tv_across` of the finished picture's `width`. `shown_across` in the
// middle show anything, the rest stays black. The lists stay as they are, and may be drawn again.
FinishedPicture layers_draw(const Graphics *graphics, const ShapeList *shapes, MeshList *meshes, PictureSettings settings, int32_t game_width,
                            int32_t game_height, int32_t width, int32_t height, int32_t tv_across, int32_t shown_across);
