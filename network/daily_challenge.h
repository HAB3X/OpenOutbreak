// The Daily Challenge: one scenario, one character, one set of rules and one code for everybody on one day. All of it follows from the date alone.
#pragma once

#include "room_facts.h"

enum { DAILY_PARTNERS = 2 };
typedef struct Daily {
    int32_t scenario;                        // a place in the pages' list
    int32_t survivor, partners[DAILY_PARTNERS];
    int32_t difficulty;
    RuleSet rules;
} Daily;
Daily daily_of(int32_t year, int32_t month, int32_t day);
