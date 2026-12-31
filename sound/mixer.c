#include "mixer.h"

#include <string.h>

enum { AT_ONCE = 256 };                      // so many samples are made at a time, and a new volume is reached within them

void mixer_open(Mixer *m) {
    memset(m, 0, sizeof *m);
    pthread_mutex_init(&m->lock, NULL);
    driver_open(&m->driver);
    for (int i = 0; i < MIXER_STREAMS; i++)
        m->streams[i].gain = 1;
    for (int g = 0; g < GROUPS; g++)
        m->group_volume[g] = 1;
}

void mixer_close(Mixer *m) {
    driver_close(&m->driver);
    pthread_mutex_destroy(&m->lock);
}

void mixer_set_channels(Mixer *m, int channels) {
    pthread_mutex_lock(&m->lock);
    m->driver.synth.speakers = channels;
    memset(m->stream_around, 0, sizeof m->stream_around);
    memset(&m->behind, 0, sizeof m->behind);
    for (int i = 0; i < TALKERS; i++)
        memset(m->talkers[i].gains, 0, sizeof m->talkers[i].gains);
    pthread_mutex_unlock(&m->lock);
}

// A stream that has a place in the room comes from there. All others play in front, and what belongs behind of them is found in their sum.
static void mix_streams_around(Mixer *m, float *sum, int count, int channels) {
    float front[2 * AT_ONCE] = {0};
    for (int k = 0; k < MIXER_STREAMS; k++) {
        Stream *s = &m->streams[k];
        float group = m->group_volume[m->stream_group[k]], own[2 * AT_ONCE] = {0}, target[MOST_CHANNELS];
        if (!s->from.placed) {
            stream_mix(s, front, count, group);
            continue;
        }
        stream_mix(s, own, count, group);
        around_gains(channels, s->from.angle, target);
        for (int i = 0; i < count; i++)
            for (int c = 0; c < channels; c++) {
                m->stream_around[k][c] += (target[c] - m->stream_around[k][c]) / (float)(count - i);
                sum[channels * i + c] += (own[2 * i] + own[2 * i + 1]) / 2 * m->stream_around[k][c];
            }
    }
    for (int i = 0; i < count; i++)
        for (int c = 0; c < 2; c++)
            sum[channels * i + c] += front[2 * i + c];
    around_behind(&m->behind, channels, front, sum, count);
}

static int16_t in_16_bits(float x) {
    float v = x * 32768.0f;
    return v >= INT16_MAX ? INT16_MAX : v <= -INT16_MAX ? -INT16_MAX : (int16_t)(v < 0 ? v - 0.5f : v + 0.5f);
}

void mixer_make(Mixer *m, int16_t *out, int count) {
    const int channels = m->driver.synth.speakers;
    while (count > 0) {
        float sum[MOST_CHANNELS * AT_ONCE] = {0};
        int some = count < AT_ONCE ? count : AT_ONCE;
        pthread_mutex_lock(&m->lock);
        if (channels != PLAIN_STEREO)
            mix_streams_around(m, sum, some, channels);
        for (int i = 0; channels == PLAIN_STEREO && i < MIXER_STREAMS; i++)
            stream_mix(&m->streams[i], sum, some, m->group_volume[m->stream_group[i]]);
        driver_mix(&m->driver, m->group_volume, sum, some);
        for (int i = 0; i < TALKERS; i++)
            talker_mix(&m->talkers[i], channels, sum, some);
        m->made += (uint64_t)some;
        pthread_mutex_unlock(&m->lock);
        for (int i = 0; i < channels * some; i++)
            out[i] = in_16_bits(sum[i]);
        out += channels * some;
        count -= some;
    }
}
