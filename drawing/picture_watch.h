// Watches the pictures of a run for shapes that are there for one to three steps and gone again: what flashes over the screen in a fault. People,
// doors and moving cameras make such shapes too, so what it finds is for a person to look at. For tests only: it reads every picture back from the card.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "graphics.h"

enum { LONGEST_FLASH = 3 };                 // steps

typedef struct Flash {
    int32_t left, top, right, bottom, dots;
    bool is_dark;                           // darker than before and after; else brighter
} Flash;

// Of `steps` + 2 pictures of four bytes a dot, one after the other: the first connected shape of at least 140 dots across or down, or of 2,500 in all, that
// is in all of them but the first and the last. False when there is none, or when the whole picture has changed (a cut).
bool find_flash(uint8_t *const *pictures, int steps, int32_t width, int32_t height, Flash *found);

// From now on every picture is looked at; those around a find go into this folder, as PPM files.
void picture_watch_start(const char *folder);
void picture_watch(const Graphics *graphics, GraphicsTexture *picture, int32_t width, int32_t height, uint32_t step);
