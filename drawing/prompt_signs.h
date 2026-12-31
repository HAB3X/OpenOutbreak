// Draws a prompt in one of the looks, all put together from the disc's own signs and letters:
// brackets: the name in square brackets, in the letters around it. Keys: on the grey plate that the options screen has for SELECT.
// Round: on the dark round button behind the game's circle and cross. A PlayStation controller's signs are the disc's own in every look.
#pragma once

#include "../platform/prompt.h"
#include "lettering.h"

// Draws it with its left end at x and its middle at height y, or only measures it when `to` is null. Answers its width.
int32_t prompt_sign(Picture *to, int32_t x, int32_t y, const Prompt *prompt, PromptLook look, const WordStyle *style);
// Two arrows that belong together, as left and right: in brackets they share one pair.
int32_t prompt_arrow_pair(Picture *to, int32_t x, int32_t y, const Prompt *first, const Prompt *second, PromptLook look, const WordStyle *style);
