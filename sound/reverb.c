#include "reverb.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

// The settings in the chip's order. SAME: thrown back to its own side, CROSS: to the other. Left comes before right.
enum {
    SMEAR_BACK_1, SMEAR_BACK_2, WALL_SOFTENS, TAP_VOLUME, WALL_VOLUME = TAP_VOLUME + 4, SMEAR_VOLUME_1, SMEAR_VOLUME_2,
    TO_SAME, TAP_1 = TO_SAME + 2, TAP_2 = TAP_1 + 2, FROM_SAME = TAP_2 + 2, TO_CROSS = FROM_SAME + 2, TAP_3 = TO_CROSS + 2,
    TAP_4 = TAP_3 + 2, FROM_CROSS = TAP_4 + 2, SMEAR_1 = FROM_CROSS + 2, SMEAR_2 = SMEAR_1 + 2, VOLUME_IN = SMEAR_2 + 2,
};
_Static_assert(VOLUME_IN + 2 == REVERB_SETTINGS, "every setting has its place");
enum { SAMPLES_A_UNIT = 4 };                 // of the settings that are places

bool reverb_set_room(Reverb *r, const int16_t settings[REVERB_SETTINGS]) {
    if (!r->memory)
        r->memory = malloc(REVERB_ROOM * sizeof *r->memory);
    if (!r->memory)
        return false;
    memset(r->memory, 0, REVERB_ROOM * sizeof *r->memory);
    for (int i = 0; i < REVERB_SETTINGS; i++) {
        r->volume[i] = (float)settings[i] / 32768.0f;
        r->place[i] = (uint32_t)(uint16_t)settings[i] * SAMPLES_A_UNIT;
    }
    return true;
}

void reverb_close(Reverb *r) {
    free(r->memory);
    memset(r, 0, sizeof *r);
}

// Half the rate can hold only half the pitches: this takes the higher ones out, on the way in and on the way back. An ordinary low-pass
// filter (a windowed sinc) of the length the chip's has.
static const float *low_pass(void) {
    static float taps[REVERB_TAPS];
    if (taps[REVERB_TAPS / 2] != 0)
        return taps;
    const double PI = 3.14159265358979323846;
    double sum = 0;
    for (int i = 0; i < REVERB_TAPS; i++) {
        double x = i - REVERB_TAPS / 2, sinc = x == 0 ? 0.5 : sin(PI * x / 2) / (PI * x);
        taps[i] = (float)(sinc * (0.5 + 0.5 * cos(PI * x / (REVERB_TAPS / 2 + 1))));
        sum += taps[i];
    }
    for (int i = 0; i < REVERB_TAPS; i++)
        taps[i] /= (float)sum;
    return taps;
}

static float filtered(const float *ring, int at) {
    const float *taps = low_pass();
    float sum = 0;
    for (int i = 0; i < REVERB_TAPS; i++)
        sum += taps[i] * ring[(at + i) % REVERB_TAPS];
    return sum;
}

static float *memory_at(Reverb *r, uint32_t place) { return &r->memory[(r->now + place) % REVERB_ROOM]; }
static float in_range(float x) { return x > 1 ? 1 : x < -1 ? -1 : x; }

static void throw_back(Reverb *r, float in, int to, int from) {
    float before = *memory_at(r, r->place[to] - 1), back = *memory_at(r, r->place[from]) * r->volume[WALL_VOLUME];
    *memory_at(r, r->place[to]) = in_range((in + back - before) * r->volume[WALL_SOFTENS] + before);
}

static float smear(Reverb *r, float x, int place, int back, float volume) {
    float old = *memory_at(r, r->place[place] - r->place[back]);
    x = in_range(x - volume * old);
    *memory_at(r, r->place[place]) = x;
    return in_range(x * volume + old);
}

// One moment at half the rate.
static void room_step(Reverb *r, const float in[2], float out[2]) {
    static const int taps[] = {TAP_1, TAP_2, TAP_3, TAP_4};
    for (int c = 0; c < 2; c++)
        throw_back(r, in[c] * r->volume[VOLUME_IN + c], TO_SAME + c, FROM_SAME + c);
    for (int c = 0; c < 2; c++)
        throw_back(r, in[c] * r->volume[VOLUME_IN + c], TO_CROSS + c, FROM_CROSS + !c);
    for (int c = 0; c < 2; c++) {
        float x = 0;
        for (int i = 0; i < 4; i++)
            x += *memory_at(r, r->place[taps[i] + c]) * r->volume[TAP_VOLUME + i];
        x = smear(r, in_range(x), SMEAR_1 + c, SMEAR_BACK_1, r->volume[SMEAR_VOLUME_1]);
        out[c] = smear(r, x, SMEAR_2 + c, SMEAR_BACK_2, r->volume[SMEAR_VOLUME_2]);
    }
    r->now = (r->now + 1) % REVERB_ROOM;
}

void reverb_mix(Reverb *r, const float *in, float *out, int count) {
    if (!r->memory)
        return;
    float slide = (r->gain - r->gain_now) / (float)count;
    for (int i = 0; i < count; i++) {
        float made[2] = {0, 0}, heard[2];
        for (int c = 0; c < 2; c++)
            r->in[c][r->at] = in[2 * i + c];
        int oldest = (r->at + 1) % REVERB_TAPS;
        r->half = !r->half;
        if (r->half) {
            heard[0] = filtered(r->in[0], oldest);
            heard[1] = filtered(r->in[1], oldest);
            room_step(r, heard, made);
        }
        r->gain_now += slide;
        for (int c = 0; c < 2; c++) {
            r->out[c][r->at] = made[c] * 2;          // every other one is nothing, so each counts twice
            out[2 * i + c] += filtered(r->out[c], oldest) * r->gain_now;
        }
        r->at = oldest;
    }
    r->gain_now = r->gain;
}
