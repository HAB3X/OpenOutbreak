/* Somebody joins in the middle of a scenario: what the game does for each person as a scenario loads, for this one alone. */
#include "game.h"
#include "item.h"
#include "object.h"
#include "options.h"
#include "world_state.h"
#include "motion.h"
#include "ver.h"
#include "port/play/more_players.h"
#include "port/play/person_joins.h"

enum { PLACES = 8, FOUR = 4, ITEMS = 0x100, STARTS_STANDING = 1, NOT_LOADED = 0xFF };
/* The files are read into the game's work memory, where the room's own file lies in play. It waits meanwhile behind the second store of models
   (GAME_WORK_WAITS in runtime/game_memory.h). */
enum { WORK_SIZE = 0x380000, WORK_WAITS_AT = 0x0DC00000 };

extern DrawObjFull gPlayers[];
extern u32 gCharacterCount;
s32 get_session_mode_byte(void);
u32 mark_players_in_session(void);
void CharModel_EnsureSlot(s32 slot, DrawObjFull *obj);
void refresh_spk_spm_resource_tables(void);
#ifdef VERSION_F2
void Player_ResetProgressF2(DrawObjFull *obj);
void Char_ResetForRoomChange(DrawObjFull *obj);
void WeaponSound_LoadBank(DrawObjFull *obj);
void load_character_voice_bank(DrawObjFull *obj);
void request_voice_member(s32 id, s32 n);
#define load_voice(player, character) request_voice_member(speech_slot(player), character)
#define load_weapon_sounds WeaponSound_LoadBank
#define load_voice_sounds load_character_voice_bank
#define reset_progress Player_ResetProgressF2
#define start_in_room Char_ResetForRoomChange
#else
void Player_ResetProgress(DrawObjFull *obj);
void Player_RoomStart(DrawObjFull *p);
void load_actor_weapon_sound_bank_sync(DrawObjFull *obj);
void load_actor_voice_bank_slot4_plus(DrawObjFull *obj);
void load_voice_archive_slot(s32 player, s32 kind);
#define load_voice load_voice_archive_slot
#define load_weapon_sounds load_actor_weapon_sound_bank_sync
#define load_voice_sounds load_actor_voice_bank_slot4_plus
#define reset_progress Player_ResetProgress
#define start_in_room Player_RoomStart
extern char D_002383B0[];                    /* the name of a character's own moves */
extern MotionSet gCharacterMotionSets[];
s32 Archive_ReadFile(const char *name, void *to, u32 mode, s32 most);
void decode_motion_file_20_groups(u16 *file, MotionSet *set, s32 size, u8 mode);
#endif

/* File 2 loads a character's own moves with the model, File 1 with the first room. Whoever else is this character has brought them already. */
static void load_moves(const DrawObjFull *person) {
#ifndef VERSION_F2
    enum { INTO_WORK_MEMORY = 0x20001, OF_THE_ROOM = 1 };
    char name[128];
    s32 i;

    for (i = 0; i < person->kind; i++) {
        if (gPlayers[i].character == person->character) {
            return;
        }
    }
    sprintf(name, D_002383B0, person->character);
    i = Archive_ReadFile(name, (void *)gOptions.workMemory, INTO_WORK_MEMORY, 0);
    decode_motion_file_20_groups((u16 *)gOptions.workMemory, &gCharacterMotionSets[person->character], i, OF_THE_ROOM);
#endif
}

/* With the fifth person the scenario's own people get other numbers as owners of items (npc_owner). What they hold already moves along. */
static void count_one_more(void) {
    s32 was = npc_owner(), i;

    gCharacterCount++;
    gGame.unkBF = gCharacterCount;
    for (i = 0; i < ITEMS; i++) {
        if (gRoomItems[i].active != 0 && gRoomItems[i].owner >= was) {
            gRoomItems[i].owner += npc_owner() - was;
        }
    }
}

static void load(DrawObjFull *person) {
    s32 set_up = gGame.charactersSetUp;

    memcpy((void *)WORK_WAITS_AT, (void *)gOptions.workMemory, WORK_SIZE);
    load_voice(person->kind, person->character);
    gGame.charactersSetUp = 0;               /* or the model comes without the rest of the person */
    CharModel_EnsureSlot(person->kind, person);
    load_moves(person);
    gGame.charactersSetUp = set_up;
    load_weapon_sounds(person);
    load_voice_sounds(person);
    gWorldState.speechPlayed = NOT_LOADED;
    refresh_spk_spm_resource_tables();
    memcpy((void *)gOptions.workMemory, (void *)WORK_WAITS_AT, WORK_SIZE);
}

static s32 is_here_already(s32 character, s32 model) {
    s32 i;

    for (i = 0; i < (s32)gCharacterCount; i++) {
        if (gPlayers[i].character == character && gPlayers[i].npcModel == model) {
            return 1;
        }
    }
    return 0;
}

DrawObjFull *person_joins(s32 character, s32 model) {
    DrawObjFull *leader = &gPlayers[gGame.playerNo];
    DrawObjFull *person = &gPlayers[gCharacterCount];
    s32 place = gCharacterCount;

    if (place >= PLACES || get_session_mode_byte() != 0 || is_here_already(character, model)) {
        return NULL;
    }
    memset(person, 0, sizeof *person);
    person->kind = place;
    person->character = character;
    person->npcModel = model;
    person->isNpc = 1;
    person->room = leader->room;
    count_one_more();
    load(person);
    reset_progress(person);
    mark_players_in_session();
    *(Vec3 *)person->pos = *(Vec3 *)leader->pos;
    person->rot[1] = leader->rot[1];
    person->flags |= STARTS_STANDING;
    start_in_room(person);
    return person;
}
