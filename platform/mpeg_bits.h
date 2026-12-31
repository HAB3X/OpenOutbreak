// Reads a piece of video bit by bit, highest bit first. Never reads outside the piece's memory: past the end come zeros.
#pragma once

#include <stddef.h>
#include <stdint.h>

enum { MPEG_PADDING = 8 };         // readable bytes that must follow every piece

typedef struct MpegBits {
    const uint8_t *data;
    size_t size, at;               // size in bytes, at in bits
} MpegBits;

// The next `count` bits, 1 to 24, without going on.
static inline uint32_t bits_peek(const MpegBits *bits, unsigned count) {
    size_t byte = bits->at >> 3;
    if (byte > bits->size)
        return 0;
    const uint8_t *p = bits->data + byte;
    uint32_t next = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
    return next << (bits->at & 7) >> (32 - count);
}

static inline void bits_skip(MpegBits *bits, unsigned count) { bits->at += count; }

static inline uint32_t bits_take(MpegBits *bits, unsigned count) {
    uint32_t value = bits_peek(bits, count);
    bits_skip(bits, count);
    return value;
}
