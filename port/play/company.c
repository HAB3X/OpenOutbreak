/* The characters of a new game, with the partners that the player chose on our page PARTNERS. */
#include "boot_info.h"
#include "game.h"
#include "object.h"
#include "port/company.h"
#include "port/play/more_players.h"
#include "port/play/rules.h"

extern DrawObjFull gPlayers[];
extern s32 gCharacterCount;
void game_Players_SetUpFromBootInfo(void);
s32 get_session_mode_byte(void);
#ifdef VERSION_F2
s32 Scenario_IsSpecial(s32 scenario);
#endif

static s32 has_chosen(void) {
#ifdef VERSION_F2
    if (Scenario_IsSpecial(gBootInfo.scenario) == 1) {          /* always alone */
        return 0;
    }
#endif
    return get_session_mode_byte() == 0 && !gBootInfo.resume && company_count() != GAMES_CHOICE;
}

void Players_SetUpFromBootInfo(void) {
    s32 i;

    clear_more_players();
    begin_custom_rules();
    game_Players_SetUpFromBootInfo();
    apply_custom_rules();
    if (!has_chosen()) {
        return;
    }
    for (i = 0; i < company_count(); i++) {
        DrawObjFull *partner = &gPlayers[gBootInfo.playerCount + i];

        partner->character = company_character(i);
        partner->costume = 0;
        partner->npcModel = company_model(i);
        partner->isNpc = 1;
    }
    gCharacterCount = gGame.unkBF = gBootInfo.playerCount + company_count();
}
