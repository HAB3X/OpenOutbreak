// Writes a picture as PNG.
#pragma once

#include <stdbool.h>
#include <stdint.h>

// `dots`: red, green, blue, from the upper left.
bool png_write(const char *path, const uint8_t *dots, int32_t width, int32_t height);
