// Which of the two games this program plays, and what of that a match has to know. A room says it too: the players of one game cannot play with the other's.
#pragma once

#include <stdint.h>

enum { FILE_1 = 1, FILE_2 = 2 };
void the_game_is(int number);                // once, at the start
int the_game(void);
int32_t scenario_count(void);                // how many the pages have, for the game that is played
int32_t scenario_number(int32_t scenario);   // the game's own number of a scenario of the pages
