// Named rule sets, kept for the player: the Difficulty screen's Custom numbers (Rules::Snapshot) saved under a name and put back from a
// "Rule set" row. They are in rulesets.txt in the settings folder, so they are the player's own (a profile with its own settings folder has its
// own sets). A button and a key in the foot of the Custom screen save the numbers as a set (asking for its name in a box of the game's own look)
// and delete the set shown; src/native_settings.cpp draws both.
#pragma once

#include <string>

namespace RuleSets
{
constexpr int Slots = 8;
constexpr int NameMax = 16;

// The "Rule set" row and the screen's two buttons, added once before the game starts
void AddSettings();
// The settings folder is known: the sets are read from it
void Load(const char* folder);

// A name that can be a set's (letters, digits, spaces, dot, dash, underscore; no space at either end), "" when it can, else what is wrong
std::string Check(const std::string& name);
// The numbers now kept under `name` (a set of that name is replaced; a new name takes a free slot); false with `problem` when it cannot be
bool SaveCurrent(const std::string& name, std::string& problem);
// The slot holding the numbers now (-1: none does), its name, and the set removed
int Matching();
std::string NameOf(int slot);
void Delete(int slot);
}
