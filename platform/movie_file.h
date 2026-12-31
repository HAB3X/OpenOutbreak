// Takes the video out of a movie file (.sfd, CRI's Sofdec): an MPEG-1 system stream, ISO/IEC 11172-1. That is a row of packets of at
// most 2,048 bytes, each with a header; packets that are not video hold notes for CRI's library or fill the file up.
#pragma once

#include "mpeg_video.h"

typedef struct MovieFile {
    ByteSource source;
    void *context;
    uint8_t buffer[1 << 16];
    size_t have, at;
    size_t video_left;         // of the present packet
    bool ended;
} MovieFile;

void movie_file_start(MovieFile *file, ByteSource source, void *context);
// A ByteSource with a MovieFile as its context: the video alone.
size_t movie_file_video(void *file, uint8_t *to, size_t size);
