// Keeps the one movie picture that is to be seen now.
#include "movie_picture.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "port.h"

enum { LARGEST_SIDE = 4096 };

static MoviePicture present;       // its planes lie in `dots`, one after another, with no gaps between lines
static uint8_t *dots;
static size_t dots_size;
static bool there;
static uint64_t sets;

static uint8_t *copy_plane(uint8_t *to, const uint8_t *from, int32_t stride, int32_t width, int32_t height) {
    for (int32_t y = 0; y < height; y++, to += width)
        memcpy(to, from + (ptrdiff_t)y * stride, (size_t)width);
    return to;
}

void movie_picture_set(const MoviePicture *picture) {
    int32_t width = picture->width, height = picture->height;
    if (width <= 0 || height <= 0 || width > LARGEST_SIDE || height > LARGEST_SIDE || width % 2 || height % 2)
        stop_program("a movie picture of %d by %d dots", width, height);
    size_t size = (size_t)width * (size_t)height * 3 / 2;
    if (size > dots_size) {
        free(dots);
        dots = malloc(size);
        if (!dots)
            stop_program("no memory for a movie picture of %d by %d dots", width, height);
        dots_size = size;
    }
    present = *picture;
    uint8_t *to = dots;
    for (int i = 0; i < 3; i++) {
        int32_t across = i ? width / 2 : width, down = i ? height / 2 : height;
        present.planes[i] = to;
        present.strides[i] = across;
        to = copy_plane(to, picture->planes[i], picture->strides[i], across, down);
    }
    there = true;
    sets++;
}

void movie_picture_clear(void) { there = false; }

bool movie_picture_get(MoviePicture *picture, uint64_t *number) {
    if (!there)
        return false;
    *picture = present;
    *number = sets;
    return true;
}
