#include "movie_file.h"

#include <string.h>

enum { PACK = 0xBA, END = 0xB9, FIRST_VIDEO = 0xE0 };       // kinds of packets, after the bytes 0, 0, 1
enum { PACK_HEADER = 12, LONGEST_HEADER = 6 + 16 + 2 + 10 };

void movie_file_start(MovieFile *f, ByteSource source, void *context) {
    f->source = source;
    f->context = context;
    f->have = f->at = f->video_left = 0;
    f->ended = false;
}

// Reads on until `count` bytes are there to look at; false when the file has no more.
static bool look_ahead(MovieFile *f, size_t count) {
    if (f->have - f->at >= count)
        return true;
    memmove(f->buffer, f->buffer + f->at, f->have - f->at);
    f->have -= f->at;
    f->at = 0;
    while (f->have < sizeof f->buffer) {
        size_t got = f->source(f->context, f->buffer + f->have, sizeof f->buffer - f->have);
        if (got == 0)
            break;
        f->have += got;
    }
    return f->have >= count;
}

static void skip(MovieFile *f, size_t count) {
    while (count && look_ahead(f, 1)) {
        size_t here = f->have - f->at < count ? f->have - f->at : count;
        f->at += here;
        count -= here;
    }
}

// The length of a video packet's own header, which starts after its 6 bytes of kind and size.
static size_t video_header(const uint8_t *p) {
    size_t at = 0;
    while (at < 16 && p[at] == 0xFF)       // filling
        at++;
    if (p[at] >> 6 == 1)                   // the buffer a player needs
        at += 2;
    // The times at which its picture is to be shown and decoded: both, one or none.
    return at + (p[at] >> 4 == 3 ? 10 : p[at] >> 4 == 2 ? 5 : 1);
}

// Goes on to the next video packet. After damage it looks for the next bytes that can start a packet.
static void find_video(MovieFile *f) {
    while (look_ahead(f, 4)) {
        const uint8_t *p = f->buffer + f->at;
        if (p[0] != 0 || p[1] != 0 || p[2] != 1 || p[3] < END) {
            f->at++;
        } else if (p[3] == END) {
            break;
        } else if (p[3] == PACK) {
            skip(f, PACK_HEADER);
        } else {
            bool whole = look_ahead(f, LONGEST_HEADER);
            p = f->buffer + f->at;
            if (!whole && f->have - f->at < 6)
                break;
            size_t size = (size_t)p[4] << 8 | p[5], header = whole && p[3] == FIRST_VIDEO ? video_header(p + 6) : size;
            if (header >= size) {              // nothing for us in it
                skip(f, 6 + size);
                continue;
            }
            skip(f, 6 + header);
            f->video_left = size - header;
            return;
        }
    }
    f->ended = true;
}

size_t movie_file_video(void *file, uint8_t *to, size_t size) {
    MovieFile *f = file;
    size_t given = 0;
    while (given < size && !f->ended) {
        if (f->video_left == 0) {
            find_video(f);
            continue;
        }
        if (!look_ahead(f, 1)) {
            f->ended = true;
            break;
        }
        size_t here = f->have - f->at;
        here = here < f->video_left ? here : f->video_left;
        here = here < size - given ? here : size - given;
        memcpy(to + given, f->buffer + f->at, here);
        f->at += here;
        f->video_left -= here;
        given += here;
    }
    return given;
}
