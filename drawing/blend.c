#include "blend.h"

// The engine's factor numbers are in the order of Factor (graphics.h), its ways in that of BlendWay.
enum { FACTORS = 6, WAYS = 3 };

// For each way and new colour's factor, one bit for each old colour's factor that the engine has a PS2 setting for.
static const uint8_t has[WAYS][FACTORS] = {
    {0x3F, 0x3F, 0x0B, 0x05, 0x23, 0x11},
    {0x17, 0x03, 0x05, 0x01, 0x11, 0x01},
    {0x3F, 0x03, 0x05, 0x00, 0x11, 0x00},
};

bool blend_from_engine(uint32_t number, Blend *blend) {
    unsigned source = number & 15, target = number >> 4 & 15, way = number >> 10 & 3;
    if (way < WAYS && !(source < FACTORS && target < FACTORS && has[way][source] >> target & 1))
        return false;
    if (!(number >> 24 & 1)) {
        *blend = (Blend){BLEND_ADD, FACTOR_ONE, FACTOR_ZERO};
        return true;
    }
    if (way == WAYS)           // the engine sends a number it never set: nothing in the game asks for it
        return false;
    *blend = (Blend){(uint8_t)way, (uint8_t)source, (uint8_t)target};
    // Three of the engine's PS2 settings do not do what their numbers say. The game was made with what they do.
    unsigned plain = number & 0xCFF;
    if (plain == 0x031)
        *blend = (Blend){BLEND_SOURCE_LESS_TARGET, FACTOR_ONE, FACTOR_SOURCE_ALPHA};
    else if (plain == 0x051)
        *blend = (Blend){BLEND_SOURCE_LESS_TARGET, FACTOR_ONE, FACTOR_TARGET_ALPHA};
    else if (plain == 0x405)
        *blend = (Blend){BLEND_ADD, FACTOR_ZERO, FACTOR_REST_OF_TARGET_ALPHA};
    return true;
}

BlendSum blend_sum(Blend blend) {
    bool parts = blend.source == FACTOR_SOURCE_ALPHA || blend.target >= FACTOR_SOURCE_ALPHA;
    if (!parts || blend.source == FACTOR_ZERO || (blend.source != FACTOR_ONE && blend.source != FACTOR_SOURCE_ALPHA))
        return SUM_WHOLE;
    if (blend.way == BLEND_TARGET_LESS_SOURCE)
        return blend.source == FACTOR_SOURCE_ALPHA ? SUM_TAKEN_AWAY : SUM_WHOLE;
    return blend.source == FACTOR_SOURCE_ALPHA ? SUM_TIMES_ALPHA : SUM_TIMES_ONE;
}
