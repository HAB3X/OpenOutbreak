// Aiming at a pointer (port/play/pointer_aim.c does the game's part). The mouse stays in the window while the game is played, so the pointer is one of our
// own: it starts ahead of the character each time the weapon comes up, and cannot leave the picture.
#pragma once

#include "../input/aim.h"

// As aim_step, in its place. The turn is already done.
Aim pointer_aim(bool held, bool still, float across, float down);
