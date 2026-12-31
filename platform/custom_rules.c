#include "custom_rules.h"

#include <stddef.h>

#include "../network/match.h"
#include "cheats.h"
#include "player.h"
#include "port.h"

static RuleSet chosen, now;
static bool is_chosen, is_on;                // is_on: `now` holds something that is not the game's own

void custom_rules_choose(const RuleSet *set) {
    is_chosen = set != NULL;
    if (set)
        chosen = *set;
}

int32_t custom_rule_now(Rule rule) {
    return rule_rows[rule].values[is_on ? now.choice[rule] : rule_rows[rule].normal];
}

static void play_by(const RuleSet *set) {
    is_on = !player_settings.original && !rules_are_normal(set);
    now = *set;
    cheats_all_off();
    for (int32_t i = 0; is_on && i < RULES; i++)
        if (now.choice[i] != rule_rows[i].normal)
            log_line("rules: %s %s %d", (const char *[]){"enemies", "supplies", "player", "scenario", "randomizer"}[rule_rows[i].group], rule_rows[i].name, (int)custom_rule_now((Rule)i));
}

// ---- What the game calls: port/play/rules.h, port/play/rules_scenario.c -----------------------------------------------------------------------------------

int32_t GAME_CALL g_rule_now(int32_t rule) { return custom_rule_now((Rule)rule); }
uint32_t GAME_CALL g_rules_code(void);
uint32_t GAME_CALL g_rules_code(void) { return now.code; }

// Online the host's count for everybody, and at a server nobody's: match_settings has none there.
void GAME_CALL g_rules_begin(int32_t online);
void GAME_CALL g_rules_begin(int32_t online) {
    RuleSet set = is_chosen ? chosen : rules_normal();
    if (online) {
        rules_unpack(match_settings()->rules, &set);
        rules_leave_out_for_one(&set);       // whatever a room says
    }
    play_by(&set);
}

void GAME_CALL g_rules_to_save(uint32_t kept);
void GAME_CALL g_rules_to_save(uint32_t kept) {
    RuleSet set = is_on ? now : rules_normal();
    rules_pack(&set, game_pointer(kept));
}

// A save from before, or from a console, has nothing there.
void GAME_CALL g_rules_from_save(uint32_t kept);
void GAME_CALL g_rules_from_save(uint32_t kept) {
    RuleSet set;
    if (!rules_unpack(game_pointer(kept), &set))
        log_line("rules: those of the suspended game cannot be read; it goes on with the game's own");
    play_by(&set);
}
