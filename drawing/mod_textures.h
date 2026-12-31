// Pictures of a player's mods, shown in place of the disc's textures. They are read from their files by a thread of their own: until one is there the disc's
// texture is drawn, so no step of the game ever waits for a file.
#pragma once

#include "../port/drawing/renderer.h"
#include "graphics.h"

typedef struct ModTexture ModTexture;

// From the list of mods (platform/mods.h), before the game starts. The first one for a texture counts. False when `name` is none (texture_name.h).
bool mod_textures_add(const char *name, const char *path);
// `wait`: for tests, whose pictures must be the same every time.
void mod_textures_start(bool wait);

// The picture for a texture with this content, or null.
ModTexture *mod_texture_find(int32_t format, int32_t width, int32_t height, const uint8_t *dots, int32_t palette_format, const uint8_t *palette);
// It on the graphics card, its size, and how much room it takes there; null while it is being read, and for good when its file is of no use. The texture is the
// caller's; when it goes, mod_texture_freed is told its size.
GraphicsTexture *mod_texture_get(const Graphics *graphics, ModTexture *mod, int32_t *width, int32_t *height, uint64_t *bytes);
void mod_texture_freed(uint64_t bytes);
// At the end of each picture.
void mod_textures_picture_drawn(void);
