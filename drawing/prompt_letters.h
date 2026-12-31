// Prompts inside the game's own lines of text. The game writes a line letter by letter, so a prompt that is a picture is cut into pieces as
// wide as a Japanese letter, and each piece stands in the line as a letter whose number the game's font leaves empty.
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "../platform/prompt.h"
#include "graphics.h"
#include "letters.h"

// Writes the letters for this prompt. Answers how many bytes.
int prompt_letters(const Prompt *prompt, PromptLook look, char *to, size_t room);

bool is_prompt_letter(uint32_t number);
// The texture with the pieces, and where this one begins in it.
GraphicsTexture *prompt_letter_texture(const Graphics *graphics, uint32_t number, float *s, float *t);
