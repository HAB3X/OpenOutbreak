// What a player can add to the disc's game for comfort: the names, their values and what is chosen. Each is off at first, and then the game is the disc's.
// The game's side asks for them with port/play/comfort.h.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "comforts.h"

// The number of the chosen value, 0 for off. Always 0 in original mode.
int32_t comfort_now(Comfort which);

// For platform/settings.c, as drawing/picture_settings.h has them for the picture. Null, or false, when the name is not one of these.
const char *comfort_setting_values(const char *name);
const char *comfort_setting_now(const char *name);
bool comfort_setting(const char *name, const char *value);
