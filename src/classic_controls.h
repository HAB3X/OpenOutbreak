// The Classic (PS2) control scheme: a choice in the Controls tab that sets the camera, aiming and frame-rate rows to how the PS2 game had
// them (src/classic_controls.cpp). It is derived from those rows, so it shows Classic exactly while they all are.
#pragma once

namespace ClassicControls
{
// The Controls tab's row, added once before the game starts (after the rows it sets exist: they are looked up when first used)
void AddSettings();
}
