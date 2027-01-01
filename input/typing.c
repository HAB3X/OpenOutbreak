#include "typing.h"

#include <string.h>

enum { MOST_WAITING = 32, CTRL = 1, SHIFT = 2, FIRST_LETTER = 4, FIRST_DIGIT = 30 };

// The signs of the Japanese keyboard, from key 45 on, without and with Shift; a space where a key writes nothing.
enum { FIRST_SIGN = 45, YEN_KEY = 137, RO_KEY = 135 };
static const char signs[] = "-^@[ ];: ,./", shifted_signs[] = "=~`{ }+* <>?", shifted_digits[] = "!\"#$%&'()";

static TypedKey waiting[MOST_WAITING], last;
static unsigned first, count;

static bool find(const char *all, uint32_t character, int from, bool shift, TypedKey *out) {
    const char *at = character > ' ' && character < 0x7F ? strchr(all, (int)character) : NULL;
    if (at)
        *out = (TypedKey){shift ? SHIFT : 0, (uint8_t)(from + (at - all))};
    return at != NULL;
}

static bool key_of(uint32_t c, TypedKey *out) {
    if (c >= 'a' && c <= 'z')
        *out = (TypedKey){0, (uint8_t)(FIRST_LETTER + c - 'a')};
    else if (c >= 'A' && c <= 'Z')
        *out = (TypedKey){SHIFT, (uint8_t)(FIRST_LETTER + c - 'A')};
    else if (c >= '0' && c <= '9')
        *out = (TypedKey){0, (uint8_t)(FIRST_DIGIT + (c == '0' ? 9 : c - '1'))};
    else if (c == '\\' || c == 0xA5)                      // the yen sign has this number in the game's letters
        *out = (TypedKey){0, YEN_KEY};
    else if (c == '|')
        *out = (TypedKey){SHIFT, YEN_KEY};
    else if (c == '_')
        *out = (TypedKey){SHIFT, RO_KEY};
    else
        return find(signs, c, FIRST_SIGN, false, out) || find(shifted_signs, c, FIRST_SIGN, true, out) ||
               find(shifted_digits, c, FIRST_DIGIT, true, out);
    return true;
}

// Keys that do something and write nothing are the same on every keyboard: Enter to Space, Caps Lock to F12, Home to the arrows, and the
// Japanese keys for turning letters into others.
static bool does_something(uint16_t key) {
    return (key >= 40 && key <= 44) || (key >= 57 && key <= 69) || (key >= 74 && key <= 82) || (key >= 135 && key <= 139);
}

static void (*our_line)(uint16_t source, uint32_t character);
void typing_goes_to(void (*line)(uint16_t source, uint32_t character)) { our_line = line; }

bool typing_is_ours(void) { return our_line != NULL; }

// An end of line ends it: a copied line often has one behind it, and nobody wants that in a password.
void typing_pastes(const char *text) {
    for (; our_line && *text && *text != '\r' && *text != '\n'; text++)
        our_line(0, (unsigned char)*text);
}

bool typing_key(uint16_t source, uint32_t character, bool shift, bool ctrl) {
    if (our_line) {
        our_line(source, ctrl ? 0 : character);
        return true;
    }
    TypedKey key;
    if (does_something(source))
        key = (TypedKey){(uint8_t)((shift ? SHIFT : 0) | (ctrl ? CTRL : 0)), (uint8_t)source};
    else if (ctrl || !key_of(character, &key))
        return false;
    if (count < MOST_WAITING)
        waiting[(first + count++) % MOST_WAITING] = key;
    return true;
}

TypedKey typing_next(void) {
    TypedKey none = {0, 0};
    if (!count || waiting[first].key == last.key) {
        last = none;
        return none;
    }
    last = waiting[first];
    first = (first + 1) % MOST_WAITING;
    count--;
    return last;
}

void typing_forget(void) { count = 0; }
