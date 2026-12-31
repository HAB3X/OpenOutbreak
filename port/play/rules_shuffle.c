/* CUSTOM's Randomizer: what lies and who waits in a scenario change places among themselves, by the code of the page. Nothing is added or lost, and the same
   code deals the same way everywhere: online every player's program does it for itself, from the same lists. */
#include "enemy.h"
#include "game.h"
#include "item.h"
#include "enums/enemy_type.h"
#include "port/play/rules.h"

enum { ALL_SLOTS = 256, ALL_SETS = 256, SCENARIOS_OWN = 10000, CANNOT_BE_KILLED = 0x7FFF };
enum { HEALING = 1, AMMUNITION = 3 };                   /* ItemSlot_GetClass: between them the weapons; 4 is all else */
enum { FOR_ITEMS = 1, FOR_ENEMIES = 2 };
enum { ENEMY_HYENA = 65 };                              /* it does all that a dog does, with the dog's own code */

extern EnemySet gEnemySets[];
s32 ItemSlot_GetClass(u8 i);

/* ---- Chance --------------------------------------------------------------------------------------------------------------------------------------------- */

static u32 chance;

static u32 next_chance(void) {
    chance ^= chance << 13;
    chance ^= chance >> 17;
    chance ^= chance << 5;
    return chance;
}

/* Each list has its own row of numbers, so that turning on one shuffle leaves the other as it was. */
static void begin_chance(s32 what) {
    s32 i;

    chance = rules_code() * 4 + what;
    for (i = 0; i < 16; i++) {                          /* codes that are close to each other begin alike */
        next_chance();
    }
}

/* ---- Items ------------------------------------------------------------------------------------------------------------------------------------------------ */

/* Weapons, ammunition and medicine that lie on something. Keys, files and tools stay, and all that is the scenario's own: so the way through it is the same.
   What leans on a wall stays too. */
static s32 item_moves(s32 i) {
    enum { LIES_HERE = 1 };
    ItemSlot *slot = &gRoomItems[i];
    s32 class = ItemSlot_GetClass(i);

    return class >= HEALING && class <= AMMUNITION && (slot->flags & LIES_HERE) && slot->itemId < SCENARIOS_OWN && slot->unk14 == 0;
}

void shuffle_items(void) {
    u8 moving[ALL_SLOTS];
    s32 count = 0;
    s32 i;

    if (!rule_now(RULE_ITEM_SHUFFLE)) {
        return;
    }
    for (i = 0; i < ALL_SLOTS; i++) {
        if (item_moves(i)) {
            moving[count++] = i;
        }
    }
    begin_chance(FOR_ITEMS);
    for (; count > 1; count--) {
        ItemSlot *a = &gRoomItems[moving[count - 1]];
        ItemSlot *b = &gRoomItems[moving[next_chance() % count]];
        ItemSlot was = *a;

        a->itemId = b->itemId;
        a->type = b->type;
        a->count = b->count;
        b->itemId = was.itemId;
        b->type = was.type;
        b->count = was.count;
    }
}

/* ---- Enemies ---------------------------------------------------------------------------------------------------------------------------------------------- */

static s32 walks_the_floor(s32 type) {
    return type == ENEMY_ZOMBIE || type == ENEMY_DOG || type == ENEMY_LICKER || type == ENEMY_ALPHA_HUNTER || type == ENEMY_GAMMA_HUNTER || type == ENEMY_HYENA;
}

/* One that stands on the floor of its room from the beginning, whom no script moves and who follows nobody. Who comes through a window or hangs on a wall
   has a way in that only its own kind can go. */
static s32 enemy_moves(const EnemySet *set) {
    return walks_the_floor(set->type) && set->hp > 0 && set->hp != CANNOT_BE_KILLED && set->always == 0 && set->scripted == 0 && set->hiddenStep == 0 &&
           set->posture == 0 && (set->type != ENEMY_ZOMBIE || set->unk46 == MOVES_FREELY);
}

/* `who` with everything that belongs to the place: where it is, the scripts' names for it, and its way through the room */
static EnemySet put_in_place_of(const EnemySet *who, const EnemySet *place) {
    EnemySet set = *who;
    s32 i;

    set.index = place->index;
    set.flag = place->flag;
    set.groupNumber = place->groupNumber;
    set.released = place->released;
    set.room = place->room;
    for (i = 0; i < 2; i++) {
        set.rot[i] = place->rot[i];
        set.unk27[i] = place->unk27[i];
    }
    for (i = 0; i < 3; i++) {
        set.pos[i] = place->pos[i];
        set.unk23[i] = place->unk23[i];
    }
    set.nextPlace = place->nextPlace;
    set.routeGroup = place->routeGroup;
    set.routeNode = place->routeNode;
    set.roomWait = place->roomWait;
    set.startDelay = place->startDelay;
    return set;
}

void shuffle_enemies(void) {
    s16 moving[ALL_SETS];
    s32 count = 0;
    s32 i;

    if (!rule_now(RULE_ENEMY_SHUFFLE)) {
        return;
    }
    for (i = 0; i < gGame.enemySetCount; i++) {
        if (enemy_moves(&gEnemySets[i])) {
            moving[count++] = i;
        }
    }
    begin_chance(FOR_ENEMIES);
    for (; count > 1; count--) {
        EnemySet *a = &gEnemySets[moving[count - 1]];
        EnemySet *b = &gEnemySets[moving[next_chance() % count]];
        EnemySet was = *a;

        *a = put_in_place_of(b, &was);
        *b = put_in_place_of(&was, b);
    }
}
