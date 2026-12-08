// The Language setting: English (the text and pictures translated, with this port's fixes to the game's data: the English patch the
// launcher makes from the player's disc, kept in the settings folder as english.patch) or Japanese (the disc as it is). Chosen in
// the Language tab; it takes effect the next time the game starts, which lays the patch over the disc when English is chosen.
#pragma once

namespace Language
{
// The row (before Mods::Install collects the rows)
void AddSettings();
// The settings folder is known, as the game starts: english.patch's path when English is chosen and the patch is there, else NULL
const char* Patch(const char* settingsDir);
}
