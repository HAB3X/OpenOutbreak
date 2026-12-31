// Pictures of DDS files: the form graphics cards read without unpacking, with the picture's smaller copies after it.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "graphics.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct PackedPicture {
    uint8_t *file;                          // the whole file, or null
    const uint8_t *data;                    // in it: the largest copy, then each smaller one
    int32_t width, height, levels;
    PackedForm form;
} PackedPicture;

// `fault` is set, in a few words for the log, when the file cannot be read or is not one of the forms of PackedForm.
PackedPicture packed_picture_read(const char *path, const char **fault);
void packed_picture_free(PackedPicture *picture);
// Without its largest copy, when it has another.
void packed_picture_drop_largest(PackedPicture *picture);
// `bytes`: the room it takes on the card. A card that does not read the form gets plain dots.
GraphicsTexture *packed_picture_to_card(const Graphics *graphics, const PackedPicture *picture, uint64_t *bytes);
// Its largest copy as plain dots, four bytes each.
void packed_picture_dots(const PackedPicture *picture, uint8_t *dots);
// How many bytes one copy takes.
uint64_t packed_level_bytes(PackedForm form, int32_t width, int32_t height);

#ifdef __cplusplus
}
#endif
