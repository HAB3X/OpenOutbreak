// The enemies of all scenarios of this disc: one row of a scenario's own list for each kind.
#pragma once

#include <stdint.h>

enum { ENEMY_KINDS = 66, ENEMY_ROW = 0x60 };

int32_t enemy_other_look(int32_t kind, int32_t turn);    // of the looks that any scenario has, besides the one of its row below: the first is 1. -1: no more
const uint8_t *enemy_list_row(int32_t kind);             // as the file has it; NULL: no scenario has that kind
