// The run timer: the scenario's own time (the game's logic frames, 30 a second, so a pause or a slow computer does not count), drawn in a
// corner in the game's own look, from the moment a scenario's player exists. Off by default.
#pragma once

namespace RunTimer
{
// The row (Game settings: Tools), added once before the game starts
void AddSettings();
}
