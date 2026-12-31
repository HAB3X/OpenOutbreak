#include "stream.h"

#include "groups.h"

#include <string.h>

enum { ONE = 1 << 16, TAIL = 64 };          // 64 samples: too short to hear as a fade, long enough not to click

static void open_file(Stream *s, const StreamFile *f) {
    track_start(&s->track, &f->header, f->data, f->size);
    s->track.loaded = f->loaded;
}

static void fade_out(Stream *s) {
    for (int c = 0; c < 2; c++)
        s->tail[c] = s->last[c];
    s->tail_left = TAIL;
    s->last[0] = s->last[1] = 0;
}

void stream_stop(Stream *s) {
    if (s->playing)
        fade_out(s);
    s->playing = false;
    s->next_count = 0;
}

void stream_start(Stream *s, const StreamFile *file) {
    stream_stop(s);
    open_file(s, file);
    s->playing = true;
    s->from = (Direction){0};
    s->finished = s->starved = 0;
    s->phase = 0;
    s->gain_now = -1;                       // the file starts at its volume, without a slide
    memset(s->before, 0, sizeof s->before);
    memset(s->after, 0, sizeof s->after);
}

bool stream_add(Stream *s, const StreamFile *file) {
    if (s->next_count == STREAM_NEXT)
        return false;
    s->next[s->next_count++] = *file;
    return true;
}

void stream_loaded(Stream *s, const uint8_t *data, uint32_t loaded) {
    if (s->track.data == data)
        s->track.loaded = loaded;
    for (int i = 0; i < s->next_count; i++)
        if (s->next[i].data == data)
            s->next[i].loaded = loaded;
}

void stream_pause(Stream *s, bool on) {
    if (on && !s->paused) {
        fade_out(s);
        s->gain_now = 0;                    // and slides back up when it goes on
    }
    s->paused = on;
}

// Moves on by one sample of the file.
static TrackStep advance(Stream *s) {
    int16_t sample[2];
    TrackStep step = track_next(&s->track, sample);
    while (step == TRACK_ENDS && s->next_count) {
        open_file(s, &s->next[0]);
        memmove(s->next, s->next + 1, (size_t)--s->next_count * sizeof *s->next);
        s->finished++;
        step = track_next(&s->track, sample);
    }
    if (step != TRACK_SAMPLE)
        return step;
    float left = sample[0], right = sample[1];
    if (s->mono && s->track.header.channels == 2)
        left = right = (left + right) * 0.7f;
    memcpy(s->before, s->after, sizeof s->before);
    s->after[0] = left / 32768.0f;
    s->after[1] = right / 32768.0f;
    return step;
}

static void mix_tail(Stream *s, float *out, int count) {
    for (int i = 0; i < count && s->tail_left; i++) {
        s->tail_left--;
        for (int c = 0; c < 2; c++)
            out[2 * i + c] += s->tail[c] * (float)s->tail_left / TAIL;
    }
}

void stream_mix(Stream *s, float *out, int count, float group) {
    mix_tail(s, out, count);
    if (!s->playing || s->paused)
        return;
    float target = s->gain * group;
    if (s->gain_now < 0)
        s->gain_now = target;
    float slide = (target - s->gain_now) / (float)count;
    uint32_t step_size = (uint32_t)((uint64_t)s->track.header.rate * ONE / SOUND_RATE);
    for (int i = 0; i < count; i++) {
        // Between two samples of the file a straight line, as the original's driver draws it.
        for (s->phase += step_size; s->phase >= ONE; s->phase -= ONE) {
            TrackStep step = advance(s);
            if (step == TRACK_SAMPLE)
                continue;
            fade_out(s);
            mix_tail(s, out + 2 * i, count - i);
            if (step == TRACK_ENDS) {
                s->playing = false;
                s->finished++;
            } else {
                s->starved += (uint32_t)(count - i);
                s->gain_now = 0;
                s->phase -= step_size;      // this sample is still to come
            }
            return;
        }
        s->gain_now += slide;
        for (int c = 0; c < 2; c++) {
            s->last[c] = (s->before[c] + (s->after[c] - s->before[c]) * (float)s->phase / ONE) * s->gain_now;
            out[2 * i + c] += s->last[c];
        }
    }
    s->gain_now = target;
}
