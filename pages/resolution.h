// Resolution in OPTIONS, DISPLAY: the sizes that suit the shape of the picture, with the screen's own before them and the player's own after them.
#pragma once

#include <stdint.h>

#include "../drawing/picture_settings.h"

const char *const *resolution_words(void);           // null at the end; the last is the player's own size
int32_t resolution_now(void);
void resolution_set(int32_t value);
void resolution_follow_shape(PictureShape before);   // the shape was changed: the size of the same height in the new one
void resolution_forget_choice(void);                 // the player's own was only looked at, and has no size yet
