/* PHOTO MODE (pages/photo.c): the camera leaves the character and flies, while the game stands still behind the pause menu. */
#ifndef PORT_PLAY_PHOTO_H
#define PORT_PLAY_PHOTO_H

#include "common.h"

s32 photo_is_on(void);
void photo_place_camera(void);                  /* view.c, in place of the camera that a step is drawn with */
s32 photo_number(void);                         /* another one after each start and reset, for the pictures between two steps */

#endif
