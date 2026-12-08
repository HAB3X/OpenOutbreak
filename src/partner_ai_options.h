// The partners' AI as the player chooses it: the "Partner AI" group of the Difficulty tab (Original or Improved, then a switch
// for each ability), read by src/partner_ai.cpp. Everything is at the game's own by default: Original leaves the game's AI
// untouched, and the switches only matter once it is Improved.
#pragma once

#include "partner_ai_brain.h"

namespace PartnerAi
{
// The rows, added once before the game starts (after the scenario rules' own, so they follow them on the tab)
void AddSettings();
// Whether the Improved AI is chosen (any thread)
bool Improved();
// The abilities chosen now (any thread)
Policy CurrentPolicy();
}
