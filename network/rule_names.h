/* The rows of CUSTOM (rule_set.h), for the game's side as well. */
#ifndef RULE_NAMES_H
#define RULE_NAMES_H

/* The order is what saves and rooms hold: a new row goes to the end. */
typedef enum Rule {
    RULE_ENEMY_HEALTH, RULE_ENEMY_DAMAGE, RULE_ENEMIES, RULE_ENEMY_SPEED, RULE_ENEMY_SIGHT, RULE_AMMUNITION, RULE_HEALING, RULE_INFECTION, RULE_TIME_LIMITS,
    RULE_FRIENDLY_FIRE, RULE_PARTNER_HEALTH, RULE_POCKETS, RULE_WEAPON_WEAR, RULE_MAP, RULE_ONE_LIFE, RULE_BLEED_OUT, RULE_PARTNERS, RULE_CHEATS,
    RULE_ITEM_SHUFFLE, RULE_ENEMY_SHUFFLE, RULE_ENEMIES_RETURN, RULE_HUNTED, RULES
} Rule;

enum { RULES_PACKED = 32 };              /* how many bytes a save and a room have for them */

/* What the values of RULE_PARTNERS stand for */
enum { PARTNERS_KEEP_THEIR_OWN, PARTNERS_SHARE };

#endif
