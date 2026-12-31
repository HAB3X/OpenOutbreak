// Who called whom, for the report of a program that stops on Windows, which has no names for our functions.
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

enum { CALLERS_LONGEST = 200 };

bool callers_is_ours(const void *place);           // in this program, and not in a library
bool callers_is_game_code(const void *place);
// The game's function there, or how far it is into the program. tools/port.py says how to read that.
void callers_name(const void *place, char name[CALLERS_LONGEST]);
// Every place on the stack that a function goes back to. A few may be left from calls that are over.
void callers_print(const void *stack);
