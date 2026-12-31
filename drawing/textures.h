// The game's textures on the graphics card.
#pragma once

#include "../port/drawing/renderer.h"
#include "english_pictures.h"
#include "graphics.h"

typedef struct TextureUse {
    GraphicsTexture *texture;
    bool holes;                            // has_holes of smaller_copies.h
    float larger_across, larger_down;      // for a picture of a mod: how many times larger than the disc's. Otherwise 0
} TextureUse;
// The texture as the game last sent it, made when it is first asked for. `with_copies`: with smaller copies of itself, for EFFECT_SMOOTH.
TextureUse texture_get(const Graphics *graphics, const TextureSource *source, bool with_copies);
// What is known of its English words; null for most textures. To be asked right after texture_get.
const EnglishPicture *texture_english(const TextureSource *source);
// Frees a texture once the picture being made is drawn, because its earlier shapes may still use it.
void texture_free_later(GraphicsTexture *texture);
void textures_picture_drawn(const Graphics *graphics);
