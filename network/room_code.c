#include "room_code.h"

#include <stdio.h>
#include <string.h>

// Without I, L, O and U: nobody has to ask whether it is a one or a zero.
static const char letters[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
enum { BITS_EACH = 5, DOOR_BITS = 2, CHECK_BITS = 6 };

// So that a slip of the finger is not somebody else's address.
static uint32_t check_of(uint64_t value) {
    uint32_t sum = 0x2A;
    for (; value; value >>= 6)
        sum = (sum * 11 + (uint32_t)(value & 0x3F)) & 0x3F;
    return sum;
}

void room_code_write(Address at, char *code) {
    uint64_t value = (uint64_t)at.host << DOOR_BITS | ((at.port - FIRST_DOOR) & (DOORS - 1));
    value = value << CHECK_BITS | check_of(value);
    value ^= 0x5A3C96F1E7ull;                       // addresses at home begin alike; the codes need not
    for (int i = ROOM_CODE - 1; i >= 0; i--, value >>= BITS_EACH)
        code[i] = letters[value & 31];
    code[ROOM_CODE] = '\0';
}

static bool read_code(const char *text, Address *at) {
    uint64_t value = 0;
    int count = 0;
    for (; *text; text++) {
        char c = *text >= 'a' && *text <= 'z' ? (char)(*text - 32) : *text;
        if (c == ' ' || c == '-')
            continue;
        c = c == 'O' ? '0' : c == 'I' || c == 'L' ? '1' : c;
        const char *found = strchr(letters, c);
        if (!found || count++ == ROOM_CODE)
            return false;
        value = value << BITS_EACH | (uint64_t)(found - letters);
    }
    value ^= 0x5A3C96F1E7ull;
    uint64_t rest = value >> CHECK_BITS;
    if (count != ROOM_CODE || (value & ((1 << CHECK_BITS) - 1)) != check_of(rest))
        return false;
    *at = (Address){(uint32_t)(rest >> DOOR_BITS), (uint16_t)(FIRST_DOOR + (rest & (DOORS - 1)))};
    return true;
}

bool room_code_read(const char *text, Address *at) {
    char with_door[32];
    int end = address_read(text, at);
    if (end && !text[end])
        return true;
    snprintf(with_door, sizeof with_door, "%.20s:%d", text, FIRST_DOOR);
    end = address_read(with_door, at);
    return (end && !with_door[end]) || read_code(text, at);
}
