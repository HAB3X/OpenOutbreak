// What a player types for the game's own keyboard. The game knows one keyboard, the Japanese one, by the numbers of its keys. So a letter is
// looked up there by what it is, not by which key made it: a player gets the letter that is printed on their own key, in every country.
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct TypedKey {
    uint8_t modifiers;           // as USB counts them: 1 Ctrl, 2 Shift, 4 Alt
    uint8_t key;                 // 0: none
} TypedKey;

// A key went down, or repeats. `character` is what it writes on the player's keyboard, 0 when it writes nothing; `source` is its place.
// Answers false when the Japanese keyboard has no such letter.
bool typing_key(uint16_t source, uint32_t character, bool shift, bool ctrl);
// Once each time the game reads its keyboard. It takes a key for new only when it changes, so two equal ones have a pause between them.
TypedKey typing_next(void);
void typing_forget(void);
// While one of our own lines is written, each key goes there as it is, and not to the game. NULL ends it.
void typing_pastes(const char *text);                      // into that line; without one nothing happens
bool typing_is_ours(void);
void typing_goes_to(void (*line)(uint16_t source, uint32_t character));
