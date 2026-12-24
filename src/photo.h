// Photo mode: the game stops, the camera comes off its rail and flies free, the text over the picture can be hidden, and the picture
// is saved to the Pictures folder. It is started from the game's own pause menu (the pause settings' Comfort tab, "Start photo
// mode"), never by a hidden key; its keys are rows of the Controls tab under "Photo mode" and can be rebound. Single play only (a
// shared online world cannot be stopped), and never in a scenario played as the untouched game (src/original.h).
//
// How it is put together, so nothing here is a second copy of something else:
//   - the world stops through the status screen's pause (src/comfort_pause.cpp asks Active)
//   - the camera is held through the Modern camera's Hold (src/modern_camera.h), as an RE4 object's own camera is
//   - the free camera's geometry is src/photo_camera.h (pure, tested on its own)
//   - the picture is saved by the runtime (ps2_screenshot) into the screenshot key's folder (Comfort::NewPicturePath)
//   - the lines saying which key does what are drawn with the game's font and boxes (src/hud.h)
#pragma once

#include "ps2/recomp.h"
#include "ps2/runtime.h"

#include <vector>

namespace Photo
{
// The Comfort tab's rows (once, before the game starts), and the button that starts photo mode
void AddSettings();
void AddActions(std::vector<Ps2GameAction>& actions);

// Whether photo mode is on now. Any thread (the controls' mode is asked on the window's thread)
bool Active();
// Whether the game's own text over the picture (the subtitles) is to be left out now: the player hid it, or a picture is being taken
bool HidesText();

// Once a game frame, at its end and before the Modern camera's frame (src/mods.cpp): starts photo mode when it was asked for and
// the pause menu has closed, then moves the camera by the player's input, takes the picture, and leaves when asked
void Frame(Ps2Cpu* c);
}
