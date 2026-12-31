/* Partner AI, Smart: what a partner takes, gives and uses. Things that open the way through a scenario are the player's: a partner leaves them where they
   lie, and hands over one that it has. */
#include "options.h"
#include "object.h"
#include "game.h"
#include "item.h"
#include "zone.h"
#include "gamedecl.h"
#include "port/play/smart_partners.h"

extern DrawObjFull gPlayers[];
void Partner_SetGoal(DrawObjFull *partner, u16 goal);
void Partner_SetAction(DrawObjFull *partner, u16 step);
s32 Partner_ServiceInventoryEvents(DrawObjFull *partner);
s32 admit_single_inventory_item(DrawObjFull *partner, u8 item, u8 *swap);
s8 acquire_or_replace_single_inventory_item(DrawObjFull *who, u8 item, u8 swap);
s8 game_Partner_FindItemInZones(DrawObjFull *partner, Zone **zones, s32 count, Zone **found, u8 *swap);
void game_select_nearby_unclaimed_room_record(DrawObjFull *partner);
void game_use_status_recovery_items(DrawObjFull *partner);
void game_use_percent_recovery_items(DrawObjFull *partner);
s32 Char_GetItemRoom(DrawObjFull *who);
s16 Item_GetCombineKind(u8 a, u8 b);
s16 ItemSlot_GetFullCount(u8 item);

/* At how much virus, and at how much health, in percent, each character takes something */
extern struct { s8 virus, health; u16 order; } gMedicineRules[];

enum { AMMUNITION = 2 | 0x400 | 0x800, HEALS = 4, USED_UP_HERE = WEAPON | AMMUNITION | HEALS, FILLS_TWO = 0x20000 };        /* ItemInfo.flags */
enum { OWN_THINGS = 0x190 };                    /* from this item id on: what only one character has */
enum { LOADS_FROM_BOX = 1, SPARE_MAGAZINE = 12, LOADS_FROM_CASE = 0x16 };       /* Item_GetCombineKind */
enum { LOOK_OVER_ITEMS = 2, MOST_ZONES = 64 };
enum { HURT = 50, HIGH_VIRUS = 70 };            /* percent; a character who acts sooner in the game's own table still does */
enum { USES_EVERY = 90, OFFERS_EVERY = 30 * 20, GIVES_EVERY = 30 * 6, FETCHES_EVERY = 30 * 10, PLAYER_HAS_FIRST = 30 * 20 };
static const f32 HANDS_OVER = 400.0f, FETCHES_WITHIN = 900.0f;

static s32 is_for_the_player(u8 item) { return (item_flags(item) & USED_UP_HERE) == 0 && gRoomItems[item].itemId < OWN_THINGS; }

/* ---- What it takes ---- */

s8 Partner_FindItemInZones(DrawObjFull *partner, Zone **zones, s32 count, Zone **found, u8 *swap) {
    enum { ITEM_SPOT = 0x80 };
    Zone *open[MOST_ZONES];
    s32 i, left = 0;

    if (!partners_are_smart()) {
        return game_Partner_FindItemInZones(partner, zones, count, found, swap);
    }
    for (i = 0; i < count && left < MOST_ZONES; i++) {
        if (zones[i] != NULL && zones[i]->kind == ITEM_SPOT && !is_for_the_player((u8)zones[i]->u.id)) {
            open[left++] = zones[i];
        }
    }
    return game_Partner_FindItemInZones(partner, open, left, found, swap);
}

/* The same in a room that is not shown */
void select_nearby_unclaimed_room_record(DrawObjFull *partner) {
    game_select_nearby_unclaimed_room_record(partner);
    if (partners_are_smart() && partner->itemFound && is_for_the_player((u8)partner->wantItem)) {
        partner->itemFound = 0;
    }
}

/* Something of use that has lain near the player for a while is fetched; the game picks it up when the walk ends there. */
s32 fetches(DrawObjFull *partner, Mind *mind) {
    const DrawObjFull *player = &gPlayers[0];
    s32 i;
    u8 swap;

    if (mind->clock < mind->fetches_after || partner->room != player->room || mind->clock - mind->room_since < PLAYER_HAS_FIRST || Char_GetItemRoom(partner) <= 0) {
        return 0;
    }
    for (i = 1; i < 0x100; i++) {
        ItemSlot *item = &gRoomItems[i];

        if (!item->active || item->owner != 0 || (u8)item->room != partner->room || i == mind->fetched || is_for_the_player(i) ||
            ground_between(item->pos, player->pos) > FETCHES_WITHIN || item->itemId >= OWN_THINGS ||
            ((item_flags(i) & WEAPON) != 0 && has_loaded_gun(partner)) || admit_single_inventory_item(partner, i, &swap) != 1) {
            continue;
        }
        mind->fetched = i;
        mind->fetches_after = mind->clock + FETCHES_EVERY;
        return walk_to_spot(partner, mind, partner->room, item->pos);
    }
    return 0;
}

/* ---- What it gives ---- */

static s32 loads(u8 gun, u8 item) {
    s32 kind = Item_GetCombineKind(gun, item);

    return gRoomItems[item].count > 0 && (kind == LOADS_FROM_BOX || kind == LOADS_FROM_CASE || kind == SPARE_MAGAZINE);
}

/* The gun in hand is down to a third, and there is nothing to load it with. */
static s32 needs_rounds(const DrawObjFull *who) {
    s32 full, i;

    if ((item_flags(who->handItem) & GUNS) == 0) {
        return 0;
    }
    full = ItemSlot_GetFullCount(who->handItem);
    if (full <= 0 || gRoomItems[who->handItem].count * 3 > full) {
        return 0;
    }
    for (i = 0; i < CARRIED; i++) {
        if (who->items[i] != 0 && who->items[i] != who->handItem && loads(who->handItem, who->items[i])) {
            return 0;
        }
    }
    return 1;
}

static s32 is_hurt(const DrawObjFull *who) { return who->hp * 100 < who->maxHp * HURT; }

static s32 has_room(DrawObjFull *who, u8 item) { return Char_GetItemRoom(who) >= ((item_flags(item) & FILLS_TWO) != 0 ? 2 : 1); }

/* What of the partner's things this one needs; 0: nothing */
static u8 gift_for(const DrawObjFull *partner, DrawObjFull *who) {
    s32 i, rounds = needs_rounds(who), hurt = is_hurt(who) && !is_hurt(partner);

    for (i = 0; i < CARRIED; i++) {
        u8 item = partner->items[i];
        u32 flags = item_flags(item);

        if (item == 0 || item == partner->handItem || !has_room(who, item)) {
            continue;
        }
        if ((who == &gPlayers[0] && is_for_the_player(item)) || (hurt && (flags & (HEALS | WEAPON)) == HEALS) ||
            (rounds && (flags & AMMUNITION) != 0 && loads(who->handItem, item))) {
            return item;
        }
    }
    return 0;
}

/* The player asked for it (unk108A): it changes hands at once, without the walk and the wait. A weapon in hand has to be put away first: the game's way. */
static void gives_what_is_asked(DrawObjFull *partner) {
    DrawObjFull *player = &gPlayers[0];
    u8 item = partner->unk108C[0];

    if (partner->unk108A != 0 && item != 0 && item != partner->handItem && gRoomItems[item].owner == partner->kind + 1 && partner->room == player->room &&
        ground_between(partner->pos, player->pos) < HANDS_OVER && has_room(player, item) && acquire_or_replace_single_inventory_item(player, item, 0)) {
        partner->unk108A = 0;
    }
}

s32 gives_something(DrawObjFull *partner) {
    DrawObjFull *player = &gPlayers[0];
    s32 i, best = 0, most = 0;

    if (partner->room != player->room || ground_between(partner->pos, player->pos) > HANDS_OVER) {
        return 0;
    }
    for (i = 0; i < CARRIED; i++) {
        u8 item = partner->items[i];
        u32 flags = item_flags(item);
        s32 use = item == 0 || item == partner->handItem || !has_room(player, item) || gRoomItems[item].itemId >= OWN_THINGS ? 0 :
                  is_for_the_player(item) ? 5 : (flags & AMMUNITION) != 0 && player->handItem != 0 && loads(player->handItem, item) ? 4 :
                  (flags & (HEALS | WEAPON)) == HEALS ? 3 : (flags & WEAPON) != 0 ? 2 : 1;

        if (use > most) {
            most = use;
            best = item;
        }
    }
    return best != 0 && acquire_or_replace_single_inventory_item(player, best, 0);
}

/* The player is offered it, as the game does it: held out for five seconds, to take or to leave. Between partners it only changes hands. */
static s32 gives(DrawObjFull *partner, Mind *mind) {
    s32 i;

    if (mind->clock < mind->gives_after || !may_cut(partner, mind) || partner->act[0] != ACTION_FREE) {
        return 0;
    }
    for (i = 0; i < PEOPLE; i++) {
        DrawObjFull *who = &gPlayers[i];
        u8 item;

        if (who == partner || !who->active || who->hp <= 0 || who->room != partner->room || (item = gift_for(partner, who)) == 0) {
            continue;
        }
        if (i == 0) {
            mind->gives_after = mind->clock + OFFERS_EVERY;
            mind->cut_at = mind->clock;
            Partner_SetAction(partner, 0);
            partner->unk108C[0] = item;
            Partner_SetGoal(partner, GOAL_BRING_ITEM);
            return 1;
        }
        if (ground_between(partner->pos, who->pos) > HANDS_OVER) {
            if ((who->status & DYING) == 0) {
                continue;
            }
            return walk_to_spot(partner, mind, who->room, who->pos);
        }
        mind->gives_after = mind->clock + GIVES_EVERY;
        acquire_or_replace_single_inventory_item(who, item, 0);
        return 0;
    }
    return 0;
}

/* ---- What it uses ---- */

/* The game's own two passes, with its marks moved: health from half down, the virus before it is nearly over. */
void use_percent_recovery_items(DrawObjFull *partner) {
    s8 own = gMedicineRules[partner->character].health;

    if (partners_are_smart() && own < HURT) {
        gMedicineRules[partner->character].health = HURT;
    }
    game_use_percent_recovery_items(partner);
    gMedicineRules[partner->character].health = own;
}

void use_status_recovery_items(DrawObjFull *partner) {
    s8 own = gMedicineRules[partner->character].virus;

    if (partners_are_smart() && own > HIGH_VIRUS) {
        gMedicineRules[partner->character].virus = HIGH_VIRUS;
    }
    game_use_status_recovery_items(partner);
    gMedicineRules[partner->character].virus = own;
}

/* In the game a partner looks after itself only where a walk ends. */
void smart_partner_uses_items(DrawObjFull *partner, Mind *mind) {
    gives_what_is_asked(partner);
    if (mind->clock < mind->uses_after || partner->act[0] != ACTION_FREE) {
        return;
    }
    mind->uses_after = mind->clock + USES_EVERY;
    partner->inventoryEvents = LOOK_OVER_ITEMS;
    Partner_ServiceInventoryEvents(partner);
}

s32 smart_partner_shares(DrawObjFull *partner, Mind *mind) {
    return gives(partner, mind) || (!enemies_about(partner) && partner->goal <= GOAL_FIND_PLAYER && may_cut(partner, mind) && fetches(partner, mind));
}
