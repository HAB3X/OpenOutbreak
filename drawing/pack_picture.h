// Makes the form that graphics cards read without unpacking (BC3, DXT5) from plain dots, for pictures of mods that come as PNG. Used by the launcher.
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// A DDS file as packed_picture_read takes it, with every smaller copy; to be freed. Four bytes a dot; every alpha from 128 up is solid and becomes 128. Null
// when there is no memory, or when width or height is no multiple of 4.
uint8_t *pack_picture(const uint8_t *dots, int32_t width, int32_t height, uint32_t *size);

#ifdef __cplusplus
}
#endif
