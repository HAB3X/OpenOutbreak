#include "mpeg_pieces.h"

#include <stdlib.h>
#include <string.h>

#include "port.h"

// The largest piece on the discs has under 64 KB. Anything longer than the most is cut there, so a damaged file cannot fill the memory.
enum { FIRST_ROOM = 1 << 18, MOST_ROOM = 1 << 22, MARK = 4 };

void pieces_start(MpegPieces *pieces, ByteSource source, void *context) {
    *pieces = (MpegPieces){.source = source, .context = context, .room = FIRST_ROOM, .buffer = malloc(FIRST_ROOM + MPEG_PADDING)};
    if (!pieces->buffer)
        stop_program("no memory for a movie");
}

void pieces_end(MpegPieces *pieces) { free(pieces->buffer); }

// Reads more behind what is there. The bytes from `next` on move to the front first.
static bool read_more(MpegPieces *p) {
    if (p->dry)
        return false;
    memmove(p->buffer, p->buffer + p->next, p->have - p->next);
    p->have -= p->next;
    p->next = 0;
    if (p->have == p->room) {
        if (p->room == MOST_ROOM)
            return false;
        uint8_t *larger = realloc(p->buffer, p->room * 2 + MPEG_PADDING);
        if (!larger)
            stop_program("no memory for a movie");
        p->buffer = larger;
        p->room *= 2;
    }
    size_t got = p->source(p->context, p->buffer + p->have, p->room - p->have);
    p->dry = got == 0;
    p->have += got;
    memset(p->buffer + p->have, 0, MPEG_PADDING);
    return got != 0;
}

// The first start mark at or after `from`; what is there to the end when there is none. A mark cut off by the end does not count.
static size_t find_mark(const MpegPieces *p, size_t from) {
    while (from + MARK <= p->have) {
        const uint8_t *one = memchr(p->buffer + from + 2, 1, p->have - from - 3);
        if (!one)
            break;
        from = (size_t)(one - p->buffer) - 2;
        if (p->buffer[from] == 0 && p->buffer[from + 1] == 0)
            return from;
        from++;
    }
    return p->have;
}

bool pieces_next(MpegPieces *p, uint8_t *kind, MpegBits *piece) {
    size_t start, end;
    while ((start = find_mark(p, p->next)) == p->have) {
        // Nothing before the last 3 bytes can be part of a mark.
        p->next = p->have > MARK - 1 && p->have - (MARK - 1) > p->next ? p->have - (MARK - 1) : p->next;
        if (!read_more(p))
            return false;
    }
    p->next = start;
    while ((end = find_mark(p, p->next + MARK)) == p->have && read_more(p)) {}
    *kind = p->buffer[p->next + 3];
    *piece = (MpegBits){.data = p->buffer + p->next + MARK, .size = end - p->next - MARK};
    p->next = end;
    return true;
}
