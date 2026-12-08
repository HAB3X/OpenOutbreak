// The performance counter: how many pictures a second the game is showing and how many game updates it runs a second (30 as it was), and
// the time one picture takes; a switch in the Display tab, off by default. Drawn at the top right with the Hud (src/hud.h).
#pragma once

namespace PerfCounter
{
// The switch's row, and the drawing registered with the Hud
void AddSettings();
}
