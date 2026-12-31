// The rules that are played by now, and those the player has chosen under CUSTOM. network/rule_set.h says what they are.
#pragma once

#include "../network/rule_set.h"

// The player's own choice at DIFFICULTY: these from the next game offline on; NULL for one of the game's own difficulties.
void custom_rules_choose(const RuleSet *set);
int32_t custom_rule_now(Rule rule);          // the value that counts in this step of the game
