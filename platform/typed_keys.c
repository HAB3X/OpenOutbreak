// The PS2's USB keyboard, which the game reads for typing. One is always connected, as at any PC. What it is told (its layout, its lights) is
// taken; the layout does not matter, because input/typing.c finds each letter's key.
#include "port.h"

#include "../input/typing.h"

#include <string.h>

enum { MOST_KEYBOARDS = 2, KEYBOARD_INFO_SIZE = 16, MOST_KEYS = 62 };

// What one read gives
typedef struct KeyboardRead {
    uint32_t lights, modifiers, count;
    uint16_t keys[MOST_KEYS];
} KeyboardRead;

int32_t GAME_CALL g_sceUsbKbInit(uint32_t most) {
    int32_t keyboards = MOST_KEYBOARDS;
    memcpy(game_pointer(most), &keyboards, sizeof keyboards);
    return 0;
}

int32_t GAME_CALL g_sceUsbKbGetInfo(uint32_t info) {
    static const int32_t connected[] = {MOST_KEYBOARDS, 1};      // then one byte for each keyboard: 1 when it is there
    uint8_t *out = game_pointer(info);
    memset(out, 0, KEYBOARD_INFO_SIZE);
    memcpy(out, connected, sizeof connected);
    out[sizeof connected] = 1;
    return 0;
}

int32_t GAME_CALL g_sceUsbKbSync(int32_t mode, uint32_t result) {
    (void)mode;
    memset(game_pointer(result), 0, 4);
    return 0;
}

int32_t GAME_CALL g_sceUsbKbRead(int32_t keyboard, uint32_t data) {
    (void)keyboard;
    TypedKey key = typing_next();
    KeyboardRead read = {.modifiers = key.modifiers, .count = key.key != 0, .keys = {key.key}};
    memcpy(game_pointer(data), &read, sizeof read);
    return 0;
}
