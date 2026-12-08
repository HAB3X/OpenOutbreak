// The scenario rules: how hard a scenario is, as numbers the player can change (virus rate, bite infection, the damage taken, the
// pressure of the timers), for the Custom level of the difficulty box. The game's own levels keep every number at the game's own. The rules act in single
// play only for now (online, the host's rules for everyone come later). Rows are in their own Rules tab of the settings (the main menu's and the pause's), group Difficulty; a Rules button on the scenario select
// that opens the same tab comes next.
#pragma once

namespace Rules
{
// The rows, added once before the game starts
void AddSettings();

// Whether the rules may act now: single play only (set from the cheats' layout)
void UseSinglePlay(bool (*singlePlay)());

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
bool RoomRulesSet();
// What the player's own rows hold now: the Host screen starts from them
RoomChoices LocalChoices();

// The multipliers now (1.0 when the rules do not apply)
float VirusRate();    // the gauge's rise over time
float BiteInfection(); // the gauge's rise from a bite
float DamageTaken();   // the hit points the player loses to a hit
float TimePressure();  // how fast the scenario's timers run
}
