/* What an enemy needs that comes with its scenario or its room, for one that is made elsewhere (docs/CUSTOM.md, Spawn). The program of every kind is always
   there, and so are all models, pictures and movements on the disc. The row of a scenario's list, the shared copy of a model and the sounds are not. */
#include "enemy_placement.h"
#include "enemyload_decls.h"
#include "game_enemies_placement_decls.h"
#include "engine_starting_up_decls.h"
#include "enums/enemy_type.h"
#include "port/play/foreign_enemies.h"
#include "port/play/rules.h"

enum { LIST_ROW = 0x60, HABITS = 10, SIGHTS = 6, SIZES = 3, HEALTH_STEPS = 8, CANNOT_BE_KILLED = 0x7FFF, MOST_HEALTH = 0x7FFE, SIZE_FROM = 0x31 };
enum { NO_FILE = 0xFF, NO_MOVES = 0xFF, BANKS = 6, MORE_BANKS = 24, MOVES = 200, EXTRA_FILES = VER(50, 27), EXTRA_MOVES = 500, IS_LOADED = 2, ALL_MOVES = 1600, READ_MOVES = 0x20001, MODEL_SLOTS = 64, OF_ENEMIES = 1, ENEMY_KEYS = 0x1200, HELD_BY_SCENARIO = 0x80000002 };
enum { WORK_MEMORY = 0x2FF000 };                        /* what lies above it belongs to effects and scenes */
enum { ALL_KINDS = 66, KINDS_WITH_SOUND = 4, SOUND_LIST = 8, ZOMBIE_SOUNDS_MIXED = 2, ZOMBIE_SOUNDS = 3, ZOMBIE_SOUNDS_FEW = 4, SPECIAL_ZOMBIE = 0x59 };

extern Thing *gEnemyList;
s32 enemy_row_from_disc(s32 kind, u8 *to);              /* platform/enemy_lists.c */
s32 load_enemy_model_and_textures(Slot1468 *owner, u16 id, u16 texId, u32 flags, s32 shared);
void load_enemy_type_sounds(u8 *types);
void set_current_asset_registry_key(s32 key);
s32 copy_enemy_motion_slot(EnemyMotions *to, u16 kind, s32 variant, u16 bank);
void decode_motion_file_8_groups(u16 *file, EnemyMotions *to, u32 size, s32 moves, s32 base);
extern char *D_00358110[];                              /* the files of extra moves */
s32 enemy_motion_is_cached(u16 anim);
void release_all_motion_handles(u16 *anims);
void release_500_motion_tokens(u16 *anims);
void game_release_motion_store_pairs(void);
#ifdef VERSION_F2
s8 Enemy_IsTypeAllowed(s32 kind);
#define IS_SHARED(kind) Enemy_IsTypeAllowed(kind)
enum { FLEA = 0x12 };
#else
#define IS_SHARED(kind) ((D_006D6150[(kind) >> 5] & (1 << ((kind) & 0x1F))) != 0)
#endif

/* ---- Its row ------------------------------------------------------------------------------------------------------------------------------------------------ */

s32 foreign_enemy_exists(s32 kind) { return enemy_row_from_disc(kind, NULL); }

static s32 health_of(s32 kind, s32 step) {
    s32 health = part_of(D_006F5EC0[kind][gGameDifficulty[0] & 3][step], rule_now(RULE_ENEMY_HEALTH));

    return health < MOST_HEALTH ? health : MOST_HEALTH;
}

/* As Placement_LoadEnemyList does it for every row of its own list */
s32 foreign_enemy_pattern(EnemySet *e, s32 kind) {
    u8 row[LIST_ROW];
    s32 i;

    if (!enemy_row_from_disc(kind, row)) {
        return 0;
    }
    memset(e, 0, sizeof *e);
    e->type = kind;
    e->variant = row[0x03];
    e->unk5 = row[0x04];
    e->unk29 = row[0x1F];
    e->routeGroup = row[0x21];
    e->groupNumber = row[0x23];
    e->nextPlace = row[0x25];
    e->roomWait = row[0x44];
    e->unk46 = row[0x31];
    e->unk47 = row[0x32];
    for (i = 0; i < HABITS; i++) {
        e->params[i] = row[0x27 + i];
    }
    for (i = 0; i < SIGHTS; i++) {
        (&e->unk48)[i] = row[0x34 + i];
        (&e->unk4E)[i] = row[0x3B + i];
    }
    e->unk55 = row[0x42];
    e->unk56 = row[0x43];
    for (i = 0; i < SIZES; i++) {
        e->scale[i] = row[0x45 + i] ? row[0x45 + i] + SIZE_FROM : 0;
    }
    e->targetChoice = row[0x48];
    e->unk5B[0] = row[0x49];
    e->unk5B[1] = D_0023AFD0[row[0x4A]];
    e->unk5B[2] = row[0x4B];
#ifdef VERSION_F2
    e->unk5B[3] = row[0x4D];
#endif
    e->hp = e->maxHp = row[0x33] < HEALTH_STEPS ? health_of(kind, row[0x33]) : CANNOT_BE_KILLED;
    return 1;
}

void work_memory_keep(u8 *from, u32 size);              /* platform/enemy_lists.c */
void work_memory_back(void);

void files_begin(void) { work_memory_keep((u8 *)gOptions.workMemory, WORK_MEMORY); }
void files_end(void) { work_memory_back(); }

/* ---- Its files ----------------------------------------------------------------------------------------------------------------------------------------------- */

static s32 has_model_slot(u8 model) {
    s32 i, free = 0;

    for (i = 0; i < MODEL_SLOTS; i++) {
        if (gModelCache[i].refs == 0) {
            free = 1;
        } else if (gModelCache[i].group == OF_ENEMIES && gModelCache[i].id == model) {
            return 1;
        }
    }
    return free;
}

static s32 has_picture_slot(u8 pictures) {
    s32 i, free = 0;

    for (i = 0; i < MODEL_SLOTS; i++) {
        if (gTextureSetCache[i].refs == 0) {
            free = 1;
        } else if (gTextureSetCache[i].group == OF_ENEMIES && gTextureSetCache[i].id == pictures) {
            return 1;
        }
    }
    return free;
}

/* The movements of a kind are in one of the game's six banks. These are ours, for when all six are taken; the bytes of D_0048C030 count on into them. */
typedef struct {
    u8 count, per, state, unk3;
    u16 anims[EXTRA_MOVES];
} ExtraMoves;
static EnemyMotions more_moves[MORE_BANKS];
static ExtraMoves more_extra_moves[MORE_BANKS];

#ifdef VERSION_F2
/* File 2 has two files of movements for the hunter. Its scenarios name the whole one; the one for everybody else has no fall in it, so a hunter from a cheat would stay
   on its feet when it dies. The two names differ in the last number. */
s32 game_copy_enemy_motion_slot(EnemyMotions *to, u16 kind, s32 variant, u16 bank);
static s32 cheat_loads;

void enemy_files_are_for_cheat(s32 yes) { cheat_loads = yes; }

s32 copy_enemy_motion_slot(EnemyMotions *to, u16 kind, s32 variant, u16 bank) {
    enum { FROM_THE_END = 5 };                              /* "0.bin" */
    u16 *work = (u16 *)gOptions.workMemory;
    char name[128];

    if (game_copy_enemy_motion_slot(to, kind, variant, bank) == 1) {
        return 1;
    }
    if (!cheat_loads || kind != ENEMY_ALPHA_HUNTER) {
        return 0;
    }
    strcpy(name, D_00358050[gThingKinds[kind].defs[variant].unk2]);
    name[strlen(name) - FROM_THE_END] = '1';
    decode_motion_file_8_groups(work, to, Archive_ReadFile(name, work, READ_MOVES, 0), MOVES, 0);
    return 1;
}
#else
void enemy_files_are_for_cheat(s32 yes) {}
#endif

static s32 has_free_bank(void) {
    s32 i;

    for (i = 0; i < BANKS; i++) {
        if (D_0048FDB0[i].per == 0) {
            return 1;
        }
    }
    return 0;
}

/* As assign_enemy_motion_banks does it for its own six */
static s32 fill_own_bank(s32 kind, s32 file) {
    u8 *work = (u8 *)gOptions.workMemory;
    s32 bank, size;

    for (bank = 0; bank < MORE_BANKS && more_moves[bank].per != 0; bank++) {
    }
    if (bank == MORE_BANKS) {
        return 0;
    }
    if (copy_enemy_motion_slot(&more_moves[bank], kind, 0, BANKS + bank) != 1) {
        decode_motion_file_8_groups((u16 *)work, &more_moves[bank], Archive_ReadFile(D_00358050[file], work, READ_MOVES, 0), MOVES, 0);
    }
    if (file < EXTRA_FILES && (size = Archive_ReadFile(D_00358110[file], work, 1, 0)) > 0) {
        decode_motion_file_8_groups((u16 *)work, (EnemyMotions *)&more_extra_moves[bank], size, EXTRA_MOVES, 0);
        more_extra_moves[bank].state = IS_LOADED;
    }
    D_0048C030[kind] = BANKS + bank;
    return 1;
}

void enemy_take_moves(Thing *t) {
    s32 bank = D_0048C030[t->kind];
    u8 *extra;

    if (bank == NO_MOVES) {
        return;
    }
    t->anims = bank < BANKS ? &D_0048FDB0[bank] : &more_moves[bank - BANKS];
    t->layerCount = t->anims->per;
    extra = bank < BANKS ? D_0048E620[bank] : (u8 *)&more_extra_moves[bank - BANKS];
    t->motions[0] = VER(1, extra[1] != 0) ? extra : NULL;                     /* File 2 looks before it takes them */
}

/* The enemies of a room are let go of. Movements that a motion slot still holds stay, as with the game's own banks. */
void release_motion_store_pairs(void) {
    s32 bank, i;

    game_release_motion_store_pairs();
    for (bank = 0; bank < MORE_BANKS; bank++) {
        if (more_moves[bank].per != 0) {
            for (i = 0; i < ALL_MOVES && !enemy_motion_is_cached(more_moves[bank].anims[i]); i++) {
            }
            if (i == ALL_MOVES) {
                release_all_motion_handles(more_moves[bank].anims);
            }
            release_500_motion_tokens(more_extra_moves[bank].anims);
        }
    }
    memset(more_moves, 0, sizeof more_moves);
    memset(more_extra_moves, 0, sizeof more_extra_moves);
}

/* A kind whose models are shared takes a copy of one that a room change has loaded (reconcile_enemy_asset_caches). That one is loaded here when it is missing;
   the next room change lets go of it. The other kinds load their own, and all load their movements, once they are made (Enemy_LoadAssets). */
s32 enemy_files_ready(s32 kind, s32 variant) {
    ThingDef *look = &gThingKinds[kind].defs[variant];

    if ((look->model != NO_FILE && !has_model_slot(look->model)) || (look->tex != NO_FILE && !has_picture_slot(look->tex)) ||
        (look->unk2 != NO_FILE && D_0048C030[kind] == NO_MOVES && !has_free_bank() && !fill_own_bank(kind, look->unk2))) {
        return 0;
    }
    if (look->model == NO_FILE || !IS_SHARED(kind)) {
        return 1;
    }
    set_current_asset_registry_key(ENEMY_KEYS);
    set_model_load_render_state();
    return load_enemy_model_and_textures(NULL, look->model, look->tex, HELD_BY_SCENARIO, look->shared);
}

/* ---- Its sounds ---------------------------------------------------------------------------------------------------------------------------------------------- */

/* The game loads them as a room begins (the end of Placement_CreateRoomEnemies): one set for each kind, and for zombies by who is among them.
   There is room for four: those who came last. */
void enemy_sounds_for_room(void) {
    u8 sounds[SOUND_LIST], heard[ALL_KINDS], order[ALL_KINDS];
    s32 zombies = ZOMBIE_SOUNDS_FEW;
    s32 count = 0, last = 0;
    s32 kind;
    Thing *t;

    memset(sounds, 0, sizeof sounds);
    memset(heard, 0, sizeof heard);
    for (t = gEnemyList; t != NULL; t = t->next) {
        heard[t->kind] = t->variant;
        order[t->kind] = ++last;
        if (t->variant == SPECIAL_ZOMBIE) {
            zombies = ZOMBIE_SOUNDS_MIXED;
        } else if (t->variant != 0 && t->variant != 2 && t->variant != 3 && zombies == ZOMBIE_SOUNDS_FEW) {
            zombies = ZOMBIE_SOUNDS;
        }
    }
    while (count < KINDS_WITH_SOUND) {
        s32 newest = -1;

        for (kind = 0; kind < ALL_KINDS; kind++) {
            if (heard[kind] != 0 && (newest < 0 || order[kind] > order[newest])) {
                newest = kind;
            }
        }
        if (newest < 0) {
            break;
        }
        sounds[count++] = newest == ENEMY_ZOMBIE ? zombies : heard[newest];
        heard[newest] = 0;
    }
    load_enemy_type_sounds(sounds);
}
