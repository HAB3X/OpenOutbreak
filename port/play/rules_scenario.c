/* CUSTOM: what lies in a scenario and how long its clock runs; when its rules begin; and that a suspended game keeps them. */
#include "boot_info.h"
#include "game.h"
#include "gamedecl.h"
#include "item.h"
#include "options.h"
#include "hit_sweep_types.h"
#include "port/play/cheats.h"
#include "port/play/rules.h"

enum { ALL_SLOTS = 256, AMMUNITION = 3 };               /* ItemSlot_GetClass */
enum { PLACES = 8, SECOND = 30, LONGEST_LIMIT = 0x7FFF };

extern s16 gScriptOptions[];                            /* the script's clocks, in steps; one of them can be shown on the screen */
extern u8 gSuspendedGame[];
s32 get_session_mode_byte(void);
s32 ItemSlot_GetClass(u8 i);

s32 game_Item_LoadSpots(s32 *p);
s32 game_Scr_SetOption(s32 *args);
void game_restore_saved_players(void);
void game_capture_game_state(void);

/* platform/custom_rules.c */
void rules_begin(s32 online);
void rules_from_save(const u8 *kept);
void rules_to_save(u8 *kept);

/* ---- Ammunition ------------------------------------------------------------------------------------------------------------------------------------ */

/* Read once when a scenario begins, before anybody has anything. */
s32 Item_LoadSpots(s32 *p) {
    s32 amount = rule_now(RULE_AMMUNITION);
    s32 answer = game_Item_LoadSpots(p);
    s32 i;

    shuffle_items();
    for (i = 0; amount != NORMAL && i < ALL_SLOTS; i++) {
        ItemSlot *slot = &gRoomItems[i];

        if (ItemSlot_GetClass(i) == AMMUNITION && slot->count > 0) {
            s32 count = part_of(slot->count, amount);
            s32 most = gItemInfo[slot->type].max;

            slot->count = most > 0 && count > most ? most : count;
        }
    }
    return answer;
}

/* ---- Time limits ------------------------------------------------------------------------------------------------------------------------------------ */

/* A script winds one of its clocks. What takes less than ten seconds is no limit but a pause between two things. */
s32 Scr_SetOption(s32 *args) {
    s32 length = rule_now(RULE_TIME_LIMITS);
    u32 place = args[2];
    s32 answer = game_Scr_SetOption(args);

    if (length != NORMAL && place < PLACES && gScriptOptions[place] >= CLOCK_IS_LIMIT) {
        s32 steps = part_of(gScriptOptions[place], length);

        gScriptOptions[place] = steps < LONGEST_LIMIT ? steps : LONGEST_LIMIT;
    }
    return answer;
}

void game_Script_UpdateDelayedFlags(s32 arg);

/* The clocks go on by one step. With Stop the Clock a countdown stays where it is, and the short pauses still pass. */
void Script_UpdateDelayedFlags(s32 arg) {
    s16 before[PLACES];
    s32 stands = cheat_on(CHEAT_STOP_CLOCK);
    s32 i;

    for (i = 0; i < PLACES; i++) {
        before[i] = gScriptOptions[i];
    }
    game_Script_UpdateDelayedFlags(arg);
    for (i = 0; stands && i < PLACES; i++) {
        if (before[i] >= CLOCK_IS_LIMIT) {
            gScriptOptions[i] = before[i];
        }
    }
}

/* ---- When they begin, and the suspended game ---------------------------------------------------------------------------------------------------------- */

/* Before and after the first thing of every game, which settles who plays and how hard (company.c). That attacks hit other players too is a rule the game
   has itself, for playing online. */
void begin_custom_rules(void) {
    rules_begin(get_session_mode_byte() != 0);
    cheats_begin();
    hunted_begins();
}

void apply_custom_rules(void) {
    if (rule_now(RULE_FRIENDLY_FIRE)) {
        gGame.unkC6 |= RULE_HIT_PLAYERS;
    }
}

/* Behind what the game keeps of a suspended game, its block has bytes that it always fills with 0. */
#ifdef VERSION_F2
enum { KEPT_AT = 0x7800 - RULES_PACKED };
#else
enum { KEPT_AT = 0x7000 - RULES_PACKED };
#endif

void capture_game_state(void) {
    game_capture_game_state();
    rules_to_save(gSuspendedGame + KEPT_AT);
}

void restore_saved_players(void) {
    game_restore_saved_players();
    rules_from_save(gSuspendedGame + KEPT_AT);
}

/* ---- The end ------------------------------------------------------------------------------------------------------------------------------------------------ */

void game_Results_AddToSystemSave(u8 file);

/* What a finished scenario brings: points, records, times, unlocks. Where cheats were allowed, nothing. */
void Results_AddToSystemSave(u8 file) {
    if (!rule_now(RULE_CHEATS)) {
        game_Results_AddToSystemSave(file);
    }
}
