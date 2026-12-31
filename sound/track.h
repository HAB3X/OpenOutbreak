// One ADX file as it is played: its samples in order, round its loop when it has one. The file is in memory, and may still be on its
// way from the disc: `loaded` says how much is there.
#pragma once

#include "adx.h"

typedef enum { TRACK_SAMPLE, TRACK_WAITS, TRACK_ENDS } TrackStep;

typedef struct Track {
    AdxHeader header;
    const uint8_t *data;
    uint32_t size, loaded;
    uint32_t at, sample;             // of the next block: its place in the file, and its first sample's number
    AdxHistory history, at_loop_start;
    bool been_round;
    int16_t block[ADX_MOST_CHANNELS][ADX_BLOCK_SAMPLES];
    int have, used;                  // samples in `block`
} Track;

void track_start(Track *track, const AdxHeader *header, const uint8_t *data, uint32_t size);
// The next sample, left and right. A sound of one channel has it on both sides.
TrackStep track_next(Track *track, int16_t sample[2]);
