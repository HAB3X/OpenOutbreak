// Decodes MPEG-2 video of the kind the games' discs hold (docs/MOVIES.md): whole pictures, not half pictures of every other line, with
// colour at half the width and height. Written from the standard, ISO/IEC 13818-2; section numbers in the code are its own.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct MpegVideo MpegVideo;

// Gives up to `size` more bytes of a file or video; 0 at its end.
typedef size_t (*ByteSource)(void *context, uint8_t *to, size_t size);

typedef struct MpegPicture {
    int32_t width, height;
    int32_t kind;                      // 1 stands alone, 2 is built on the one before, 3 on the ones before and after
    const uint8_t *planes[3];          // Y, Cb, Cr; they stay as they are until the next call
    int32_t strides[3];
    uint32_t rate, rate_divisor;       // pictures a second: rate / rate_divisor
} MpegPicture;

// Never null: stops the program when there is no memory.
MpegVideo *mpeg_open(ByteSource source, void *context);
void mpeg_close(MpegVideo *video);

// The next picture in the order they are shown, or false at the end. Damaged places show the picture before them.
bool mpeg_next(MpegVideo *video, MpegPicture *picture);

// Damaged pieces so far.
uint32_t mpeg_faults(const MpegVideo *video);
// Why the video cannot be decoded at all, or null.
const char *mpeg_refusal(const MpegVideo *video);
