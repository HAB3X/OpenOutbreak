#include <math.h>
#include <string.h>

#include "around.h"

enum { LEFT, RIGHT, MIDDLE, BASS, BACK_LEFT, BACK_RIGHT, SIDE_LEFT, SIDE_RIGHT };
typedef struct Speaker { float angle; int channel; } Speaker;
// Where the loudspeakers stand by the usual advice (ITU-R BS.775), once round and back to the first
static const Speaker five[] = {{0, MIDDLE}, {30, RIGHT}, {110, BACK_RIGHT}, {250, BACK_LEFT}, {330, LEFT}, {360, MIDDLE}};
static const Speaker seven[] = {{0, MIDDLE}, {30, RIGHT}, {90, SIDE_RIGHT}, {145, BACK_RIGHT}, {215, BACK_LEFT}, {270, SIDE_LEFT}, {330, LEFT}, {360, MIDDLE}};

void around_gains(int channels, float angle, float gains[MOST_CHANNELS]) {
    static const float QUARTER_TURN = 1.57079633f, BOTH_SIDES = 1.41421356f;        // in stereo the middle plays on two loudspeakers at once
    const Speaker *s = channels == SURROUND_7_1 ? seven : five;
    memset(gains, 0, MOST_CHANNELS * sizeof *gains);
    while (angle > s[1].angle && s[1].angle < 360)
        s++;
    float part = (angle - s[0].angle) / (s[1].angle - s[0].angle) * QUARTER_TURN;
    gains[s[0].channel] = cosf(part) * BOTH_SIDES;
    gains[s[1].channel] += sinf(part) * BOTH_SIDES;
}

// Four loudspeakers behind share what two would play.
static float share(int channels) { return channels == SURROUND_7_1 ? 0.70710678f : 1; }

void around_behind(Behind *b, int channels, const float *in, float *out, int count) {
    static const float HALF = 0.5f, FOLLOWS = 0.6f;          // of the way to each new sample: tones above some 7,000 a second fade
    for (int i = 0; i < count; i++) {
        b->dulled += ((in[2 * i] - in[2 * i + 1]) * HALF - b->dulled) * FOLLOWS;
        float heard = b->late[b->at] * share(channels);
        b->late[b->at] = b->dulled;
        b->at = (b->at + 1) % BEHIND_DELAY;
        for (int c = BACK_LEFT; c < channels; c++)
            out[channels * i + c] += heard;
    }
}

void around_echo(int channels, const float *echo, float *out, int count) {
    static const float HALF = 0.5f;
    for (int i = 0; i < count; i++)
        for (int c = BACK_LEFT; c < channels; c++)
            out[channels * i + c] += echo[2 * i + (c - BACK_LEFT) % 2] * HALF * share(channels);
}
