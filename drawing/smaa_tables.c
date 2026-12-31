#include "smaa_tables.h"

#include <stdlib.h>

#include "../platform/port.h"
#include "../third_party/smaa/AreaTex.h"
#include "../third_party/smaa/SearchTex.h"

static GraphicsTexture *table(const Graphics *graphics, const unsigned char *bytes, int32_t width, int32_t height, int32_t bytes_a_dot) {
    size_t dots = (size_t)width * (size_t)height;
    uint8_t (*colours)[4] = calloc(dots, sizeof *colours);
    if (!colours)
        stop_program("no memory for SMAA's tables");
    for (size_t i = 0; i < dots; i++)
        for (int32_t k = 0; k < bytes_a_dot; k++)
            colours[i][k] = bytes[i * (size_t)bytes_a_dot + (size_t)k];
    GraphicsTexture *made = graphics->make_texture(width, height, 1, colours);
    free(colours);
    return made;
}

SmaaTables smaa_tables(const Graphics *graphics) {
    static SmaaTables made;
    if (!made.areas) {
        made.areas = table(graphics, areaTexBytes, AREATEX_WIDTH, AREATEX_HEIGHT, 2);
        made.lengths = table(graphics, searchTexBytes, SEARCHTEX_WIDTH, SEARCHTEX_HEIGHT, 1);
    }
    return made;
}
