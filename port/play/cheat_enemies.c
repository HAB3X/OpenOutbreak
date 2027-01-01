/* CHEATS: Spawn. An enemy is made as the game makes those of a room when somebody comes in (Placement_CreateRoomEnemies), from a copy of a row of the scenario's
   own list, so that it has the health and the habits it has here. A kind that this scenario has not comes with a row of its own scenario (foreign_enemies.c).
   The copy stands behind the rows of the list: no script and no room knows it, and the enemy is gone with the room. */
#include "enemy_placement.h"
#include "thing.h"
#include "object.h"
#include "game_enemies_placement_decls.h"
#include "engine_starting_up_decls.h"
#include "session_keeping_players_in_step_decls.h"
#include "enums/actor_type.h"
#include "enums/enemy_type.h"
#include "port/play/cheat_names.h"
#include "sgl.h"
#include "port/play/cheats.h"
#include "port/play/foreign_enemies.h"
#include "port/play/rules.h"

enum { ALL_ROWS = 256, BODIES = 50, NOBODY = 0xFF, NEVER_CALLED = 255, NO_TIMER = 0xFF, CANNOT_BE_KILLED = 0x7FFF, OFF_ROUTE = 0xFF };
enum { FIRST_GROUP = 2, FEW_ENOUGH = 46 };              /* the rest of the bodies are for the game's own */
#define A_FEW_STEPS 450.0f          /* so that nobody is held before he can lift his weapon */
#define IN_A_SMALL_ROOM 220.0f

extern DrawObjFull gPlayers[];
extern EnemySet gEnemySets[];
extern u8 gEnemySetTimer[];
extern Thing *gEnemyList;
void Enemy_SetUpFromSet(Thing *t, EnemySet *e);
void Enemy_LoadTargetPriorities(Thing *t);
s8 read_thing_variant_signed(Thing *t);
void Enemy_LoadAssets(u8 n, u8 slot, u8 type, u8 def, s32 shared);
#ifdef VERSION_F2
u8 Enemy_IsTypeAllowed(u8 kind);
#define IS_SHARED(kind) Enemy_IsTypeAllowed(kind)
void Actor_DrawByKind(void *o);
#define DRAW Actor_DrawByKind
#else
extern s32 D_006D6150[];
#define IS_SHARED(kind) ((D_006D6150[(kind) >> 5] & (1 << ((kind) & 0x1F))) != 0)
void Actor_DrawByKind(void *o);
#define DRAW Actor_DrawByKind
#endif

/* The row of the list that the next one of this kind is copied from; null when the scenario has none. */
static EnemySet *pattern_of(s32 kind) {
    s32 i;

    for (i = 0; i < gGame.enemySetCount; i++) {
        if (gEnemySets[i].type == kind && gEnemySets[i].maxHp > 0 && gEnemySets[i].maxHp != CANNOT_BE_KILLED) {
            return &gEnemySets[i];
        }
    }
    return NULL;
}

s32 port_cheat_enemy(s32 kind) { return pattern_of(kind) != NULL || foreign_enemy_exists(kind); }

/* Whether one of this kind is in the room, so that its sounds are there */
static s32 is_heard(s32 kind) {
    Thing *t;

    for (t = gEnemyList; t != NULL && t->kind != kind; t = t->next) {
    }
    return t != NULL;
}

/* A row, and a place for a body's model, that no enemy in the room uses */
static s32 free_row(void) {
    s32 row;
    Thing *t;

    for (row = ALL_ROWS - 1; row >= gGame.enemySetCount; row--) {
        for (t = gEnemyList; t != NULL && t->set != row; t = t->next) {
        }
        if (t == NULL) {
            return row;
        }
    }
    return -1;
}

static s32 free_body(void) {
    s32 body, count = 0;
    Thing *t;

    for (t = gEnemyList; t != NULL; t = t->next) {
        count++;
    }
    for (body = 0; count < FEW_ENOUGH && body < BODIES; body++) {
        for (t = gEnemyList; t != NULL && t->slot != body; t = t->next) {
        }
        if (t == NULL) {
            return body;
        }
    }
    return -1;
}

s32 is_from_cheat(const Thing *t) { return t->set >= gGame.enemySetCount; }
s32 has_behaviour(const Thing *t) { return D_006D7040[t->kind] != 0; }

/* Each enemy looks at people in an order of its own, one of eight; the rows that are copied mostly have the first, which begins with the player. */
enum { ORDERS = 8 };
static s32 order_of_next;

/* `what`: its kind, and above that which of its looks, from 1; 0: as the one that is copied */
static s32 make_one(s32 what, const f32 *place, s32 heading, Side side) {
    s32 kind = what & 0xFF, look = what >> 8;
    EnemySet *pattern = pattern_of(kind);
    s32 row = free_row(), body = free_body();
    s32 new_sounds = !is_heard(kind), variant;
    EnemySet *e = &gEnemySets[row];
    EnemySet foreign;
    Thing *t;
    s32 i;

    if (pattern == NULL && foreign_enemy_pattern(&foreign, kind)) {
        pattern = &foreign;
    }
    variant = look != 0 ? look - 1 : pattern != NULL ? pattern->variant : 0;
    if (row < 0 || body < 0 || pattern == NULL || !enemy_files_ready(kind, variant) || (t = Enemy_Alloc(1)) == NULL) {
        return 0;
    }
    *e = *pattern;
    e->variant = variant;
    e->index = row;
    e->unk27[0] = row;
    e->obj = t->index;
    e->room = gOptions.room;
    e->pos[0] = place[0];
    e->pos[1] = place[1];
    e->pos[2] = place[2];
    e->rot[0] = 0;
    e->rot[1] = heading;
    e->hp = e->maxHp;
    e->flag = NEVER_CALLED;
    e->always = e->scripted = e->hiddenStep = e->dead = e->posture = e->startDelay = 0;
    e->released = 1;
    if (kind == ENEMY_ZOMBIE) {
        e->unk46 = MOVES_FREELY;                        /* the row copied from may follow a script or zones that only its own room has */
    }
    e->routeNode = OFF_ROUTE;
    e->unk42 = order_of_next;
    gEnemySetTimer[row] = NO_TIMER;

    t->active = 1;
    t->type = ACTOR_TYPE_ENEMY;
    t->kind = kind;
    t->update = D_006D7110[D_006D7040[kind]];
    t->draw = (void *)DRAW;
    t->slot = body;
    t->model = &D_0042A2C0[body];
    for (i = 0; i < 4; i++) {
        t->color[i] = 0xFF;
    }
    t->unkCA0 = -1;
    t->unkCA1 = 0xFF;
    Enemy_SetUpFromSet(t, e);
    Enemy_LoadTargetPriorities(t);
    t->room = gOptions.room;
    t->unk554 = kind == ENEMY_ZOMBIE ? FIRST_GROUP + body : 0;
    t->variant = read_thing_variant_signed(t);
    Enemy_LoadAssets(t->form, t->slot, t->kind, t->def, IS_SHARED(kind));
    if (t->model->buf == NULL || t->model->motionHandle == 0) {
        t->active = 0;                                  /* no memory was left for it */
        return 0;
    }
    t->model->unk1464 = NULL;
    t->model->unk1460 = NULL;
    if (Character_LoadDataBlock((DrawObjFull *)t, 2, t->kind) != 0) {
        Char_DataLoadHook(t, t->slot + 4);
    }
    for (i = 0; i < t->model->nparts; i++) {
        t->parts[i] = 1;
    }
    t->unk54E = t->kind;
    enemy_take_moves(t);
    if (new_sounds) {
        enemy_sounds_for_room();
    }
    enemy_takes_side(t, side);
    return 1;
}

s32 make_enemy(s32 what, const f32 *place, s32 heading, Side side) {
    s32 made;

    enemy_files_are_for_cheat(1);
    made = make_one(what, place, heading, side);
    enemy_files_are_for_cheat(0);
    return made;
}

/* A place for one more: free floor straight ahead or to the sides, at first some steps away, then nearer. In a narrow or crowded room any place that people
   walk by will do, one after the other. 0: this room has none */
s32 place_for_enemy(f32 *place) {
    static const f32 steps_away[] = {A_FEW_STEPS, IN_A_SMALL_ROOM, 130.0f};
    static s32 last;
    const SglRoom *room = &gPartnerRooms[gOptions.room];
    s32 i;

    for (i = 0; i < sizeof steps_away / sizeof *steps_away; i++) {
        if (cheat_find_floor(place, steps_away[i])) {
            return 1;
        }
    }
    for (i = 0; i < room->nplaces; i++) {
        const SglPlace *there = &room->places[++last % room->nplaces];

        if (there->used) {
            memcpy(place, there->pos, 3 * sizeof *place);
            return 1;
        }
    }
    return 0;
}

s32 cheat_spawn(s32 kind, s32 count, Side side) {
    DrawObjFull *o = &gPlayers[gGame.playerNo];
    s32 wanted = count > 0 ? count : 1;
    s32 made = 0;
    f32 place[3];

    files_begin();
    while (made < wanted && place_for_enemy(place)) {
        static s32 turn;

        order_of_next = turn++ % ORDERS;                    /* some go for the partners first */
        if (!make_enemy(kind, place, o->rot[1] + 0x8000, side)) {
            break;
        }
        made++;
    }
    order_of_next = 0;
    files_end();
    return made == wanted ? CHEAT_WAS_DONE : made ? CHEAT_ONLY_SOME : CHEAT_TOO_MANY;
}
