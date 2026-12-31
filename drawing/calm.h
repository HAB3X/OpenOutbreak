// Less Flashing: the light of a picture falls at once, but rises only slowly, in each part of it by itself. A shot, a stroke of lightning or an explosion lasts
// two steps or so, and hardly gets through; a lamp that stays on is as bright as ever a moment later. Only the brightness is held back: nothing of an older
// picture is mixed into the new one.
#pragma once

#include "graphics.h"

// So many steps of the game, or such a part of one, lie between the picture that comes next and the one before.
void calm_time_passes(float steps);
// The picture with its light held back; the picture itself when the player has not asked for it.
GraphicsTexture *calm_picture(const Graphics *graphics, GraphicsTexture *picture, int32_t width, int32_t height);
// A plain box over the whole screen, 0xAARRGGBB with 0x80 as full alpha: a white one becomes grey.
uint32_t calm_colour(uint32_t colour);
