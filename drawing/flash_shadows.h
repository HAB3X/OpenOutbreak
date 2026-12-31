// The shadows in the light of a flash, with dynamic_lights = high. What the flash sees of the room and the bodies in six directions is drawn into one picture, as
// distances. Then a picture of half the size is made as the camera sees the room: how much of the flash reaches each surface past what stands in its light. Only what
// is visible is asked about, because the looks for it cost most. The room's own shaders read that picture (shaders/mesh_lamps.glsl).
#pragma once

#include "graphics.h"
#include "mesh_list.h"
#include "shapes.h"

// Draws that picture for the flash that shines on the room in these lists, before the room is drawn. Null when there is none, or when it is not wanted.
GraphicsTexture *flash_shadows_draw(const Graphics *graphics, const ShapeList *shapes, MeshList *meshes, bool wanted);
// The second picture, from the first. `placed` are the draws as they are for the picture itself, of any size: the meshes' places do not depend on it.
GraphicsTexture *flash_shadows_for_camera(const Graphics *graphics, GraphicsTexture *seen, const ShapeList *placed, MeshList *meshes, int32_t width, int32_t height);
