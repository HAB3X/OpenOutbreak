#include "png_file.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// A growing file in memory. Deflate writes bits from the lowest up.
typedef struct Out { uint8_t *bytes; size_t count, room; uint64_t bits; int waiting; bool failed; } Out;

static void put_byte(Out *o, uint8_t byte) {
    if (o->count == o->room) {
        size_t room = o->room ? o->room * 2 : 1 << 20;
        uint8_t *bytes = realloc(o->bytes, room);
        if (!bytes) {
            o->failed = true;
            return;
        }
        o->bytes = bytes;
        o->room = room;
    }
    o->bytes[o->count++] = byte;
}

static void put_bits(Out *o, uint32_t bits, int count) {
    o->bits |= (uint64_t)bits << o->waiting;
    for (o->waiting += count; o->waiting >= 8; o->waiting -= 8, o->bits >>= 8)
        put_byte(o, (uint8_t)o->bits);
}

static void put_code(Out *o, uint32_t code, int length) {        // these go the other way round
    uint32_t turned = 0;
    for (int i = 0; i < length; i++)
        turned |= (code >> i & 1) << (length - 1 - i);
    put_bits(o, turned, length);
}

static void put_number(Out *o, uint32_t n) {
    for (int shift = 24; shift >= 0; shift -= 8)
        put_byte(o, (uint8_t)(n >> shift));
}

// Deflate's fixed codes (RFC 1951, 3.2.6)
static void put_symbol(Out *o, uint32_t s) {
    if (s < 144)
        put_code(o, 0x30 + s, 8);
    else if (s < 256)
        put_code(o, 0x190 + s - 144, 9);
    else if (s < 280)
        put_code(o, s - 256, 7);
    else
        put_code(o, 0xC0 + s - 280, 8);
}

// "The same `length` bytes as `back` bytes ago": a code for a range, and further bits for the place in it.
static void put_copy(Out *o, uint32_t length, uint32_t back) {
    uint32_t code = 0, from = 3, more = 0;
    while (code < 28 && length >= from + (1u << more)) {
        from += 1u << more;
        code++;
        more = code < 8 ? 0 : (code - 4) / 4;
    }
    if (length == 258)
        code = 28, more = 0, from = 258;
    put_symbol(o, 257 + code);
    put_bits(o, length - from, (int)more);
    code = 0, from = 1, more = 0;
    while (back >= from + (1u << more)) {
        from += 1u << more;
        code++;
        more = code < 4 ? 0 : (code - 2) / 2;
    }
    put_code(o, code, 5);
    put_bits(o, back - from, (int)more);
}

static void deflate(Out *o, const uint8_t *data, size_t size) {
    enum { PLACES = 1 << 15, FAR = 32768, LONGEST = 258 };
    static size_t seen[PLACES];                                  // where these three bytes were last, from 1
    memset(seen, 0, sizeof seen);
    put_bits(o, 3, 3);                                           // the only block, with the fixed codes
    for (size_t at = 0; at < size;) {
        uint32_t length = 0;
        size_t before = 0;
        if (at + 3 <= size) {
            uint32_t three = (uint32_t)data[at] | (uint32_t)data[at + 1] << 8 | (uint32_t)data[at + 2] << 16;
            size_t *last = &seen[three * 2654435761u >> 17];
            before = *last;
            *last = at + 1;
            if (before && at - (before - 1) <= FAR)
                while (length < LONGEST && at + length < size && data[before - 1 + length] == data[at + length])
                    length++;
        }
        if (length >= 4) {
            put_copy(o, length, (uint32_t)(at - (before - 1)));
            at += length;
        } else {
            put_symbol(o, data[at++]);
        }
    }
    put_symbol(o, 256);
    put_bits(o, 0, 7);                                           // fills the last byte
}

static uint32_t check_sum(const uint8_t *data, size_t size) {    // CRC-32
    uint32_t sum = 0xFFFFFFFF;
    for (size_t i = 0; i < size; i++) {
        sum ^= data[i];
        for (int k = 0; k < 8; k++)
            sum = sum >> 1 ^ (sum & 1 ? 0xEDB88320 : 0);
    }
    return ~sum;
}

static uint32_t adler(const uint8_t *data, size_t size) {
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < size; i++) {
        a = (a + data[i]) % 65521;
        b = (b + a) % 65521;
    }
    return b << 16 | a;
}

// Writes the length in front of what was put in since `from`, and the sum behind it. The name of the part comes first in it.
static void end_part(Out *o, size_t from) {
    if (o->failed)
        return;
    uint32_t length = (uint32_t)(o->count - from - 8);
    for (int i = 0; i < 4; i++)
        o->bytes[from + (size_t)i] = (uint8_t)(length >> (24 - 8 * i));
    put_number(o, check_sum(o->bytes + from + 4, o->count - from - 4));
}

static size_t begin_part(Out *o, const char *name) {
    size_t from = o->count;
    put_number(o, 0);
    for (int i = 0; i < 4; i++)
        put_byte(o, (uint8_t)name[i]);
    return from;
}

bool png_write(const char *path, const uint8_t *dots, int32_t width, int32_t height) {
    size_t line = (size_t)width * 3, size = (line + 1) * (size_t)height;
    uint8_t *lines = malloc(size);
    if (!lines)
        return false;
    // Each byte less the one above it: that repeats far more often than the colours do.
    for (int32_t y = 0; y < height; y++) {
        uint8_t *to = lines + (size_t)y * (line + 1);
        const uint8_t *from = dots + (size_t)y * line;
        *to++ = 2;
        for (size_t i = 0; i < line; i++)
            to[i] = (uint8_t)(from[i] - (y ? from[(ptrdiff_t)i - (ptrdiff_t)line] : 0));
    }
    Out o = {0};
    static const uint8_t BEGINS[] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    for (size_t i = 0; i < sizeof BEGINS; i++)
        put_byte(&o, BEGINS[i]);
    size_t part = begin_part(&o, "IHDR");
    put_number(&o, (uint32_t)width);
    put_number(&o, (uint32_t)height);
    static const uint8_t KIND[] = {8, 2, 0, 0, 0};               // 8 bits, red green blue
    for (size_t i = 0; i < sizeof KIND; i++)
        put_byte(&o, KIND[i]);
    end_part(&o, part);
    part = begin_part(&o, "IDAT");
    put_byte(&o, 0x78);
    put_byte(&o, 0x01);
    deflate(&o, lines, size);
    put_number(&o, adler(lines, size));
    end_part(&o, part);
    end_part(&o, begin_part(&o, "IEND"));
    free(lines);
    FILE *file = o.failed ? NULL : fopen(path, "wb");
    bool good = file && fwrite(o.bytes, 1, o.count, file) == o.count;
    good &= file && fclose(file) == 0;
    free(o.bytes);
    return good;
}
