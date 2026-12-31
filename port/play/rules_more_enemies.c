/* CUSTOM: more zombies than the scenario has. The list of enemies has a row for each, and the rows of a room stand together, so the others move up and all that
   knows a row by its number is told. A new one stands beside the one it was made after. */
#include "enemy_placement.h"
#include "game.h"
#include "thing.h"
#include "engine_starting_up_decls.h"
#include "player_4_decls.h"
#include "port/play/cheats.h"
#include "port/play/rules.h"

enum { ALL_SETS = 256, ALL_ROOMS = 128, MOST_ROWS = 250, MOST_IN_ROOM = 24, MOST_COPIES = 3, ORDERS = 8, OF_ENEMY = 2 };         /* the last: Mark.type */
#define BESIDE 80.0f

extern EnemySet gEnemySets[];
s32 is_plain_enemy(const EnemySet *set);                /* rules_enemies.c */
extern u8 D_007200B0[], D_00720030[];                   /* of each room: its first row, and how many it has */

/* Who comes through a window or out of the ground does so at a place made for one. */
static s32 can_have_company(const EnemySet *set) {
    return is_plain_enemy(set) && set->hiddenStep == 0;
}

/* How many are to be added in all, counted by all plain ones, and shared out among those that can have company */
static void share_out(s32 percent, u8 *copies) {
    s32 rows = gGame.enemySetCount;
    s32 more = 0;
    s32 round, i;

    for (i = 0; i < gGame.enemySetCount; i++) {
        copies[i] = 0;
        more += is_plain_enemy(&gEnemySets[i]);
    }
    more = more * (percent - NORMAL) / NORMAL;
    for (round = 0; round < MOST_COPIES; round++) {
        for (i = 0; i < gGame.enemySetCount && more > 0 && rows < MOST_ROWS; i++) {
            const EnemySet *set = &gEnemySets[i];

            if (can_have_company(set) && D_00720030[set->room] < MOST_IN_ROOM) {
                D_00720030[set->room]++;
                copies[i]++;
                rows++;
                more--;
            }
        }
    }
}

/* Scripts know an enemy by its group and its number in it. */
static s32 next_in_group(const EnemySet *rows, s32 count, u8 group) {
    s32 next = 0;
    s32 i;

    for (i = 0; i < count; i++) {
        if (rows[i].flag == group && rows[i].groupNumber >= next) {
            next = rows[i].groupNumber + 1;
        }
    }
    return next;
}

void add_enemies(s32 percent) {
    static EnemySet before[ALL_SETS];
    u8 copies[ALL_SETS], new_row[ALL_SETS], added[ALL_SETS];
    s32 count = gGame.enemySetCount;
    s32 rows = 0;
    s32 i, k;

    share_out(percent, copies);
    memcpy(before, gEnemySets, sizeof(before));
    memset(added, 0, sizeof(added));                    /* of each group */
    for (i = 0; i < count; i++) {
        new_row[i] = rows;
        if (i == 0 || before[i].room != before[i - 1].room) {
            D_007200B0[before[i].room] = rows;
        }
        for (k = 0; k <= copies[i]; k++, rows++) {
            EnemySet *set = &gEnemySets[rows];

            *set = before[i];
            set->index = set->unk27[0] = rows;
            set->unk42 = (set->unk42 + k) % ORDERS;
            if (k > 0) {
                set->groupNumber = next_in_group(before, count, set->flag) + added[set->flag]++;
            }
        }
    }
    gGame.enemySetCount = rows;
    for (i = 0; i < sizeof(gRoomEntityRegistry) / sizeof(*gRoomEntityRegistry); i++) {
        Mark *mark = &gRoomEntityRegistry[i];

        if (mark->used && mark->type == OF_ENEMY) {
            mark->id = new_row[mark->id];
        }
    }
}

/* ---- Beside each other ------------------------------------------------------------------------------------------------------------------------------------ */

s32 no_enemy_near(const f32 *place) {
    s32 first = D_007200B0[gOptions.room];
    s32 i;

    for (i = first; i < first + D_00720030[gOptions.room]; i++) {
        f32 across = gEnemySets[i].pos[0] - place[0], along = gEnemySets[i].pos[2] - place[2];

        if (gEnemySets[i].hp > 0 && across * across + along * along < BESIDE * BESIDE / 2) {
            return 0;
        }
    }
    return 1;
}

static s32 stands_in_another(const EnemySet *set) {
    const EnemySet *other;

    for (other = &gEnemySets[D_007200B0[gOptions.room]]; other < set; other++) {
        if (other->hp > 0 && other->pos[0] == set->pos[0] && other->pos[2] == set->pos[2]) {
            return 1;
        }
    }
    return 0;
}

void game_Placement_CreateRoomEnemies(void);

/* The room and its walls are there now. Whoever was here before stands where the game has put him down. */
void Placement_CreateRoomEnemies(void) {
    s32 first = D_007200B0[gOptions.room];
    s32 i, k;

    for (i = first; rule_now(RULE_ENEMIES) > NORMAL && i < first + D_00720030[gOptions.room]; i++) {
        EnemySet *set = &gEnemySets[i];
        f32 from[4], place[3];

        if (!can_have_company(set) || !stands_in_another(set)) {
            continue;
        }
        for (k = 0; k < 3; k++) {
            from[k] = set->pos[k];
        }
        from[3] = 1.0f;
        if (find_floor(from, set->rot[1], BESIDE, FOR_AN_ENEMY, place)) {
            for (k = 0; k < 3; k++) {
                set->pos[k] = place[k];
            }
        }
    }
    game_Placement_CreateRoomEnemies();
}
