// The game's fonts as textures, and the letters that wait for the end of a step.
#pragma once

#include "../port/drawing/renderer.h"
#include "graphics.h"

typedef struct Letter {
    GraphicsTexture *texture;
    uint32_t sheet;                      // a number for the font and its palette
    ShapeCorner corners[2];              // a box, with its place in the texture
} Letter;

// Makes the font's texture when it is first used.
void letters_add(const Graphics *graphics, const LetterSheet *sheet, uint32_t number, const ShapeCorner *corners);
Letter *letters_waiting(uint32_t *count);
void letters_forget(void);
