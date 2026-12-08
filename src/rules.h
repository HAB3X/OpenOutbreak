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

// The multipliers now (1.0 when the rules do not apply)
float VirusRate();    // the gauge's rise over time
float BiteInfection(); // the gauge's rise from a bite
float DamageTaken();   // the hit points the player loses to a hit
float TimePressure();  // how fast the scenario's timers run
}
