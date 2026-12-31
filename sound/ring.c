#include "ring.h"

#include <string.h>

static int channels_of(const Ring *r) { return r->channels ? r->channels : PLAIN_STEREO; }

uint32_t ring_filled(const Ring *r) {
    // `read` first: were `written` older than it, the difference would be below 0.
    uint32_t read = atomic_load_explicit(&r->read, memory_order_acquire);
    return atomic_load_explicit(&r->written, memory_order_acquire) - read;
}

uint32_t ring_write(Ring *r, const int16_t *samples, uint32_t count) {
    uint32_t room = RING_ROOM - ring_filled(r), at = atomic_load_explicit(&r->written, memory_order_relaxed);
    const int channels = channels_of(r);
    count = count < room ? count : room;
    for (uint32_t i = 0; i < count; i++)
        memcpy(r->samples[(at + i) % RING_ROOM], samples + (uint32_t)channels * i, (size_t)channels * sizeof *samples);
    // Told only once the samples are in place, so the reader never sees half of one.
    atomic_store_explicit(&r->written, at + count, memory_order_release);
    return count;
}

void ring_read(Ring *r, int16_t *samples, uint32_t count) {
    uint32_t filled = ring_filled(r), at = atomic_load_explicit(&r->read, memory_order_relaxed);
    const int channels = channels_of(r);
    uint32_t got = count < filled ? count : filled;
    for (uint32_t i = 0; i < got; i++) {
        int fade = r->fade_in ? RING_FADE - r->fade_in-- : RING_FADE;
        for (int c = 0; c < channels; c++)
            samples[(uint32_t)channels * i + (uint32_t)c] = r->last[c] = (int16_t)(r->samples[(at + i) % RING_ROOM][c] * fade / RING_FADE);
    }
    atomic_store_explicit(&r->read, at + got, memory_order_release);
    if (got) {
        r->started = true;
        r->fade_out = RING_FADE;
    }
    if (got == count)
        return;
    // The silence before the first sample is no fault.
    if (r->started)
        atomic_fetch_add_explicit(&r->gaps, 1, memory_order_relaxed);
    for (uint32_t i = got; i < count; i++) {
        r->fade_out -= r->fade_out > 0;
        for (int c = 0; c < channels; c++)
            samples[(uint32_t)channels * i + (uint32_t)c] = (int16_t)(r->last[c] * r->fade_out / RING_FADE);
    }
    r->fade_in = RING_FADE;
}
