/* Unlock Everything in OPTIONS, Game. The menus ask here what the player has opened, and while it is on the answer is yes. The save itself is neither
   changed nor lent: switched off, all is as the player earned it, and what a scenario brings meanwhile is counted from the save's own marks.
   Online the consoles' own lists of characters stay as they are, because the others have to be able to show who is chosen. */
#include "common.h"
#include "menus_title_screen_types.h"
#include "port/menus/menus.h"

s32 unlocks_everything(void);           /* platform/player.c */

/* COLLECTION writes into the save what was bought as the player leaves it. There only what was really bought may count. */
static s32 save_is_written;

static s32 shows_all(void) { return unlocks_everything() && !save_is_written; }

/* HARD and VERY HARD */
s32 difficulties_opened(s32 marks) {
    enum { HARD_MARKS = 4 | 8 };

    return shows_all() ? marks | HARD_MARKS : marks;
}

#ifdef VERSION_F2
#include "collection.h"

enum { SCENARIO_ROW = 1, SCENARIO_MARKS = 12, SPECIAL_PEOPLE = 93 };
extern u8 D_002493F0[];                 /* the disc's own list of costumes for the code that opens all, a byte for each character */

s32 game_Unlocks_TestBit0(void);
s32 game_Unlocks_TestBit2(void);
s32 game_Unlocks_TestBit3(void);
s32 game_Title_GetSecondUnlockBit(s32 n);
s32 game_player_entry_opened_bit(s32 row, s32 bit);
u32 game_func_00552120(s32 person);
s32 game_CollectionFlagsA_IsSet(s32 list, s32 entry);
s32 game_Collection_IsFlagSet(s32 list, s32 entry);
void game_Shop_ApplyAndLeave(ShopWork *w, u16 pad);

/* The two questions after the difficulty, and special characters as partners */
s32 Unlocks_TestBit0(void) { return shows_all() || game_Unlocks_TestBit0(); }
s32 Unlocks_TestBit2(void) { return shows_all() || game_Unlocks_TestBit2(); }
s32 Unlocks_TestBit3(void) { return shows_all() || game_Unlocks_TestBit3(); }

/* The difficulties */
s32 Title_GetSecondUnlockBit(s32 n) { return shows_all() || game_Title_GetSecondUnlockBit(n); }

s32 player_entry_opened_bit(s32 row, s32 bit) {
    return (shows_all() && row == SCENARIO_ROW && bit < SCENARIO_MARKS) || game_player_entry_opened_bit(row, bit);
}

s32 costumes_opened(s32 character, s32 marks) { return shows_all() ? marks | D_002493F0[character] : marks; }

/* A special character, by his row in the disc's list of them */
u32 func_00552120(s32 person) { return (shows_all() && person < SPECIAL_PEOPLE) || game_func_00552120(person); }

s32 CollectionFlagsA_IsSet(s32 list, s32 entry) { return shows_all() || game_CollectionFlagsA_IsSet(list, entry); }
s32 Collection_IsFlagSet(s32 list, s32 entry) { return shows_all() || game_Collection_IsFlagSet(list, entry); }

void Shop_ApplyAndLeave(ShopWork *w, u16 pad) {
    save_is_written = 1;
    game_Shop_ApplyAndLeave(w, pad);
    save_is_written = 0;
}
#else
#include "menus_collection_f1_decls.h"

enum { SCENARIO_MARKS = 0x1F, MODE_MARKS = 1 | 4, SPECIAL_PEOPLE = 90, MARKS = 32 };
/* The costumes that COLLECTION can sell, a bit for each beside the first (gCostumeUnlocks) */
static const u8 costumes[] = {1, 1, 1, 1, 1, 3, 3, 3};

s32 game_test_collection_entry_available_bit(s8 who, u16 bit);
s32 game_test_collection_entry_purchased_bit(s8 who, u16 bit);
void game_apply_purchased_collection_unlocks(MenuState *m);

s32 scenarios_opened(void) { return shows_all() ? SCENARIO_MARKS : 0; }
s32 modes_opened(s32 marks) { return shows_all() ? marks | MODE_MARKS : marks; }
s32 costumes_opened(s32 character, s32 marks) { return shows_all() ? marks | costumes[character] : marks; }

/* 32 special characters at a time, by their rows in the disc's list of them */
u32 people_opened(s32 word, u32 marks) {
    s32 there = SPECIAL_PEOPLE - word * MARKS;

    return !shows_all() || there <= 0 ? marks : there >= MARKS ? 0xFFFFFFFF : marks | ((1u << there) - 1);
}

s32 test_collection_entry_available_bit(s8 who, u16 bit) { return shows_all() || game_test_collection_entry_available_bit(who, bit); }
s32 test_collection_entry_purchased_bit(s8 who, u16 bit) { return shows_all() || game_test_collection_entry_purchased_bit(who, bit); }

void apply_purchased_collection_unlocks(MenuState *m) {
    save_is_written = 1;
    game_apply_purchased_collection_unlocks(m);
    save_is_written = 0;
}
#endif
