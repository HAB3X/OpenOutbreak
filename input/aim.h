// Aiming with the mouse. The character turns by the mouse's motion, exactly and at once, whichever way the camera looks. Up and down the
// game knows three heights, high, level and low: the mouse moves between them.
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct Aim {
    int32_t turn;                // to the right; 0x10000 is a full turn, as the game counts
    int32_t height;              // 1 high, 0 level, -1 low
} Aim;

// How much further a motion of this step aims: 1, or more for a quick one when the player wants that.
float aim_gain(float across, float down);

// Once a step of play. `across` and `down` are the mouse's motion since the last step, in the screen's dots.
// `held`: the player holds the weapon ready. `still`: the game holds it so, and turns with it; during a shot it does not. The height stays
// where the player points as long as it is held, as it does on the PS2 while the stick is held.
Aim aim_step(bool held, bool still, float across, float down);
