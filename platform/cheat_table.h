// Every cheat with its name, its code and its line of help: the page, the typed codes and docs/PLAYING.md all come from here.
#pragma once

#include <stdint.h>

#include "../port/play/cheat_names.h"

typedef enum CheatGroup { CHEATS_FOR_PLAYER, CHEATS_WITH_ITEMS, CHEATS_WITH_ENEMIES, CHEATS_WITH_PARTNERS, CHEATS_FOR_WAYS, CHEATS_IN_WORLD, CHEAT_GROUPS } CheatGroup;
typedef enum CheatKind { IS_SWITCH, IS_DONE_ONCE, NEEDS_ITEM, NEEDS_PLACE, NEEDS_ENEMY, NEEDS_STRANGER, TAKES_NUMBER } CheatKind;

typedef struct CheatRow {
    CheatGroup group;
    CheatKind kind;
    const char *name, *code, *help;
    int32_t number;                          // of TAKES_NUMBER, when the player gives none
} CheatRow;
extern const CheatRow cheat_rows[CHEATS];
extern const char *const cheat_group_names[CHEAT_GROUPS];
