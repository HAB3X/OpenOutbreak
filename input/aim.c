#include "aim.h"

#include <math.h>

#include "controls.h"

static const float TURN_A_DOT = 65536.0f / 360 * 0.06f;         // at speed 100: 1500 dots are a quarter turn
static const float DOTS_TO_HIGH = 160;                          // from level, at speed 100
static const float HIGH = 1, LEVEL_AGAIN = 0.6f, MOST = 1.4f;   // apart, so that a still hand does not switch to and fro

static bool aimed;
static float left_over, tilt;                                   // part of a turn's unit; how high, HIGH is high
static int32_t height;

float aim_gain(float across, float down) {
    static const float SLOW = 8, QUICK = 60, MOST_GAIN = 2.5f;          // dots in a step: a careful hand, and one that swings round
    if (!controls.mouse_acceleration)
        return 1;
    float part = (hypotf(across, down) - SLOW) / (QUICK - SLOW);
    return 1 + (MOST_GAIN - 1) * fminf(fmaxf(part, 0), 1);
}

Aim aim_step(bool held, bool still, float across, float down) {
    // What the mouse did before the weapon was up does not count, nor does anything after
    if (!held || !aimed) {
        aimed = held && still;
        left_over = tilt = 0;
        height = 0;
        return (Aim){0, 0};
    }
    if (!still)
        return (Aim){0, height};
    float gain = aim_gain(across, down);
    across *= gain;
    down *= gain;
    // The part too small for the game's whole numbers is kept for the next step: a slow hand turns as far as a quick one
    float turn = across * TURN_A_DOT * (float)controls.mouse_speed / 100 + left_over;
    float whole = roundf(turn);
    left_over = turn - whole;

    float up = (controls.mouse_upside_down ? down : -down) * (float)controls.mouse_speed_up_down / 100 / DOTS_TO_HIGH;
    tilt = fminf(fmaxf(tilt + up, -MOST), MOST);
    if (fabsf(tilt) >= HIGH)
        height = tilt > 0 ? 1 : -1;
    else if (fabsf(tilt) < LEVEL_AGAIN || (tilt > 0) != (height > 0))
        height = 0;
    return (Aim){(int32_t)whole, height};
}
