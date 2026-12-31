// What a day gives must never change: whoever has another version of this program would play another challenge. So a new rule or scenario joins from a date on.
#include "daily_challenge.h"

#include "the_game.h"

typedef struct Twist { Rule rule; int16_t value; } Twist;
static const Twist harder[] = {{RULE_ENEMY_HEALTH, 150}, {RULE_ENEMY_DAMAGE, 150}, {RULE_AMMUNITION, 50}, {RULE_HEALING, 50}, {RULE_INFECTION, 150}, {RULE_TIME_LIMITS, 75}, {RULE_POCKETS, 3}, {RULE_MAP, 0}},
                   easier[] = {{RULE_AMMUNITION, 200}, {RULE_HEALING, 150}, {RULE_INFECTION, 50}, {RULE_PARTNER_HEALTH, 200}};
enum { HARDER = sizeof harder / sizeof *harder, EASIER = sizeof easier / sizeof *easier };

static uint32_t next(uint32_t *chance) {
    *chance ^= *chance << 13;
    *chance ^= *chance >> 17;
    *chance ^= *chance << 5;
    return *chance;
}

static int32_t one_of(uint32_t *chance, int32_t count) { return (int32_t)(next(chance) % (uint32_t)count); }

static void twist(RuleSet *set, Twist by) {
    for (int32_t i = 0; i < rule_choices(by.rule); i++)
        if (rule_rows[by.rule].values[i] == by.value)
            set->choice[by.rule] = (int8_t)i;
}

Daily daily_of(int32_t year, int32_t month, int32_t day) {
    enum { MIXED = 16, LONG_SCENARIOS = 5 };                 // both games have five; File 2's short modes come after them
    uint32_t chance = (uint32_t)((year * 16 + month) * 32 + day) * 4 + (uint32_t)the_game();
    for (int32_t i = 0; i < MIXED; i++)      // days that follow each other begin alike
        next(&chance);

    Daily daily = {.rules = rules_normal()};
    daily.scenario = one_of(&chance, LONG_SCENARIOS);
    daily.survivor = one_of(&chance, SURVIVORS);
    daily.partners[0] = (daily.survivor + 1 + one_of(&chance, SURVIVORS - 1)) % SURVIVORS;
    do
        daily.partners[1] = one_of(&chance, SURVIVORS);
    while (daily.partners[1] == daily.survivor || daily.partners[1] == daily.partners[0]);
    daily.difficulty = one_of(&chance, 3) ? NORMAL : HARD;

    int32_t first = one_of(&chance, HARDER), second = (first + 1 + one_of(&chance, HARDER - 1)) % HARDER;
    twist(&daily.rules, easier[one_of(&chance, EASIER)]);
    twist(&daily.rules, harder[first]);      // where both change the same rule the harder one holds
    twist(&daily.rules, harder[second]);
    daily.rules.choice[RULE_ITEM_SHUFFLE] = daily.rules.choice[RULE_ENEMY_SHUFFLE] = 1;
    daily.rules.code = code_by_chance(next(&chance));
    return daily;
}
