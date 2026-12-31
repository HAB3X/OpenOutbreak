// RULES: the page behind CUSTOM of DIFFICULTY and behind the row Rules of HOST; guests see it too, and change nothing.
#pragma once

#include "../network/rule_set.h"

// From DIFFICULTY. `scenario` is a place in the pages' list, or -1; `difficulties` has a bit for each that the player may choose.
void rules_for_game(int32_t scenario, uint32_t difficulties, int32_t difficulty);
void rules_for_room(int32_t scenario, RuleSet *set, int32_t *difficulty);        // both are changed when the host leaves the page
void rules_to_look_at(int32_t scenario, const RuleSet *set, int32_t difficulty);
const char *rules_name(const RuleSet *set);        // "Normal", the name of a kept set, or "Custom"
