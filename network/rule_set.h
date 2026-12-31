// CUSTOM, below the game's own difficulties: how strong, how many, how much. A base difficulty of the game's stays underneath and settles all the rest.
// Each row is one of a few choices. Everything at its normal choice is the game itself, and then nothing here ever acts.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "rule_names.h"

typedef enum RuleGroup { RULES_OF_ENEMIES, RULES_OF_SUPPLIES, RULES_OF_PLAYER, RULES_OF_SCENARIO, RULES_OF_CHANCE, RULE_GROUPS } RuleGroup;
typedef struct RuleRow {
    RuleGroup group;
    const char *name, *help;                 // the help is one line under the page
    int16_t values[8];                       // the rest are NO_VALUE
    int8_t normal;                           // which of them is the game's own
    const char *words[8];                    // how the values are called; a row without any shows percent
} RuleRow;
enum { NO_VALUE = -1 };
extern const RuleRow rule_rows[RULES];
bool rule_is_offered(Rule rule);             // false for a row that nobody has tried in play yet: no page shows it
bool rule_is_for_one(Rule rule);             // only for playing alone: a room never has it
int32_t rule_choices(Rule rule);             // how many values it has

typedef struct RuleSet {
    int8_t choice[RULES];
    uint32_t code;                           // what the shuffles are dealt by; 0 while none is on
} RuleSet;
RuleSet rules_normal(void);
void rules_leave_out_for_one(RuleSet *set);  // what a room never has is as in the game
bool rules_are_normal(const RuleSet *set);
bool rules_are_same(const RuleSet *a, const RuleSet *b);
bool rules_need_code(const RuleSet *set);

// A code as players tell it to each other: up to six letters and digits. As a number it is never 0.
enum { CODE_WORD = 7 };                      // with its end
bool code_from_word(const char *word, uint32_t *code);       // false for anything else; small letters count as large ones
uint32_t code_by_chance(uint32_t chance);     // one of four signs that are not mixed up when they are read out
void code_to_word(uint32_t code, char word[CODE_WORD]);      // "" for 0

// The form in which a save and a room keep them. All 0: the game's own numbers. Whatever comes from a file or from somebody else is checked by rules_unpack:
// false for anything that no version of this program writes.
void rules_pack(const RuleSet *set, uint8_t to[RULES_PACKED]);
bool rules_unpack(const uint8_t from[RULES_PACKED], RuleSet *set);           // for all 0 it gives the normal ones
bool rules_are_sound(const uint8_t rules[RULES_PACKED]);                     // whether rules_unpack takes them
