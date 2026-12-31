// Cuts a video into its pieces: headers and strips of the picture, each after a start mark of the bytes 0, 0, 1 and a kind.
#pragma once

#include "mpeg_bits.h"
#include "mpeg_video.h"

typedef struct MpegPieces {
    ByteSource source;
    void *context;
    uint8_t *buffer;
    size_t room, have, next;     // next: where the next piece's start mark is, or the end
    bool dry;                    // the source has no more
} MpegPieces;

void pieces_start(MpegPieces *pieces, ByteSource source, void *context);
void pieces_end(MpegPieces *pieces);
// The next piece and its kind, without the start mark; false at the end. It stays until the next call.
bool pieces_next(MpegPieces *pieces, uint8_t *kind, MpegBits *piece);
