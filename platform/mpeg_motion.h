// Predicts a macroblock by copying it from a picture decoded before, moved by a vector in half dots.
#pragma once

#include <stdbool.h>

#include "mpeg_codes.h"

// One picture in memory: Y, Cb and Cr in whole macroblocks, so up to 15 dots wider and higher than what is shown.
typedef struct MpegFrame {
    uint8_t *planes[3];
    int32_t width, height;     // of Y, and its stride; Cb and Cr have half of each
} MpegFrame;

typedef struct MpegVector {
    int across, down;          // in half dots
} MpegVector;

// Reads a vector, which is written as the change from the last one (7.6.3). `range` has the picture's two range numbers, across and down.
// False when the bits are damaged.
bool motion_read(MpegBits *bits, const int range[2], MpegVector *vector);
// Predicts the macroblock at (x, y), or with `average` mixes the prediction half and half with what `to` has there. False when the
// vector points outside the picture, which an undamaged file never does; the nearest place inside is used then.
bool motion_predict(const MpegFrame *from, const MpegFrame *to, int x, int y, MpegVector vector, bool average);
