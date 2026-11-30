// The tables a game's recompiled code gives the runtime, empty: for the runtime's tests, which run without a game
#include "ps2/recomp.h"

// The runtime's tables a game would give: none
extern "C" {
const Ps2FunctionEntry ps2_function_table[1] = {};
const u32 ps2_function_count = 0;
const Ps2OverlayFunction ps2_overlay_function_table[1] = {};
const u32 ps2_overlay_function_count = 0;
const Ps2Overlay ps2_overlays[1] = {};
const u32 ps2_overlay_count = 0;
}
