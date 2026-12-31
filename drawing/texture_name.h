// The names that texture packs give their pictures: 13e7bd122a7d96e5-4d6dde6bd7840a66-00006213. Three numbers: a sum of the texture's dots, a sum of its
// colours, and its size and format. The launcher uses this too, to find which pictures of a pack belong to the player's disc.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct TextureName {
    uint64_t dots, colours;
    uint32_t form;
} TextureName;

// `format` is a TextureFormat of decode.h; only textures of 8 and 4 bits a dot have names here. `palette`: 256 or 16 colours of four bytes, as the game sends them
// to the PS2's picture memory, with alpha up to 0x80. False when it has no name, or its size is not a power of two.
bool texture_name(int32_t format, int32_t width, int32_t height, const uint8_t *dots, const uint8_t *palette, TextureName *name);
// The sum itself, over any bytes.
uint64_t texture_sum(const void *bytes, uint32_t count);
// Reads one from the start of a text, as from a file's name. False when there is none.
bool texture_name_read(const char *text, TextureName *name);

#ifdef __cplusplus
}
#endif
