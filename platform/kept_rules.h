// The rules that the player keeps in the settings: the last ones, and sets with a name.
#pragma once

#include "../network/rule_set.h"

// The first ones are made by us and always there: they come before the player's own, and cannot be taken away or written over.
enum { READY_RULE_SETS = 4, MOST_RULE_SETS = READY_RULE_SETS + 8, RULE_SET_NAME = 17 };        // with its end

RuleSet kept_rules_last(void);
void kept_rules_used(const RuleSet *set);               // these are the last ones now
int32_t kept_rules_count(void);                         // all of them
const char *kept_rules_name(int32_t i);
const char *kept_rules_help(int32_t i);                // one line; "" for the player's own
RuleSet kept_rules_at(int32_t i);
int32_t kept_rules_find(const RuleSet *set);            // the first set with just these numbers; -1 for none
bool kept_rules_keep(const char *name, const RuleSet *set);     // over one of the same name; false when it cannot be a name or there is no place
void kept_rules_remove(int32_t i);
