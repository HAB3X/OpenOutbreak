// The part of packed pictures that needs a graphics card.
#include <stdlib.h>

#include "../platform/port.h"
#include "packed_picture.h"

static int32_t half(int32_t length) { return length > 1 ? length / 2 : 1; }

GraphicsTexture *packed_picture_to_card(const Graphics *graphics, const PackedPicture *picture, uint64_t *bytes) {
    uint64_t plain = 0, packed = 0;
    for (int32_t i = 0, w = picture->width, h = picture->height; i < picture->levels; i++, w = half(w), h = half(h)) {
        plain += packed_level_bytes(PACKED_NOT, w, h);
        packed += packed_level_bytes(picture->form, w, h);
    }
    *bytes = packed;
    if (picture->form == PACKED_NOT)
        return graphics->make_texture(picture->width, picture->height, picture->levels, picture->data);
    if (graphics->reads_packed && graphics->reads_packed())
        return graphics->make_packed_texture(picture->form, picture->width, picture->height, picture->levels, picture->data);
    uint8_t *dots = malloc((size_t)plain), *to = dots;
    PackedPicture copy = *picture;
    if (!dots)
        stop_program("no memory for a picture of %d by %d dots", picture->width, picture->height);
    for (int32_t i = 0; i < picture->levels; i++, packed_picture_drop_largest(&copy)) {
        packed_picture_dots(&copy, to);
        to += packed_level_bytes(PACKED_NOT, copy.width, copy.height);
    }
    *bytes = plain;
    GraphicsTexture *made = graphics->make_texture(picture->width, picture->height, picture->levels, dots);
    free(dots);
    return made;
}
