#include "talkers.h"

#include <math.h>
#include <string.h>

enum { MIXER_RATE = 48000, THIRDS = MIXER_RATE / VOICE_RATE };
enum { NEW_WORD_AFTER = MIXER_RATE / 2, SIGN_STAYS = MIXER_RATE / 4 };      // after so long the numbers may begin anew; and so long the sign of a voice stays

void talker_take(Talker *v, const uint8_t packet[VOICE_PACKET], uint64_t now) {
    int16_t samples[VOICE_SAMPLES];
    bool goes_on = v->came && now - v->came < NEW_WORD_AFTER;
    if ((goes_on && (int8_t)(voice_number(packet) - v->number) <= 0) || !voice_decode(packet, samples))
        return;
    v->number = voice_number(packet);
    v->came = now ? now : 1;
    if (v->count > VOICE_TOO_LATE) {
        int too_many = v->count - VOICE_IN_HAND;
        v->next = (v->next + too_many) % VOICE_ROOM;
        v->count -= too_many;
    }
    for (int i = 0; i < VOICE_SAMPLES; i++)
        v->samples[(v->next + v->count++) % VOICE_ROOM] = (float)samples[i] / 32768;
}

bool talker_is_heard(const Talker *v, uint64_t now) { return v->came && now - v->came < SIGN_STAYS; }

static void loudspeakers(const Talker *v, int channels, float gains[MOST_CHANNELS]) {
    static const float QUARTER_TURN = 1.57079633f, BOTH = 1.41421356f, DEGREE = 0.0174532925f, WIDEST = 0.7f;       // no voice is on one side alone
    if (channels != PLAIN_STEREO) {
        around_gains(channels, v->from.placed ? v->from.angle : 0, gains);
    } else {
        float side = v->from.placed ? sinf(v->from.angle * DEGREE) * WIDEST : 0, part = (side + 1) / 2 * QUARTER_TURN;
        gains[0] = cosf(part) * BOTH;
        gains[1] = sinf(part) * BOTH;
    }
    for (int c = 0; c < channels; c++)
        gains[c] *= v->volume;
}

static float next_sample(Talker *v) {
    if (v->third == 0) {
        v->before = v->after;
        v->after = v->count ? v->samples[v->next] : 0;
        if (v->count) {
            v->next = (v->next + 1) % VOICE_ROOM;
            v->count--;
        }
    }
    float sample = v->before + (v->after - v->before) * (float)v->third / THIRDS;
    v->third = (v->third + 1) % THIRDS;
    return sample;
}

void talker_mix(Talker *v, int channels, float *sum, int count) {
    static const float SOFTLY = 1.0f / 64, FOLLOWS = 0.002f;     // of the way for each sample: a new place is reached within some hundredths of a second
    enum { LAST = 80 };                      // with so few left it dies away
    float wanted[MOST_CHANNELS];
    if (!v->plays) {
        v->waited = v->count ? v->waited + count : 0;
        if (v->waited < VOICE_IN_HAND * THIRDS && v->count < VOICE_IN_HAND)
            return;
        v->plays = true;
    }
    loudspeakers(v, channels, wanted);
    for (int i = 0; i < count; i++) {
        v->swell += ((v->count > LAST ? 1 : 0) - v->swell) * SOFTLY;
        float sample = next_sample(v) * v->swell;
        for (int c = 0; c < channels; c++) {
            v->gains[c] += (wanted[c] - v->gains[c]) * FOLLOWS;
            sum[channels * i + c] += sample * v->gains[c];
        }
    }
    if (!v->count) {
        v->plays = false;
        v->waited = 0;
        v->before = v->after = v->swell = 0;
    }
}
