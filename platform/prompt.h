// What a prompt shows: which key or button does a thing now, and by what name or sign. How it is drawn is drawing/prompt_signs.c's.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// The looks a player can choose from, by the names of the settings file.
typedef enum { PROMPTS_BRACKETS, PROMPTS_KEYS, PROMPTS_ROUND, PROMPT_LOOKS } PromptLook;
extern const char *const prompt_look_names[PROMPT_LOOKS];

typedef enum {
    SIGN_NONE, SIGN_UP, SIGN_LEFT, SIGN_RIGHT, SIGN_DOWN,
    SIGN_SQUARE, SIGN_CIRCLE, SIGN_CROSS, SIGN_TRIANGLE,     // only on a PlayStation controller
} PromptSign;

typedef struct Prompt {
    PromptSign sign;
    char words[24];                  // when there is no sign; before an arrow: what turns that way, "Wheel"
} Prompt;

// `name` is a prompt as the tables write it, without { }: a button of the original controller as it is in menus (circle), on another kind of
// screen (play:circle, map:cross), or one of the player's actions (attack: input/actions.c). `shorter` takes the short names of keys.
// False when no such name is known.
bool prompt_find(const char *name, bool shorter, Prompt *prompt);
// The name a key or button goes by in a prompt.
Prompt prompt_of_source(uint16_t source, bool shorter);
// Another number each time prompts may look different: another device, another look.
uint32_t prompts_version(void);

// Writes a prompt into a line of text: letters, or codes that stand for its picture (drawing/prompt_letters.c). `look` is
// settings.prompts, or another one for a sample. Answers the length.
int prompt_in_text(const char *name, PromptLook look, char *to, size_t room);
