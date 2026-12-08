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
};

// A row added: its index for Choice (fails loudly past the capacity)
int Add(const Row& row);
// The row's choice now. Any thread
int Choice(int index);
// The choice a row starts with, and how many choices it has
int Initial(int index);
int ChoiceCount(int index);
// The row on a tab with that name (-1 when there is none), and the choice of a row with that label (-1 when there is none)
int Find(const char* tab, const char* name);
int ChoiceNamed(int index, const char* label);
// A row's choice set from the mods' side (its own write function called too), as a preset does
void Put(int index, int choice);
// The runtime's settings: `others` (another module's own) then every row added, in the order added
std::vector<Ps2GameSetting> Settings(const Ps2GameSetting* others, int otherCount);
}
