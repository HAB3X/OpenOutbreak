#include "voice_coder.h"

#include <string.h>

enum { STEPS = 89 };
static const int16_t sizes[STEPS] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307,
    337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358,
    5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767,
};
enum { DOWN = 8 };                           // of the four bits; the others are a whole, a half and a quarter of the step

static int32_t between(int32_t x, int32_t least, int32_t most) { return x < least ? least : x > most ? most : x; }

// Both sides take the same way, so the listener's value is the speaker's.
static void follow(VoiceCoder *c, int32_t code) {
    int32_t size = sizes[c->step], change = size >> 3;
    for (int32_t bit = 4; bit; bit >>= 1, size >>= 1)
        change += code & bit ? size : 0;
    c->value = between(c->value + (code & DOWN ? -change : change), INT16_MIN, INT16_MAX);
    c->step = between(c->step + (code & 4 ? 2 * (code & 3) + 2 : -1), 0, STEPS - 1);
}

static int32_t code_for(VoiceCoder *c, int32_t sample) {
    int32_t away = sample - c->value, code = away < 0 ? DOWN : 0, size = sizes[c->step];
    away = away < 0 ? -away : away;
    for (int32_t bit = 4; bit; bit >>= 1, size >>= 1)
        if (away >= size) {
            code |= bit;
            away -= size;
        }
    follow(c, code);
    return code;
}

void voice_encode(VoiceCoder *c, uint8_t number, const int16_t samples[VOICE_SAMPLES], uint8_t packet[VOICE_PACKET]) {
    memset(packet, 0, VOICE_PACKET);
    packet[0] = number;
    packet[1] = (uint8_t)c->value;
    packet[2] = (uint8_t)((uint32_t)c->value >> 8);
    packet[3] = (uint8_t)c->step;
    for (int i = 0; i < VOICE_SAMPLES; i++)
        packet[VOICE_HEAD + i / 2] |= (uint8_t)(code_for(c, samples[i]) << (i % 2 ? 4 : 0));
}

bool voice_decode(const uint8_t packet[VOICE_PACKET], int16_t samples[VOICE_SAMPLES]) {
    VoiceCoder c = {(int16_t)(packet[1] | packet[2] << 8), packet[3]};
    if (c.step >= STEPS)
        return false;
    for (int i = 0; i < VOICE_SAMPLES; i++) {
        follow(&c, packet[VOICE_HEAD + i / 2] >> (i % 2 ? 4 : 0) & 15);
        samples[i] = (int16_t)c.value;
    }
    return true;
}
