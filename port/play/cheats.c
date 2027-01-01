/* CHEATS: what they do in the game. Which are on is the PC side's (platform/cheats.c); the hooks for hits, the virus and the clock are in the rules_ files,
   where CUSTOM has its own. Offline alone. */
#include "enemy.h"
#include "game.h"
#include "gamedecl.h"
#include "item.h"
#include "object.h"
#include "options.h"
#include "sgl.h"
#include "thing.h"
#include "title_decls.h"
#include "port/menus/menus.h"
#include "port/play/cheat_names.h"
#include "port/play/cheat_sides.h"
#include "port/play/cheats.h"

enum { POCKETS = 4, OWN_THINGS = 5, ALL_SLOTS = 256, NO_KIND = 0xFF, AMMUNITION = 3, WEAPON = 2 };      /* ItemSlot_GetClass */
enum { IN_PLAY = 1, GLINTS = 0x800, BY_CHEAT = 0x10000000 };                            /* ItemSlot.flags; the last is ours, no code of the game has it */
enum { ILL = 3, CANNOT_BE_KILLED = 0x7FFF, MOST_STEPS = 0x7FFF, MINUTE = 1800, CLOCKS = 8 };
#define ARM_LENGTH 60.0f                /* how far in front of the player the first thing is put */
#define APART 45.0f                     /* and how far from the next */
#define A_STEP 60.0f                    /* higher or lower than this is another floor */
enum { TAKES_TWO = 0x20000, WALLS_AND_THINGS = 0x1FFFF };

extern DrawObjFull gPlayers[];
extern u16 gCharacterCount;
extern s16 gScriptOptions[];
extern Thing *gEnemyList;
s32 classify_single_node_reverse_edge_action(s32 room, s32 place);
static u8 was_protected[8];
s32 Player_SetHealthClass(DrawObjFull *obj);
ItemSlot *ItemSlot_New(s8 room, u16 place, u16 id);
void *ItemSlot_MakeActor(ItemSlot *slot);
void ItemSlot_RemoveActor(s32 i);
void ItemSlot_Free(u8 i);
s32 ItemSlot_GetClass(u8 i);
s32 ItemSlot_TestFlags(u8 i, s32 flags);
s32 Char_GetItemRoom(DrawObjFull *o);
void Char_AddItem(DrawObjFull *o, u8 slot);
char *get_item_name_text(s32 id);
char *english_line(char *line);
f32 Angle_Sin16(s16 angle);
f32 Angle_Cos16(s16 angle);
f32 Coll_GetFloorHeight(const f32 *place, u8 *kind, s32 want);
s32 Coll_IsBlockedOnGrid0(const f32 *from, const f32 *to, s32 mask, s32 a, s32 *hit);
void draw_text_at_cursor(u8 *text);
void set_active_font_draw_order(s32 order);
void set_active_font_palette_index(s32 index);
char *strncpy(char *to, const char *from, s32 count);

static DrawObjFull *us(void) { return &gPlayers[gGame.playerNo]; }

/* ---- People ------------------------------------------------------------------------------------------------------------------------------------------------- */

static void heal(DrawObjFull *o) {
    if (o->active && o->hp > 0) {
        o->hp = o->maxHp;
        o->status &= ~ILL;
        o->bleedTimeLeft = 0;
        o->bleedHurtWait = 0;
        Player_SetHealthClass(o);
    }
}

static s32 is_here(DrawObjFull *o) { return o->active && o != us() && o->room == us()->room; }

static void put_beside(DrawObjFull *who, DrawObjFull *whom) {
    who->pos[0] = whom->pos[0];
    who->pos[1] = whom->pos[1];
    who->pos[2] = whom->pos[2];
}

static s32 bring_all(void) {
    s32 answer = CHEAT_NOBODY;
    s32 i;

    for (i = 0; i < gCharacterCount; i++) {
        if (is_here(&gPlayers[i])) {
            put_beside(&gPlayers[i], us());
            answer = CHEAT_WAS_DONE;
        }
    }
    return answer;
}

/* The partners one can go to: the number of their place among the players, or -1 after the last. */
s32 port_cheat_person(s32 wanted) {
    s32 i;

    for (i = 0; i < gCharacterCount; i++) {
        if (is_here(&gPlayers[i]) && wanted-- == 0) {
            return i << 8 | gPlayers[i].character;
        }
    }
    return -1;
}

/* ---- Rooms ---------------------------------------------------------------------------------------------------------------------------------------------------- */

enum { DOOR = 4, STAND = 5, LIFT_UP = 8, LIFT = 9 };                     /* how a partner takes a way: classify_single_node_reverse_edge_action */
enum { BY_DOOR = 1, BY_STAND = 2, BY_LIFT = 4, OTHER_END_OF_LIFT = 0x80 };                /* GameState.entryKind, .entryDoor */

/* How one comes into the next room by this way: entryKind and entryDoor in a byte each, as for a partner (Partner_TakeWayToRoom). 0: not by itself. */
static s32 entry_of(const SglLink *way) {
    switch ((u8)classify_single_node_reverse_edge_action(way->room, way->place)) {
    case DOOR:
        return BY_DOOR << 8 | (u8)way->unk8;
    case STAND:
        return BY_STAND << 8 | (u8)way->unk8;
    case LIFT_UP:
        return BY_LIFT << 8 | (u8)way->unk8 | OTHER_END_OF_LIFT;
    case LIFT:
        return BY_LIFT << 8 | (u8)way->unk8;
    }
    return 0;
}

static s32 is_first_way_to(s32 at) {
    s32 i;

    for (i = 0; i < at; i++) {
        if (gPartnerBufs.links[i].toRoom == gPartnerBufs.links[at].toRoom && entry_of(&gPartnerBufs.links[i]) != 0) {
            return 0;
        }
    }
    return entry_of(&gPartnerBufs.links[at]) != 0;
}

/* The rooms of the scenario, by the ways that the partners know between them. Answers scenario, entry (two bytes) and room; -1 after the last. */
s32 port_cheat_room(s32 wanted) {
    s32 i;

    for (i = 0; i < gPartnerBufs.size; i++) {
        const SglLink *way = &gPartnerBufs.links[i];

        if (way->toRoom != gOptions.room && is_first_way_to(i) && wanted-- == 0) {
            return gOptions.scenario << 24 | entry_of(way) << 8 | (u8)way->toRoom;
        }
    }
    return -1;
}

/* As when a door was gone through (door_zones.c): the game loads the room, and our character comes in by that way, with all that the scripts do then. */
static s32 go_to_room(s32 room, s32 entry) {
    if (gGame.scenarioEnding || us()->hp <= 0) {
        return CHEAT_NOT_NOW;
    }
    gGame.entryDoor = entry & 0xFF;
    gGame.entryKind = entry >> 8;
    gOptions.nextScenario = gOptions.scenario;
    gOptions.nextRoom = room;
    gOptions.doorTaken = 1;
    return CHEAT_LEAVES;
}

/* ---- Items ---------------------------------------------------------------------------------------------------------------------------------------------------- */

/* The kinds of item that this scenario knows, one after the other; -1 after the last. Those without a name are nothing to have. */
static char item_name[CHEAT_NAME_ROOM];                 /* of the kind that was last asked for */
char *port_cheat_item_name(void) { return item_name; }

s32 port_cheat_item(s32 row) {
    for (; row < NO_KIND; row++) {
        ItemInfo *info = &gItemInfo[row];
        char *text;

        if (info->flags == 0 || Item_TypeOfId(info->id) != row) {
            continue;
        }
        text = english_line(get_item_name_text(info->id));
        if (text != NULL && text[0] != 0) {
            strncpy(item_name, text, CHEAT_NAME_ROOM - 1);
            return row;
        }
    }
    return -1;
}

/* A place on the floor of this room that one can walk to in a straight line from where the player stands, and where no other of these things lies: in front of
   the player first, then farther away and to the sides. */
static s32 is_free(const f32 *place) {
    s32 i;

    for (i = 1; i < ALL_SLOTS; i++) {
        const ItemSlot *slot = &gRoomItems[i];
        f32 across = slot->pos[0] - place[0], along = slot->pos[2] - place[2];

        if (slot->active && slot->owner == 0 && (u8)slot->room == us()->room && across * across + along * along < APART * APART) {
            return 0;
        }
    }
    return 1;
}

s32 find_floor(const f32 *from, s32 heading, f32 nearest, FloorUse use, f32 *place) {
    enum { RINGS = 14, WAYS = 16 };
    static const s8 turns[WAYS] = {0, 1, -1, 2, -2, 3, -3, 4, -4, 5, -5, 6, -6, 7, -7, 8};
    f32 to[4];
    s32 ring, way, hit;
    u8 kind;

    for (ring = 0; ring < RINGS; ring++) {
        for (way = 0; way < WAYS; way++) {
            s16 angle = heading + turns[way] * (0x10000 / WAYS);
            f32 far = nearest + ring * APART;

            to[0] = from[0] + Angle_Sin16(angle) * far;
            to[1] = from[1];
            to[2] = from[2] + Angle_Cos16(angle) * far;
            to[3] = 1.0f;
            if (Coll_IsBlockedOnGrid0(from, to, WALLS_AND_THINGS, 0, &hit) == 1 || !(use == FOR_AN_ITEM ? is_free(to) : no_enemy_near(to))) {
                continue;
            }
            place[1] = Coll_GetFloorHeight(to, &kind, 0xFF);
            if (place[1] - from[1] < A_STEP && from[1] - place[1] < A_STEP) {
                place[0] = to[0];
                place[2] = to[2];
                return 1;
            }
        }
    }
    return 0;
}

s32 cheat_find_floor(f32 *place, f32 nearest) {
    const DrawObjFull *o = us();
    f32 from[4];

    from[0] = o->pos[0], from[1] = o->pos[1], from[2] = o->pos[2], from[3] = 1.0f;
    return find_floor(from, o->rot[1], nearest, FOR_AN_ITEM, place);
}

static s32 make_item(s32 row, s32 count, s32 to_floor) {
    ItemInfo *info = &gItemInfo[row];
    s32 most = info->max > 0 ? info->max : 1;
    s32 fits = !to_floor && Char_GetItemRoom(us()) >= (info->flags & TAKES_TWO ? 2 : 1);
    ItemSlot *slot;
    f32 place[3];

    if (!fits && !cheat_find_floor(place, ARM_LENGTH)) {
        return CHEAT_NO_PLACE;
    }
    slot = ItemSlot_New(0, 0, info->id);
    if (slot == NULL) {
        return CHEAT_NO_PLACE;
    }
    slot->count = count > 0 && count < most ? count : most;
    slot->flags = IN_PLAY;
    if (fits) {
        slot->inRoom = 0;
        slot->owner = us()->kind + 1;
        Char_AddItem(us(), slot->index);
        return CHEAT_WAS_DONE;
    }
    slot->room = us()->room;
    slot->flags |= GLINTS | BY_CHEAT;
    slot->pos[0] = place[0];
    slot->pos[1] = place[1];
    slot->pos[2] = place[2];
    slot->unk2C = info->unkC + 2;                       /* the shape of its place, as for one that was carried */
    ItemSlot_MakeActor(slot);
    return CHEAT_ON_THE_FLOOR;
}

static s32 class_of(const ItemInfo *info) {
    return info->flags & 4 ? ALL_HEALING : info->flags & 1 ? ALL_WEAPONS : info->flags & 2 ? ALL_AMMUNITION : ALL_ITEMS;
}

static s32 make_all(s32 class, s32 to_floor) {
    s32 answer = CHEAT_NOBODY;
    s32 row;

    for (row = port_cheat_item(0); row >= 0; row = port_cheat_item(row + 1)) {
        if (class == ALL_ITEMS || class_of(&gItemInfo[row]) == class) {
            answer = make_item(row, 0, to_floor);
            if (answer == CHEAT_NO_PLACE) {
                return CHEAT_REST_LEFT;
            }
        }
    }
    return answer;
}

static void fill(u8 item) {
    s32 class = item ? ItemSlot_GetClass(item) : 0;
    ItemSlot *slot = &gRoomItems[item];

    if ((class == AMMUNITION || class == WEAPON) && gItemInfo[slot->type].max > slot->count) {
        slot->count = gItemInfo[slot->type].max;
    }
}

/* The pockets, and what is the character's own, such as Kevin's gun and what is in David's or Yoko's bag */
static void fill_ammunition(void) {
    DrawObjFull *o = us();
    s32 i;

    for (i = 0; i < POCKETS; i++) {
        fill(o->items[i]);
    }
    for (i = 0; i < OWN_THINGS; i++) {
        fill(o->extraItems[i]);
    }
}

static void clear_items(void) {
    s32 i;

    for (i = 1; i < ALL_SLOTS; i++) {
        ItemSlot *slot = &gRoomItems[i];

        if (slot->active && slot->owner == 0 && (slot->flags & BY_CHEAT)) {
            if (slot->obj != NULL || slot->proxy != 0) {
                ItemSlot_RemoveActor(i);
            }
            ItemSlot_Free(i);
        }
    }
}

/* ---- Enemies and the clock ------------------------------------------------------------------------------------------------------------------------------------------- */

static s32 kill_all(void) {
    s32 answer = CHEAT_NOBODY;
    Thing *t;

    for (t = gEnemyList; t != NULL; t = t->next) {
        DrawObjFull *enemy = (DrawObjFull *)t;

        if (!enemy->active || enemy->hp <= 0) {
            continue;
        }
        if (is_from_cheat(t)) {
            enemy_takes_side(t, SIDE_ENEMY);               /* a friend takes its step with nobody in the room, so it could not see who hit it */
        }
        if (enemy->hp == CANNOT_BE_KILLED && is_from_cheat(t)) {
            answer = CHEAT_WAS_DONE;
            if (!has_behaviour(t)) {
                t->hp = 0;                                 /* it only stands there and has no way to die: it is gone */
                t->visible = t->active = 0;
                continue;
            }
            enemy->hp = 1;
        }
        if (enemy->hp != CANNOT_BE_KILLED) {                 /* the scenario's own who cannot be killed are needed by it */
            enemy->damage = CANNOT_BE_KILLED;          /* a hit from us that it answers in its own way */
            enemy->hitterType = 0;
            enemy->hitterIndex = gGame.playerNo;
            enemy->hitStrength = 2;
            enemy->hitPending = 1;
            answer = CHEAT_WAS_DONE;
        }
    }
    return answer;
}

static s32 add_time(s32 minutes) {
    s32 answer = CHEAT_NO_CLOCK;
    s32 i;

    for (i = 0; i < CLOCKS; i++) {
        if (gScriptOptions[i] >= CLOCK_IS_LIMIT) {
            s32 steps = gScriptOptions[i] + minutes * MINUTE;

            gScriptOptions[i] = steps < MOST_STEPS ? steps : MOST_STEPS;
            answer = CHEAT_WAS_DONE;
        }
    }
    return answer;
}

/* `what` is a Cheat; `which` and `count` as its kind asks. Runs between two steps of the game. */
s32 port_cheat(s32 what, s32 which, s32 count) {
    s32 i;

    switch (what) {
    case CHEAT_HEAL:
        heal(us());
        break;
    case CHEAT_HEAL_ALL:
        for (i = 0; i < gCharacterCount; i++) {
            heal(&gPlayers[i]);
        }
        break;
    case CHEAT_GIVE:
    case CHEAT_DROP:
        return which >= ALL_ITEMS ? make_all(which, what == CHEAT_DROP) : make_item(which, count, what == CHEAT_DROP);
    case CHEAT_FILL:
        fill_ammunition();
        break;
    case CHEAT_CLEAR_ITEMS:
        clear_items();
        break;
    case CHEAT_SPAWN:
        return cheat_spawn(which, count, SIDE_ENEMY);
    case CHEAT_SPAWN_FRIEND:
        return cheat_spawn(which, count, SIDE_FRIEND);
    case CHEAT_SPAWN_ALONE:
        return cheat_spawn(which, count, SIDE_ALONE);
    case CHEAT_PERSON:
        return cheat_spawn_person(which);
    case CHEAT_KILL_ALL:
        return kill_all();
    case CHEAT_BRING_ALL:
        return bring_all();
    case CHEAT_GO_TO:
        if (which >= CHEAT_ROOMS) {
            return go_to_room(which & 0xFF, which >> 8 & 0xFFFF);
        }
        put_beside(us(), &gPlayers[which]);
        break;
    case CHEAT_MORE_TIME:
        return add_time(count);
    }
    return CHEAT_WAS_DONE;
}

/* ---- What stays on ------------------------------------------------------------------------------------------------------------------------------------------------------- */

enum { CANNOT_BE_HIT = 0xFF, WALLS_OFF = 1 };
void game_Char_StepMove(DrawObjFull *o);
void game_Enemy_UpdateAll(void);

/* Everybody's step: into the room's walls, and onto its floor. The game has a mark for walking through walls in its scenes. */
void Char_StepMove(DrawObjFull *o) {
    s32 walls_off = o == us() && cheat_on(CHEAT_NO_WALLS) && !(o->moveFlags & WALLS_OFF);

    if (walls_off) {
        o->moveFlags |= WALLS_OFF;
    }
    game_Char_StepMove(o);
    if (walls_off) {
        o->moveFlags &= ~WALLS_OFF;
    }
}

/* Whether nothing may hurt this one now */
s32 cheat_protects(DrawObjFull *o) {
    return o->type == 0 && cheat_on(o == us() ? CHEAT_GOD : CHEAT_PARTNERS_GOD);
}

void Enemy_UpdateAll(void) {
    s32 i;

    for (i = 0; i < gCharacterCount; i++) {
        if (cheat_protects(&gPlayers[i])) {
            gPlayers[i].noHitTimer = CANNOT_BE_HIT;
        } else if (gPlayers[i].noHitTimer == CANNOT_BE_HIT && was_protected[i]) {
            gPlayers[i].noHitTimer = 0;
        }
        was_protected[i] = cheat_protects(&gPlayers[i]);
    }
    if (!cheat_on(CHEAT_FREEZE)) {
        friends_follow_step();
        sides_step_aside();
        hold_beaten_enemies();
        hunted_step();
        game_Enemy_UpdateAll();
        sides_step();
    }
}

s32 game_Enemy_ApplyHitDamage(Thing *t, void *player, s16 limit);

s32 Enemy_ApplyHitDamage(Thing *t, void *player, s16 limit) {
    DrawObjFull *enemy = (DrawObjFull *)t;

    if (cheat_on(CHEAT_ONE_HIT) && enemy->damage > 0 && enemy->hitterType == 0 && enemy->hitterIndex == gGame.playerNo) {
        enemy->damage = CANNOT_BE_KILLED;
    }
    return game_Enemy_ApplyHitDamage(t, player, limit);
}

/* ---- The line of the first seconds ----------------------------------------------------------------------------------------------------------------------------------- */

static s16 key_shows_for;

void cheats_begin(void) {
    enum { SIX_SECONDS = 180 };

    key_shows_for = SIX_SECONDS;
}

/* "[`] Cheats", once a step in play, where the game writes its own lines */
void port_show_cheats_key(void) {
    enum { MIDDLE = 320, Y = 350, LETTER = 20, LONGEST = 48 };
    char line[LONGEST];

    if (key_shows_for <= 0) {
        return;
    }
    key_shows_for--;
    if (!key_sign("cheats", line, LONGEST - 8)) {
        return;
    }
    strcat(line, " Cheats");
    set_active_font_draw_order(-2);
    set_font_square_size(LETTER);
    set_active_font_palette_index(0);
    set_active_font_packed_rgba(0x80808080);
    set_active_font_cursor_xy(MIDDLE - text_width(line, LETTER) / 2, Y);
    draw_text_at_cursor((u8 *)line);
}
