#include "certificate_key.h"

#include <string.h>

// ---- SHA-256, as published (FIPS 180-4) -------------------------------------------------------------------------------------------------------------------------

static uint32_t turn(uint32_t x, int by) { return x >> by | x << (32 - by); }

static void take_block(uint32_t h[8], const uint8_t block[64]) {
    static const uint32_t k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74,
        0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d,
        0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e,
        0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5,
        0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t w[64], v[8];
    for (int i = 0; i < 16; i++)
        w[i] = (uint32_t)block[4 * i] << 24 | (uint32_t)block[4 * i + 1] << 16 | (uint32_t)block[4 * i + 2] << 8 | block[4 * i + 3];
    for (int i = 16; i < 64; i++)
        w[i] = w[i - 16] + (turn(w[i - 15], 7) ^ turn(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] + (turn(w[i - 2], 17) ^ turn(w[i - 2], 19) ^ w[i - 2] >> 10);
    memcpy(v, h, sizeof v);
    for (int i = 0; i < 64; i++) {
        uint32_t one = v[7] + (turn(v[4], 6) ^ turn(v[4], 11) ^ turn(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + k[i] + w[i];
        uint32_t two = (turn(v[0], 2) ^ turn(v[0], 13) ^ turn(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
        memmove(v + 1, v, 7 * sizeof v[0]);
        v[4] += one;
        v[0] = one + two;
    }
    for (int i = 0; i < 8; i++)
        h[i] += v[i];
}

void sha256(const uint8_t *bytes, int32_t size, uint8_t to[32]) {
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    uint8_t last[128] = {0};
    int32_t whole = size / 64 * 64, rest = size - whole, end = rest < 56 ? 64 : 128;
    for (int32_t at = 0; at < whole; at += 64)
        take_block(h, bytes + at);
    if (rest)
        memcpy(last, bytes + whole, (size_t)rest);
    last[rest] = 0x80;
    for (int i = 0; i < 8; i++)
        last[end - 1 - i] = (uint8_t)((uint64_t)size * 8 >> 8 * i);
    for (int32_t at = 0; at < end; at += 64)
        take_block(h, last + at);
    for (int i = 0; i < 32; i++)
        to[i] = (uint8_t)(h[i / 4] >> (24 - 8 * (i % 4)));
}

// ---- The key in a certificate -----------------------------------------------------------------------------------------------------------------------------------

// A certificate is boxes in boxes, each with a kind, a length and what it holds.
typedef struct Box { const uint8_t *start, *inside, *end; int kind; } Box;

static bool open_box(const uint8_t *at, const uint8_t *end, Box *box) {
    if (end - at < 2)
        return false;
    int32_t length = at[1], bytes = 0;
    if (length & 0x80) {
        bytes = length & 0x7F;
        if (bytes < 1 || bytes > 3 || end - at < 2 + bytes)
            return false;
        length = 0;
        for (int32_t i = 0; i < bytes; i++)
            length = length << 8 | at[2 + i];
    }
    if (length > end - at - 2 - bytes)
        return false;
    *box = (Box){at, at + 2 + bytes, at + 2 + bytes + length, at[0]};
    return true;
}

bool certificate_key(const uint8_t *certificate, int32_t size, KeyPrint *print) {
    enum { LIST = 0x30, VERSION = 0xA0, BEFORE_KEY = 5 };                    // before it: number, how it is signed, by whom, for how long, for whom
    Box whole, told, part;
    if (size <= 0 || !open_box(certificate, certificate + size, &whole) || whole.kind != LIST || !open_box(whole.inside, whole.end, &told) || told.kind != LIST ||
        !open_box(told.inside, told.end, &part))
        return false;
    for (int i = part.kind == VERSION ? -1 : 0; i < BEFORE_KEY; i++)
        if (!open_box(part.end, told.end, &part))
            return false;
    if (part.kind != LIST)
        return false;
    sha256(part.start, (int32_t)(part.end - part.start), print->bytes);
    return true;
}

// ---- In letters -------------------------------------------------------------------------------------------------------------------------------------------------

static const char letters_of[] = "0123456789ABCDEF";

void key_print_write(const KeyPrint *print, char to[PRINT_LETTERS + 1]) {
    for (int i = 0; i < PRINT_LETTERS; i++)
        to[i] = letters_of[print->bytes[i / 2] >> (i % 2 ? 0 : 4) & 15];
    to[PRINT_LETTERS] = '\0';
}

bool key_print_read(const char *letters, int32_t count, KeyPrint *print) {
    if (count != PRINT_LETTERS)
        return false;
    memset(print, 0, sizeof *print);
    for (int i = 0; i < PRINT_LETTERS; i++) {
        const char *found = letters[i] ? strchr(letters_of, letters[i]) : NULL;
        if (!found)
            return false;
        print->bytes[i / 2] = (uint8_t)(print->bytes[i / 2] << 4 | (found - letters_of));
    }
    return true;
}
