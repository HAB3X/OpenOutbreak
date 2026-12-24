// The saves, from the game's own settings (a "Saves" tab): profiles (separate sets of saves, chosen at the next start), a backup at
// any time, the newest backup put back, and a PCSX2 card brought in from the settings folder's import folder.
//
// Saves are kept one of two ways (the "Keep saves as" row; the first is the original's and the default):
//  - PS2 memory card: the runtime's card image (iop/mc2.cpp: port0.ps2 in the profile's memory card folder, 8 MB with its spare
//    bytes), which the runtime backs up at each start.
//  - Save files: one plain file a save (save_file.h) in a folder a game and profile (save_slots.h), as many as the player likes,
//    in a folder the player picks. The game's own save code still talks to a memory card: the slot being played is laid out as a
//    card image for it when the game starts, and what the game writes there is taken back out into the slot's file (written
//    safely) once the game has finished writing. The first time, the saves on the profile's card image are copied into a slot; the
//    card image is never changed.
// Saves work the same in a Classic (PS2) scenario: these rows are kept by the Original gate.
#pragma once

#include "ps2/runtime.h"

#include <vector>

namespace Saves
{
// Which game this is ("file1" or "file2"), before anything else here
void Use(const char* game);
// The rows (the profile, how saves are kept, the slot, the folder, the last action's report), added once before the game starts
void AddSettings();
// The actions (back up now, restore, import, new slot, copy, write as a card), added to the game's list
void AddActions(std::vector<Ps2GameAction>& actions);
// Each frame: the game's finished card writes taken into the slot's file
void Frame();
}
