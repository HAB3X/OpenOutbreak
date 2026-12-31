// A decoded movie picture on its way from the movie decoder to the renderer. docs/MOVIES.md says who does what, and when.
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct MoviePicture {
    int32_t width, height;       // in dots, both even: the size the movie's own header gives, without the decoder's padding
    const uint8_t *planes[3];    // Y, Cb, Cr as the movie holds them (Y from 16 to 235), top line first; Cb and Cr half as wide and high
    int32_t strides[3];          // bytes from one line to the next, for each plane
    double time;                 // seconds from the movie's start at which it is due
} MoviePicture;

// Decoder: makes this the movie's present picture. The planes are copied, so they may change as soon as this comes back.
void movie_picture_set(const MoviePicture *picture);
// Decoder: there is no picture any more. For when a movie stops, ends or is taken away.
void movie_picture_clear(void);

// Renderer: the present picture, or false when there is none. The planes stay as they are until the next set or clear.
// The number goes up with every set, so the renderer sends each picture to the graphics card once.
bool movie_picture_get(MoviePicture *picture, uint64_t *number);
