#include "arrow.h"

#include <stdlib.h>
#include <string.h>

#include "port.h"

// BS_SKIN.TM2, a TIM2 picture: 256 by 256 dots of one byte, then 256 colours
enum { HEADER = 128, WIDTH = 256, COLOURS = 256, SOLID = 0x80 };
enum { WHITE_X = 193, ACTIVE_X = 161, TOP = 65 };              // Page_DrawMark in the game's shapes.c

static uint8_t arrows[2][ARROW_SIZE][ARROW_SIZE][4];

// The PS2 keeps a palette of 256 in blocks of 8, the second and third of each four exchanged.
static unsigned place_of_colour(unsigned i) { return (i & ~0x18u) | (i & 8) << 1 | (i & 16) >> 1; }

bool arrow_load(void) {
    DiscFile outer, inner, file;
    if (!disc_find("NETBIO00.DAT", &outer) || !disc_find_member(outer, "rfff.afs", &inner) || !disc_find_member(inner, "BS_SKIN.TM2", &file))
        return false;
    uint32_t sectors = (file.size + SECTOR - 1) / SECTOR, sizes[3];
    uint8_t *bytes = malloc((size_t)sectors * SECTOR);
    if (!bytes)
        return false;
    disc_read(file.sector, sectors, bytes);
    memcpy(sizes, bytes + HEADER, sizeof sizes);              // of all of it, its colours and its dots
    uint16_t header = 0;
    memcpy(&header, bytes + HEADER + 12, sizeof header);
    bool good = memcmp(bytes, "TIM2", 4) == 0 && sizes[1] == COLOURS * 4 && sizes[2] == WIDTH * WIDTH &&
                HEADER + (size_t)header + sizes[2] + sizes[1] <= file.size;
    const uint8_t *dots = bytes + HEADER + header, *colours = dots + WIDTH * WIDTH;
    for (int i = 0; good && i < ARROW_SIZE * ARROW_SIZE * 2; i++) {
        int active = i / (ARROW_SIZE * ARROW_SIZE), y = i / ARROW_SIZE % ARROW_SIZE, x = i % ARROW_SIZE;
        // The game's rectangle ends a dot before the next picture
        bool inside = x < ARROW_SIZE - 1 && y < ARROW_SIZE - 1;
        const uint8_t *colour = colours + place_of_colour(dots[(TOP + y) * WIDTH + (active ? ACTIVE_X : WHITE_X) + x]) * 4;
        memcpy(arrows[active][y][x], colour, 3);
        arrows[active][y][x][3] = !inside ? 0 : colour[3] >= SOLID ? 255 : (uint8_t)(colour[3] * 2);
    }
    free(bytes);
    return good;
}

static float at(const uint8_t picture[ARROW_SIZE][ARROW_SIZE][4], int x, int y, int part) {
    if (x < 0 || y < 0 || x >= ARROW_SIZE || y >= ARROW_SIZE)
        return 0;
    float solid = picture[y][x][3];
    return part == 3 ? solid : (float)picture[y][x][part] * solid;       // a clear dot has no colour to give
}

// Smoothed between the dots, as the rest of the picture is when it is made bigger.
void arrow_draw(bool active, int32_t size, uint8_t *out) {
    for (int32_t i = 0; i < size * size; i++, out += 4) {
        float across = ((float)(i % size) + 0.5f) * ARROW_SIZE / (float)size - 0.5f, down = ((float)(i / size) + 0.5f) * ARROW_SIZE / (float)size - 0.5f;
        int x = (int)(across + 1) - 1, y = (int)(down + 1) - 1;
        float right = across - (float)x, low = down - (float)y, sums[4];
        for (int part = 0; part < 4; part++)
            sums[part] = (at(arrows[active], x, y, part) * (1 - right) + at(arrows[active], x + 1, y, part) * right) * (1 - low) +
                         (at(arrows[active], x, y + 1, part) * (1 - right) + at(arrows[active], x + 1, y + 1, part) * right) * low;
        for (int part = 0; part < 3; part++)
            out[part] = sums[3] > 0 ? (uint8_t)(sums[part] / sums[3] + 0.5f) : 0;
        out[3] = (uint8_t)(sums[3] + 0.5f);
    }
}
