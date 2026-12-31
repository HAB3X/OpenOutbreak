#include "track.h"

#include <string.h>

void track_start(Track *t, const AdxHeader *header, const uint8_t *data, uint32_t size) {
    memset(t, 0, sizeof *t);
    t->header = *header;
    t->data = data;
    t->size = size;
    t->at = header->data;
}

static TrackStep next_block(Track *t) {
    const AdxHeader *h = &t->header;
    uint32_t size = (uint32_t)(ADX_BLOCK * h->channels), end = h->loops ? h->loop_end : h->samples;
    if (h->loops && t->sample >= end) {
        // The block at the loop's start was made to follow the samples before it, so each round starts from those.
        t->history = t->at_loop_start;
        t->at = h->loop_data;
        t->sample = h->loop_start;
        t->been_round = true;
    }
    if (t->sample >= end || t->size - t->at < size)
        return TRACK_ENDS;
    if (t->loaded < t->at + size)
        return TRACK_WAITS;
    if (h->loops && t->sample == h->loop_start && !t->been_round)
        t->at_loop_start = t->history;
    if (!adx_decode(h, &t->history, t->data + t->at, t->block))
        return TRACK_ENDS;
    t->at += size;
    t->used = 0;
    t->have = end - t->sample < ADX_BLOCK_SAMPLES ? (int)(end - t->sample) : ADX_BLOCK_SAMPLES;
    t->sample += (uint32_t)t->have;
    return TRACK_SAMPLE;
}

TrackStep track_next(Track *t, int16_t sample[2]) {
    if (t->used == t->have) {
        TrackStep step = next_block(t);
        if (step != TRACK_SAMPLE)
            return step;
    }
    sample[0] = t->block[0][t->used];
    sample[1] = t->block[t->header.channels - 1][t->used];
    t->used++;
    return TRACK_SAMPLE;
}
