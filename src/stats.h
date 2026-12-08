// The player's statistics, kept per save profile in the cards' folder (stats.txt): the time played in scenarios, the scenarios started, the bites
// taken and the hits taken. They are shown as read-only rows in the Saves tab.
#pragma once

namespace Stats
{
// The rows (Saves: Statistics), added once before the game starts
void AddSettings();
// Each of the game's frames: the time played counts while a scenario's player exists
void Frame();
// The player was bitten, or hit (called from the cheats' hooks on the player's own record)
void Bite();
void Hit();
}
