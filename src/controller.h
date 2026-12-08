// The gamepad's own features: the light bar of a DualSense or DualShock 4 coloured by the player's health (green, yellow, red). Other gamepads
// have no light and are left alone. Original keeps the controller's own colour.
#pragma once

namespace Controller
{
// The row (Controls: Controller), added once before the game starts
void AddSettings();
// Each of the game's frames: the light follows the health while the row says so
void Frame();
}
