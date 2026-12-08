// The saves, from the game's own settings (a "Saves" tab): profiles (separate sets of memory cards, chosen at the next start), a backup
// at any time, the newest backup put back (from the main menu only), and a PCSX2 card brought in from the settings folder's import
// folder. The card images are the runtime's (iop/mc2.cpp: port0.ps2, 8 MB with its spare bytes, written a page at a time and
// flushed), so a copy of the file is a whole card; the automatic backups the runtime makes at each start are in the same backups folder.
#pragma once

#include "ps2/runtime.h"

#include <vector>

namespace Saves
{
// The rows (the profile, the last action's report), added once before the game starts
void AddSettings();
// The actions (back up now, restore, import), added to the game's list
void AddActions(std::vector<Ps2GameAction>& actions);
}
