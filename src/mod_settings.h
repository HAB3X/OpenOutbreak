// The mods' rows in the PC settings (the game's OPTIONS): each a setting of the runtime's (ps2/runtime.h's Ps2GameSetting) whose choice is kept
// here, read by the mods on the game's side at any time. The runtime saves each choice in options.txt by its tab, name and
// label, and sets it again at the game's first vertical blank. Rows are added once, before the game starts.
#pragma once

#include "ps2/runtime.h"

#include <vector>

namespace ModSettings
{
struct Row
{
    const char* tab;
    const char* group;        // the heading it's under (NULL: the one before's)
    const char* name;
    const char* description;
    const char* const* choices; // ending with NULL
    int initial;              // the choice before the player makes one
    // A row whose value the game keeps itself (in its own memory and save): read and written here, and not saved with the others
    int (*read)() = nullptr;
    void (*write)(int) = nullptr;
    // Whether the row is on its page now (null: always). A hidden row is skipped by the settings screens, the cursor included, and its
    // heading goes with it when every row under the heading is hidden. For rows of a feature that has its own switch, and for a fold:
    // an "Advanced ...: Show/Hide" row whose value is the `visible` of the rows it folds (see AddFold)
    bool (*visible)() = nullptr;
    // A second tab the row is listed on too, sharing the one value (that listing is not saved of its own: the first is)
    const char* alsoTab = nullptr;
};

// The "Show"/"Hide" fold row: put it above the rows it folds and give those rows `visible` = its `Shown`. Returns its index
int AddFold(const char* tab, const char* group, const char* name, const char* description, bool (*visible)() = nullptr,
            const char* alsoTab = nullptr);
// Whether a fold row (by its index) is on Show
bool Shown(int fold);

// Whether the rows of features the owner has parked (the extra characters, the costume picker) are offered: only in a test run that
// sets BH_PARKED, never to a player. Their code stays built so nothing is lost
bool ParkedOffered();

// A row added: its index for Choice (fails loudly past the capacity). The Original gate (src/original.h) holds it at the PS2 game's own
// value, which is `initial` unless OriginalIs says otherwise
int Add(const Row& row);
// A row the Original gate leaves alone: something a PC needs to play at all (keys, the window, volume, saves, language, online, the
// game's own options), not a change to how the game plays
int AddKept(const Row& row);
// The PS2 game's own value of a row whose `initial` is not it (a row that starts at this port's choice)
void OriginalIs(int index, int choice);
// While the gate is on, the rows it holds are also off their pages (they do nothing then), whatever their own `visible` says.
// The row's choice as it counts now: the player's own, or the PS2 game's value while the Original gate is on. What a feature reads. Any thread
int Choice(int index);
// The player's own choice whatever the gate says: what a screen shows and what is saved. Any thread
int Stored(int index);
// The choice a row starts with, and how many choices it has
int Initial(int index);
// How many rows have been added, and how many there is room for (more aborts the game)
int Count();
int Capacity();
int ChoiceCount(int index);
// The row on a tab with that name (-1 when there is none), and the choice of a row with that label (-1 when there is none)
int Find(const char* tab, const char* name);
int ChoiceNamed(int index, const char* label);
// A row's choice set from the mods' side (its own write function called too), as a preset does
void Put(int index, int choice);
// The runtime's settings: `others` (another module's own) then every row added, in the order added
std::vector<Ps2GameSetting> Settings(const Ps2GameSetting* others, int otherCount);
}
