// CHEATS: what may be done, what is on, and the one way that picked and typed ones go. The page is pages/cheats_page.c.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "cheat_table.h"

bool cheats_allowed(void);                   // CUSTOM has them on; never in original mode, never online
bool cheat_is_on(Cheat cheat);
void cheats_all_off(void);                   // a new game begins

bool cheat_has_choices(CheatKind kind);      // it needs an item, a place or an enemy

// One line that could be meant by what is written: a cheat, or a cheat with one of its choices.
typedef struct CheatMatch {
    Cheat cheat;
    int32_t which;                           // the item or the person; -1: still to be chosen
    char name[CHEAT_NAME_ROOM], code[CHEAT_NAME_ROOM + 12];
} CheatMatch;
enum { MOST_CHEAT_MATCHES = 160 };
// All that fit `typed`, those that begin with it first. A number at its end is no part of a name.
int32_t cheat_matches(const char *typed, CheatMatch to[MOST_CHEAT_MATCHES]);

int32_t cheat_looks(const CheatMatch *match, int32_t *now);    // how many an enemy has, and which is chosen, from 0; 0 for all else
void cheat_turn_look(CheatMatch *match, int32_t by);
void cheat_do(const CheatMatch *match, int32_t count);        // 0: as many as fit, or the row's own number
bool cheat_do_typed(const char *typed, const CheatMatch *lit);      // false when it was not understood. `lit`: the row that is lit, or NULL; its version counts
const char *cheat_offered(void);             // after false: the line that was probably meant, or ""
bool cheat_leaves(void);                     // the last one goes on in play: the page has to close
const char *cheat_said(void);                // one plain line about the last one
