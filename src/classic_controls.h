// The control schemes: the Controls tab's "Control scheme" row. Classic (PS2) sets the camera, aiming and frame-rate rows to how the PS2
// game had them; Modern sets them to the mouse-look camera with W A S D moving her the way it looks; Custom is the player's own rows
// (src/classic_controls.cpp). The row is derived from those rows, so it shows a scheme exactly while they all stand at it.
#pragma once

namespace ClassicControls
{
// The Controls tab's row, added once before the game starts, after the rows it sets exist: they are looked up here
void AddSettings();
}
