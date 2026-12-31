// Turns a texture in one of the PS2's forms into plain red, green, blue and alpha.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// The PS2's own numbers for how a dot is stored
typedef enum { FORMAT_32 = 0, FORMAT_24 = 1, FORMAT_16 = 2, FORMAT_8 = 0x13, FORMAT_4 = 0x14 } TextureFormat;

// How many bytes the dots take; 0 for a format that is not one of the above.
uint32_t texture_bytes(int32_t format, int32_t width, int32_t height);
bool format_has_palette(int32_t format);
// Where a colour stands in a palette of 256 (decode.c says why).
uint32_t place_in_palette(uint32_t number);
// `out` has four bytes a dot. The palette, 256 or 16 colours, is only for the 8 and 4 bit formats.
void decode_texture(int32_t format, const uint8_t *dots, uint32_t count, int32_t palette_format, const uint8_t *palette, uint8_t *out);

#ifdef __cplusplus
}
#endif
