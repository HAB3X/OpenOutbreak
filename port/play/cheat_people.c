/* CHEATS: Spawn Person. One of the disc's special characters stands in the room, as the scenario's own people do. He says nothing, nobody has a script for him,
   and he is gone with the room. */
#include "game.h"
#include "npc.h"
#include "object.h"
#include "options.h"
#include "ver.h"
#include "port/play/cheats.h"
#include "port/play/foreign_enemies.h"

enum { RECORDS = 64, PLACES = 10, END_OF_LIST = 999, STAYS_OUT_OF_WALLS = 1, CAN_BE_PUSHED = 2, STANDS = 0 };
#define BESIDE 120.0f

/* A row of the disc's list of special characters, and one of the 64 rows that say how the scenario's people are */
typedef struct ExtraRow { u16 id; u8 character[10]; } ExtraRow;
typedef struct PersonRow { u8 active, room, unk2, variant; u16 model; u8 unk6[0x22 - 6]; u16 flags2; u8 unk24[0x78 - 0x24]; } PersonRow;
#ifdef VERSION_F2
#include "menus_collection_types.h"
extern UnlockFile D_0035A080[];
#define EXTRAS ((ExtraRow *)D_0035A080)
#else
extern u8 gNpcIdRecords[];
#define EXTRAS ((ExtraRow *)gNpcIdRecords)
#endif
extern DrawObjFull gPlayers[];
extern PersonRow gNpcRecords[];
extern Npc *gNpcList;
char *get_alternate_character_name(s32 n);
Npc *Npc_NewFromModel(u16 model);
void Npc_StepReduced(Npc *n);

/* The model of the next one, or -1 after the last */
s32 port_cheat_stranger(s32 wanted) {
    s32 i;

    for (i = 0; EXTRAS[i].id != END_OF_LIST; i++) {
        if (i == wanted) {
            return EXTRAS[i].id + 1;
        }
    }
    return -1;
}

char *port_cheat_stranger_name(s32 wanted) { return get_alternate_character_name(wanted); }

/* A row that neither the scenario nor anybody in the room has */
static s32 free_record(void) {
    s32 i;
    Npc *n;

    for (i = RECORDS - 1; i >= 0; i--) {
        for (n = gNpcList; n != NULL && n->slot != i; n = n->next) {
        }
        if (!gNpcRecords[i].active && n == NULL) {
            return i;
        }
    }
    return -1;
}

/* The game has ten places. */
static s32 has_place(void) {
    s32 count = 0;
    Npc *n;

    for (n = gNpcList; n != NULL; n = n->next) {
        count++;
    }
    return count < PLACES;
}

s32 cheat_spawn_person(s32 model) {
    const DrawObjFull *us = &gPlayers[gGame.playerNo];
    s32 record = free_record();
    f32 place[3];
    Npc *n;

    if (record < 0 || !has_place() || !cheat_find_floor(place, BESIDE)) {
        return CHEAT_TOO_MANY;
    }
    files_begin();
    n = Npc_NewFromModel(model);
    files_end();
    if (n == NULL) {
        return CHEAT_TOO_MANY;
    }
    memset(&gNpcRecords[record], 0, sizeof gNpcRecords[record]);
    gNpcRecords[record].flags2 = STAYS_OUT_OF_WALLS | CAN_BE_PUSHED;
    n->slot = record;
    n->pos[0] = place[0];
    n->pos[1] = place[1];
    n->pos[2] = place[2];
    n->rot[1] = us->rot[1] + 0x8000;
    n->way = STANDS;
    n->update = (void *)Npc_StepReduced;
    n->visible = 1;
    return CHEAT_WAS_DONE;
}
