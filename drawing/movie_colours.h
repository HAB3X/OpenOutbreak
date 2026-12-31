// From a movie's brightness and colour parts to red, green and blue.
#pragma once

#include <stdint.h>

#include "../platform/movie_picture.h"

// `out` has four bytes a dot; alpha is full (0x80).
void movie_colours(const MoviePicture *picture, uint8_t *out);
