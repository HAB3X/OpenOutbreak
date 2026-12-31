/* CUSTOM: how much everybody can carry, how soon a pipe breaks, and whether there is a map. */
#include "game.h"
#include "inventory_ui_screen.h"
#include "item.h"
#include "object.h"
#include "menu_draw_player_items_f1_decls.h"
#include "port/play/cheats.h"
#include "port/play/crowd_page.h"
#include "port/play/rules.h"

enum { POCKETS = 4, PAGE_MAP = 1, WEARS_OUT = 0x2000000 };      /* Menu_Open's page; ItemInfo.flags: each blow takes something off its count */

enum { POCKET_SIZE = 52, EDGE = 2 };
#define CLOSED 0xF0080808
extern UiScreen *gUiScreen;
extern UiSprite D_006FEB60[];                                   /* the pieces of a player's name; the first is its plate */
extern s16 D_006FF150[][2], D_0023B210[];                       /* where the pockets are */
void draw_ui_sprites(UiSprite *sprites, s32 count, u32 colour);
extern DrawObjFull gPlayers[];
s32 game_Char_GetItemRoom(DrawObjFull *o);
void game_Menu_Open(s32 page, u8 player);
s32 game_ItemSlot_TakeUseCost(ItemSlot *slot, DrawObjFull *user);

/* ---- Pockets ----------------------------------------------------------------------------------------------------------------------------------------- */

/* Every way to pick something up asks this first. Who begins with more keeps it, and has no room before some of it is gone. */
s32 Char_GetItemRoom(DrawObjFull *o) {
    s32 room = game_Char_GetItemRoom(o) - (POCKETS - rule_now(RULE_POCKETS));

    return room > 0 ? room : 0;
}

/* The page of items: a dark plate lies over a pocket that is not to be used and is empty. A partner's knapsack keeps its places. */
void close_pockets(s32 panel) {
    s32 player = gUiScreen->players[panel];
    s32 i;

    if (gUiScreen->itemCount[player] != POCKETS) {
        return;
    }
    for (i = rule_now(RULE_POCKETS); i < POCKETS; i++) {
        UiSprite plate = D_006FEB60[0];

        if (gPlayers[player].items[i] != 0) {
            continue;
        }
        if (panel > 0 && page_is_crowded()) {
            PocketPlace place;

            crowd_pocket(panel, i, &place);
            plate.x = place.x + EDGE;
            plate.y = place.y + EDGE;
            plate.w = place.width - 2 * EDGE;
            plate.h = place.height - 2 * EDGE;
            draw_ui_sprites(&plate, 1, CLOSED);
            continue;
        }
        plate.x = D_006FF150[panel][i % 2] + EDGE;
        plate.y = D_0023B210[i / 2] + EDGE;
        plate.w = plate.h = POCKET_SIZE - 2 * EDGE;
        draw_ui_sprites(&plate, 1, CLOSED);
    }
}

/* ---- Weapons ------------------------------------------------------------------------------------------------------------------------------------------- */

s32 ItemSlot_TakeUseCost(ItemSlot *slot, DrawObjFull *user) {
    enum { NOTHING_MORE = 2 };
    s32 wear = rule_now(RULE_WEAPON_WEAR);
    s32 before = slot->count;
    s32 wears_out = slot->type != 0xFF && (gItemInfo[slot->type].flags & WEARS_OUT);
    s32 answer;

    if (user == &gPlayers[gGame.playerNo] && cheat_on(wears_out ? CHEAT_NO_WEAR : CHEAT_AMMO)) {
        return NOTHING_MORE;
    }
    answer = game_ItemSlot_TakeUseCost(slot, user);
    if (wear != NORMAL && wears_out && slot->count > 1 && slot->count < before) {
        s32 left = before - part_of(before - slot->count, wear);

        slot->count = left > 1 ? left : 1;              /* the next blow breaks it, as in the game */
    }
    return answer;
}

/* ---- The map --------------------------------------------------------------------------------------------------------------------------------------------- */

void Menu_Open(s32 page, u8 player) {
    if ((page & 0xFFFF) == PAGE_MAP && !rule_now(RULE_MAP)) {
        gGame.unk1E[0] = 0;                             /* who has a page open: nobody */
        return;
    }
    game_Menu_Open(page, player);
}
