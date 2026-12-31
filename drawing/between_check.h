// A test inside the running game, for --check-between: whether pictures between two steps begin and end where they should. In every step the whole picture
// is made by the way of between.c at 1, and has to have this step's own numbers; and at 0, where whatever is mixed has to have those of the step before.
#pragma once

#include "between.h"

void between_check_start(void);
// Once for each step, when all of it is drawn. Nothing unless it was started.
void between_check_step(const ShapeList *before, ShapeList *now);
// Says what was found; answers whether all is well.
bool between_check_print(void);
