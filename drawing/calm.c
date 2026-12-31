#include "calm.h"

#include <stdbool.h>
#include <stddef.h>

#include "seeing.h"

enum { ACROSS = 8, DOWN = 6, FULL_ALPHA = 0x80 };        // parts of the picture whose light is measured
static const float RISES_A_STEP = 0.03f;                 // of full white, so black to white takes a second
static const float MOST_WHITE = 0.35f;                   // of a plain box over everything

static float passed;

void calm_time_passes(float steps) { passed += steps; }

static GraphicsTexture *softened(const Graphics *graphics, int32_t width, int32_t height) {
    static GraphicsTexture *made;
    static int32_t across, down;
    if (made && (across != width || down != height)) {
        graphics->free_texture(made);
        made = NULL;
    }
    if (!made)
        made = graphics->make_target(width, height, 0);
    across = width, down = height;
    return made;
}

GraphicsTexture *calm_picture(const Graphics *graphics, GraphicsTexture *picture, int32_t width, int32_t height) {
    static GraphicsTexture *light, *allowed[2];
    static unsigned newest;
    static bool goes_on;                                 // `allowed` is of the picture before this one
    if (!seeing(SEEING_LESS_FLASHING)) {
        goes_on = false;
        return picture;
    }
    if (!light) {
        light = graphics->make_target(ACROSS, DOWN, 0);
        allowed[0] = graphics->make_target(ACROSS, DOWN, 0);
        allowed[1] = graphics->make_target(ACROSS, DOWN, 0);
    }
    const float numbers[FILTER_NUMBERS] = {1.0f / ACROSS, 1.0f / DOWN, ACROSS, DOWN, goes_on ? passed * RISES_A_STEP : 1};
    GraphicsTexture *made = softened(graphics, width, height);
    graphics->filter(FILTER_LIGHT, light, (GraphicsTexture *const[FILTER_SOURCES]){picture}, numbers);
    graphics->filter(FILTER_ALLOWED, allowed[!newest], (GraphicsTexture *const[FILTER_SOURCES]){light, goes_on ? allowed[newest] : light}, numbers);
    newest = !newest;
    graphics->filter(FILTER_CALM, made, (GraphicsTexture *const[FILTER_SOURCES]){picture, light, allowed[newest]}, numbers);
    goes_on = true;
    passed = 0;
    return made;
}

uint32_t calm_colour(uint32_t colour) {
    uint32_t alpha = colour >> 24, red = colour >> 16 & 255, green = colour >> 8 & 255, blue = colour & 255;
    float white = (0.3f * (float)red + 0.59f * (float)green + 0.11f * (float)blue) / 255 * (float)(alpha < FULL_ALPHA ? alpha : FULL_ALPHA) / FULL_ALPHA;
    if (!seeing(SEEING_LESS_FLASHING) || white <= MOST_WHITE)
        return colour;
    float part = MOST_WHITE / white;
    return alpha << 24 | (uint32_t)((float)red * part) << 16 | (uint32_t)((float)green * part) << 8 | (uint32_t)((float)blue * part);
}
