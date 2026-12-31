// The two tables of numbers that SMAA reads (third_party/smaa), as textures.
#pragma once

#include "graphics.h"

typedef struct SmaaTables { GraphicsTexture *areas, *lengths; } SmaaTables;
SmaaTables smaa_tables(const Graphics *graphics);
