// The engine's numbers for how a new colour is joined with what is there.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "graphics.h"

// `number` is the engine's: the new colour's factor in bits 0 to 3, the old one's in 4 to 7, the way in 10 and 11 and "on" in 24.
// False when the engine has no such blend; what was set before then stays.
bool blend_from_engine(uint32_t number, Blend *blend);
// Which correction the shader makes for this blend.
BlendSum blend_sum(Blend blend);
