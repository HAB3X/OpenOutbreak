// Plays ADX files: one, or several in a row without a gap. Volume changes slide, and a stop fades out in about a thousandth of a second.
#pragma once

#include "around.h"
#include "track.h"

enum { STREAM_NEXT = 16 };           // files waiting in a row, as many as CRI's library keeps

typedef struct StreamFile {
    AdxHeader header;
    const uint8_t *data;             // stays the caller's; not used after stream_stop, or once `finished` has counted it
    uint32_t size, loaded;
} StreamFile;

typedef struct Stream {
    bool playing, paused;
    bool mono;                       // both sides alike, as CRI's library makes them
    float gain;                      // as the game asks for it
    Direction from;                  // for whoever mixes it; a new start forgets it
    uint32_t starved;                // samples that were silent because the file was not there yet
    // The rest is this file's own.
    Track track;
    StreamFile next[STREAM_NEXT];
    int next_count;
    uint32_t finished;               // files played to their end or given up since the start
    uint32_t phase;                  // between `before` and `after`, in 1/65536
    float before[2], after[2];
    float gain_now, last[2];         // last: what was heard last
    float tail[2];                   // fading out after a stop
    int tail_left;
} Stream;

void stream_start(Stream *stream, const StreamFile *file);
bool stream_add(Stream *stream, const StreamFile *file);     // after the others; false when the row is full
void stream_loaded(Stream *stream, const uint8_t *data, uint32_t loaded);
void stream_stop(Stream *stream);
void stream_pause(Stream *stream, bool on);
// Adds `count` samples, left and right, to `out`, each times the stream's gain and `group`.
void stream_mix(Stream *stream, float *out, int count, float group);
