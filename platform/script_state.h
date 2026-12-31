// What a script's order "state NAME" writes down: where the game stands, in lines that are the same text whenever the game is in the
// same state. The tests compare the port's lines with the original's.
#pragma once

#include "script.h"

void script_write_state(const ScriptHost *host, const char *name);
