#include "the_game.h"

#include "room_facts.h"

static int number = FILE_1;
void the_game_is(int which) { number = which; }
int the_game(void) { return number; }

int32_t scenario_count(void) { return number == FILE_2 ? (int32_t)SCENARIOS_OF_FILE_2 : (int32_t)SCENARIOS_OF_FILE_1; }

// The table D_00358EE8 of each game's menu program (docs/FILE2.md).
int32_t scenario_number(int32_t scenario) {
    static const int32_t numbers[][MOST_SCENARIOS] = {
        {[OUTBREAK] = 1, [BELOW_FREEZING_POINT] = 35, [THE_HIVE] = 28, [HELLFIRE] = 2, [DECISIONS_DECISIONS] = 41},
        {[WILD_THINGS] = 40, [UNDERBELLY] = 10, [FLASHBACK] = 26, [DESPERATE_TIMES] = 15, [END_OF_THE_ROAD] = 6, [ELIMINATION_1] = 29, [ELIMINATION_2] = 30, [ELIMINATION_3] = 27,
         [SHOWDOWN_1] = 21, [SHOWDOWN_2] = 22, [SHOWDOWN_3] = 23},
    };
    return numbers[number - FILE_1][scenario];
}
