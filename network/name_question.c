#include "name_question.h"

#include <string.h>
#include <strings.h>

enum { HEAD = 12, PART_MOST = 63, OTHER_NAMES_MOST = 8 };
enum { ADDRESS_OF = 1, OTHER_NAME_OF = 5, INTERNET = 1 };                    // the kinds of record that count here
enum { IS_ANSWER = 0x80, KIND_OF_QUESTION = 0x78, CUT_SHORT = 0x02, HOW_IT_WENT = 0x0F };

static int32_t two_bytes(const uint8_t *at) { return at[0] << 8 | at[1]; }

static bool is_letter_of_a_name(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_'; }

// ---- Asking -----------------------------------------------------------------------------------------------------------------------------------------------------

int32_t name_question_write(uint8_t to[QUESTION_ROOM], uint16_t number, const char *name) {
    static const uint8_t please[] = {1, 0, 0, 1, 0, 0, 0, 0, 0, 0};         // "find it out for me", and: one question
    int32_t used = HEAD;
    if (!name[0] || strlen(name) > NAME_MOST)
        return 0;
    to[0] = (uint8_t)(number >> 8), to[1] = (uint8_t)number;
    memcpy(to + 2, please, sizeof please);
    // www.a.jp goes as 3 www 1 a 2 jp 0: each part with its length before it
    for (;;) {
        int32_t part = 0;
        while (is_letter_of_a_name(name[part]))
            part++;
        if (part == 0 || part > PART_MOST || (name[part] && name[part] != '.'))
            return 0;
        to[used++] = (uint8_t)part;
        memcpy(to + used, name, (size_t)part);
        used += part;
        if (!name[part])
            break;
        name += part + 1;
    }
    memcpy(to + used, (const uint8_t[]){0, 0, ADDRESS_OF, 0, INTERNET}, 5);
    return used + 5;
}

// ---- Reading the answer -----------------------------------------------------------------------------------------------------------------------------------------

typedef struct Message { const uint8_t *bytes; int32_t size; } Message;

// Reads the name at `at` and answers where the message goes on behind it, 0 when it is broken. A name may end in "the rest stands further up there". Each such
// step has to lead further up than all before it, so it cannot go round in circles.
static int32_t read_name(Message m, int32_t at, char name[NAME_MOST + 1]) {
    int32_t used = 0, behind = 0, highest = at;
    for (;;) {
        if (at >= m.size)
            return 0;
        int32_t part = m.bytes[at];
        if (part >= 0xC0) {
            if (at + 2 > m.size)
                return 0;
            int32_t there = two_bytes(m.bytes + at) & 0x3FFF;
            if (!behind)
                behind = at + 2;
            if (there < HEAD || there >= highest)
                return 0;
            at = highest = there;
            continue;
        }
        if (part == 0)
            break;
        if (part > PART_MOST || at + 1 + part > m.size || used + part + (used > 0) > NAME_MOST)
            return 0;
        if (used)
            name[used++] = '.';
        for (int32_t i = 0; i < part; i++) {
            char c = (char)m.bytes[at + 1 + i];
            if (!is_letter_of_a_name(c))
                return 0;
            name[used++] = c;
        }
        at += 1 + part;
    }
    name[used] = '\0';
    return behind ? behind : at + 1;
}

typedef struct Record { char of[NAME_MOST + 1]; int32_t kind, at, size; } Record;

// The record at `at`; answers where the next one is, 0 when it is broken.
static int32_t read_record(Message m, int32_t at, Record *r) {
    enum { BETWEEN = 10 };                   // kind, network, how long it counts, size
    at = read_name(m, at, r->of);
    if (!at || at + BETWEEN > m.size)
        return 0;
    r->kind = two_bytes(m.bytes + at + 2) == INTERNET ? two_bytes(m.bytes + at) : 0;
    r->size = two_bytes(m.bytes + at + 8);
    r->at = at + BETWEEN;
    return r->at + r->size <= m.size ? r->at + r->size : 0;
}

NameAnswer name_answer_read(const uint8_t *bytes, int32_t size, uint16_t number, const char *name, uint32_t *host) {
    Message m = {bytes, size};
    char wanted[NAME_MOST + 1], other[NAME_MOST + 1];
    if (size < HEAD || size > QUESTION_ROOM || two_bytes(bytes) != number || !(bytes[2] & IS_ANSWER) || bytes[2] & (KIND_OF_QUESTION | CUT_SHORT) || two_bytes(bytes + 4) != 1)
        return NAME_NOT_OURS;
    int32_t records = read_name(m, HEAD, wanted), count = two_bytes(bytes + 6);
    if (!records || records + 4 > size || two_bytes(bytes + records) != ADDRESS_OF || two_bytes(bytes + records + 2) != INTERNET || strcasecmp(wanted, name) != 0)
        return NAME_NOT_OURS;
    if (bytes[3] & HOW_IT_WENT)
        return NAME_UNKNOWN;
    records += 4;
    // Either the name's address is there, or "that is another name for ...", and then we look for that one's.
    for (int32_t names = 0; names <= OTHER_NAMES_MOST; names++) {
        bool goes_on = false;
        for (int32_t i = 0, at = records; i < count; i++) {
            Record r;
            at = read_record(m, at, &r);
            if (!at)
                return NAME_NOT_OURS;
            if (strcasecmp(r.of, wanted) != 0)
                continue;
            if (r.kind == ADDRESS_OF && r.size == 4) {
                const uint8_t *a = bytes + r.at;
                *host = (uint32_t)a[0] << 24 | (uint32_t)a[1] << 16 | (uint32_t)a[2] << 8 | a[3];
                return NAME_FOUND;
            }
            if (r.kind == OTHER_NAME_OF && !goes_on) {
                if (read_name(m, r.at, other) != r.at + r.size)
                    return NAME_NOT_OURS;
                goes_on = true;
            }
        }
        if (!goes_on)
            break;
        memcpy(wanted, other, sizeof wanted);
    }
    return NAME_UNKNOWN;
}
