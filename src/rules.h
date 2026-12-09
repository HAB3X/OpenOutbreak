// The scenario rules: how hard a scenario is, as numbers the player can change, for the Custom level of the difficulty box. The game's
// own levels keep every number at the game's own. The rules act in single play only (online, the host's rules for everyone come
// from the online screens: Rules::Snapshot and Rules::Restore carry every row's choice as one list). The rows are in the
// Difficulty page's Custom settings (src/native_settings.cpp), grouped: the virus and damage, the enemies, the items, the level.
// The game's code is changed in src/rules_hooks.cpp (what each rule hooks is written there).
#pragma once

#include "ps2/recomp.h"

#include <vector>

namespace Cheats
{
struct Layout;
}

namespace Rules
{
// The rows, added once before the game starts
void AddSettings();

// Whether the rules may act now: single play only (set from the cheats' layout)
void UseSinglePlay(bool (*singlePlay)());

// The game's layout (the character record's fields), set from the cheats' layout
void UseLayout(const Cheats::Layout& layout);

// Whether the Custom level was chosen for the scenario now starting (the numbers apply only then)
void SetCustomActive(bool on);

// The rows' choices as text (lists ending in nullptr), for screens that offer the same numbers: the host's rules (src/native_online.cpp)
const char* const* VirusChoices();   // the virus gauge's rise over time and its rise from a bite
const char* const* DamageChoices();
const char* const* TimeChoices();

// The host's rules for an online room (src/native_online.cpp): the four rows' choice numbers every player in the room plays by, set when the
// host starts the scenario and put aside by `ClearRoomRules`. They act in network play only (the rows act in single play); a number out of range
// is refused
struct RoomChoices
{
    int virus, bite, damage, time;
};
bool SetRoomRules(const RoomChoices& choices);
void ClearRoomRules();
bool RoomRulesSet();   // either kind of room rules is set
// What the player's own rows hold now: the Host screen starts from them
RoomChoices LocalChoices();

// The multipliers now (1.0 when the rules do not apply)
float VirusRate();         // the gauge's rise over time
float BiteInfection();     // the gauge's rise from a bite
float DamageTaken();       // the hit points the player loses to a hit
float TimePressure();      // how fast the scenario's timers run (the escape time is its inverse)
float EnemyHealth();       // the hit points an enemy starts with
float EnemySpeed();        // how fast the enemies walk
float EnemyCount();        // the share of the room's zombies that are there (1.0: all)
float EnemyNoticing();     // how far away an enemy notices a player
float ItemAmounts();       // the amounts in the items found (ammunition, herbs)
float HealingStrength();   // the hit points a healing item gives back
int ItemShuffle();         // 0 off, 1 the items of a room swapped among its spots, 2 the guns too
bool RandomAmmo();         // the ammunition's amounts drawn from the seed
int Seed();                // the randomiser's seed (drawn at the start of the scenario when the row says a new one each game)

// The hooks (each `original` the game's function as recompiled; src/rules_hooks.cpp)
void EnemySetUp(Ps2Cpu* c, Ps2Function original);      // an enemy set's thing made (a0 the thing, a1 the set)
void EnemyNotices(Ps2Cpu* c, Ps2Function original);    // whether an enemy notices a player (a0 the enemy, a1 the player, f12 the distance)
void ItemSpots(Ps2Cpu* c, Ps2Function original);       // the room's item spots read: the items are all placed after it
void Heal(Ps2Cpu* c, Ps2Function original);            // a healing item's effect on a character (a1 the character)

// A new scenario begins (the Custom level chosen): what the rules remember of the last one is forgotten
void NewScenario();

// How far the enemies' own speed factor is scaled now (1.0: not at all), asked by the movement hook
float EnemyMoveFactor();

// Every row's choice as one list (the rules of a room, or a saved set), and a list put back; Restore says whether the list fitted
std::vector<int> Snapshot();
bool Restore(const std::vector<int>& choices);
// The host's whole set of rules for a room (every row of Snapshot's list), acting in network play like the four of `SetRoomRules`, until `ClearRoomRules`; refused
// when the list does not fit the rows. `SnapshotForRoom` is the player's own list with a seed fixed (the room plays by one, not one each player draws)
bool SetRoomSnapshot(const std::vector<int>& choices);
std::vector<int> SnapshotForRoom();

// The rows as a page that lists them needs them: the heading each is under, its name, what it does, its choice now (and that choice's label), and how many choices it has
struct CustomRow
{
    const char* group;
    const char* name;
    const char* description;
    const char* label;
    int choice;
    int choices;
};
int CustomRowCount();
CustomRow CustomRowAt(int index);
void ChangeCustomRow(int index, int by);   // the choice moved by `by`, stopping at the ends

// The rules' rows put back to the game's own numbers
void Reset();
}
