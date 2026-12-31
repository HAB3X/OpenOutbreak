// The code words of MPEG-2 video (ISO/IEC 13818-2, annex B): short bit patterns for common values, long ones for rare ones.
#pragma once

#include "mpeg_bits.h"

// What a macroblock (a square of 16 by 16 dots) brings with it
enum { MB_INTRA = 1, MB_PATTERN = 2, MB_BACKWARD = 4, MB_FORWARD = 8, MB_QUANTISER = 16 };
enum { INCREMENT_ESCAPE = 34 };                 // macroblock address: add 33 and read on
enum { RUN_END = 64, RUN_ESCAPE = 65 };         // in place of a run of zeros: the block ends; run and level follow as plain numbers

typedef struct MpegCode {
    uint8_t length;           // in bits; 0: no code word starts this way
    uint8_t run;              // coefficients only: the zeros before this one
    int8_t value;
} MpegCode;

typedef struct MpegCodeTable {
    unsigned bits;            // the longest code word
    MpegCode codes[1 << 11];  // by the next `bits` bits
} MpegCodeTable;

// Coefficients have words of up to 16 bits. The long ones all start with 6 zeros, so two small tables do.
typedef struct MpegCoefficientTable {
    MpegCode common[1 << 10];   // by the first 10 of the next 16 bits
    MpegCode rare[1 << 10];     // by the last 10, when the first 6 are 0
} MpegCoefficientTable;

typedef struct MpegCodes {
    MpegCodeTable increment, kind[4], pattern, motion, luma_size, chroma_size;   // kind: by picture kind, 1 to 3
    MpegCoefficientTable intra, inter;
} MpegCodes;

const MpegCodes *mpeg_codes(void);

// The next word's entry, already passed over. Its length is 0 when the bits are no word.
static inline MpegCode code_take(MpegBits *bits, const MpegCodeTable *table) {
    MpegCode code = table->codes[bits_peek(bits, table->bits)];
    bits_skip(bits, code.length);
    return code;
}

static inline MpegCode coefficient_take(MpegBits *bits, const MpegCoefficientTable *table) {
    uint32_t next = bits_peek(bits, 16);
    MpegCode code = next < 1 << 10 ? table->rare[next] : table->common[next >> 6];
    bits_skip(bits, code.length);
    return code;
}
