#include "view.h"

#include <math.h>

#include "aim.h"
#include "controls.h"

static const float TURN = 65536.0f / 360;
static const float A_DOT = 0.06f;                       // degrees, at speed 100; the same as for aiming
static const float STICK_ACROSS = 6, STICK_DOWN = 4;    // degrees in a step, pushed all the way

static float left_across, left_down;                    // parts of a whole number, for the next step

static int32_t whole(float sum, float *left) {
    float all = sum + *left, now = roundf(all);
    *left = all - now;
    return (int32_t)now;
}

ViewTurn view_turn(float across, float down, float stick_across, float stick_down) {
    float gain = aim_gain(across, down), push = hypotf(stick_across, stick_down);
    // From the edge of the middle on it goes slowly, for a small correction
    float rest = (float)controls.stick_rest / 100;
    float stick = push > rest ? powf(fminf((push - rest) / (1 - rest), 1), 1.6f) / push * (float)controls.stick_speed / 100 : 0;
    float right = across * gain * A_DOT * (float)controls.mouse_speed / 100 + stick_across * stick * STICK_ACROSS;
    float lower = (down * gain * A_DOT * (float)controls.mouse_speed_up_down / 100 + stick_down * stick * STICK_DOWN) * (controls.mouse_upside_down ? -1 : 1);
    return (ViewTurn){whole(right * TURN, &left_across), whole(lower * TURN, &left_down)};
}
