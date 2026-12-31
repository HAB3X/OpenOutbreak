/* CUSTOM's rules as the game's side asks for them. The numbers are the PC side's: platform/custom_rules.c. */
#ifndef PORT_RULES_H
#define PORT_RULES_H

#include "common.h"
#include "network/rule_names.h"

enum { NORMAL = 100 };
enum { MOVES_FREELY = 0 };              /* EnemySet.unk46 of a zombie that no script and no zones of its room move */
s32 rule_now(s32 rule);                 /* a RULE_ of network/rule_names.h: percent, or 0 and 1. The normal value whenever no custom rules are played by */
s32 part_of(s32 number, s32 percent);   /* rounded; what was more than nothing stays at least 1 */

u32 rules_code(void);                   /* what the shuffles are dealt by */

void hold_beaten_enemies(void);          /* rules_enemies.c: once a step, before the enemies' own */
void hunted_begins(void);                /* rules_hunted.c */
void hunted_step(void);
void add_enemies(s32 percent);          /* rules_more_enemies.c */

/* rules_shuffle.c: called once each, when the scenario's lists were read */
void shuffle_items(void);
void shuffle_enemies(void);

void begin_custom_rules(void);          /* rules_scenario.c, for company.c */
void apply_custom_rules(void);
void close_pockets(s32 panel);          /* rules_carrying.c, for the page of items */

#endif
