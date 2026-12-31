// The PS2's depth as a number from 0 to 1.
#pragma once

#include <stdint.h>

// A graphics card's depth has 24 good bits, the PS2's has 32. The game's scenes use only the lowest 24 and its menus lie at the very
// top, so each of the two gets half of the range and the empty middle gets one value. In a scene every step stays apart; at the top,
// every second.
static inline float depth_from_ps2(uint32_t z) {
    const uint32_t SCENE = 1u << 24, TOP = 0xFF000000u;
    if (z < SCENE)
        return (float)z / 33554432.0f;
    return z < TOP ? 0.5f : 0.5f + (float)(z - TOP) / 33554432.0f;
}
