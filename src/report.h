// The help tab's problem report: one folder of what an issue needs (the log, the settings, the bindings, the profile, the versions), made at a press
// in the settings folder's reports folder. Nothing is sent anywhere: the player attaches the folder to an issue themselves.
#pragma once

#include "ps2/runtime.h"

#include <vector>

namespace Report
{
// The row that says what happened, added once before the game starts
void AddSettings();
// The action (make a problem report)
void AddActions(std::vector<Ps2GameAction>& actions);
}
