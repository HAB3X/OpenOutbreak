/* More bones than the game's 1,152: a room of its own takes half of them, and each enemy that a cheat brings about sixty. Once the game's are gone the next
   come from here. What is given back goes where it came from. */
#include "common.h"

enum { BONES = 2400, BONE_SIZE = 0x190 };

static u8 bones[BONES][BONE_SIZE] __attribute__((aligned(16)));     /* matrices are copied by whole rows */
static u8 *free_bones[BONES];
static s32 free_count, is_ready;

u8 *game_take_node_block(void);
void game_return_node_block(u8 *bone);
void game_NodeBlocks_Reset(void);

static void all_free(void) {
    s32 i;

    for (i = 0; i < BONES; i++) {
        free_bones[i] = bones[i];
    }
    free_count = BONES;
    is_ready = 1;
}

void NodeBlocks_Reset(void) {
    game_NodeBlocks_Reset();
    is_ready = 0;
}

u8 *take_node_block(void) {
    u8 *bone = game_take_node_block();

    if (bone != NULL) {
        return bone;
    }
    if (!is_ready) {
        all_free();
    }
    return free_count > 0 ? free_bones[--free_count] : NULL;
}

void return_node_block(u8 *bone) {
    s32 i;

    if (bone < bones[0] || bone >= bones[BONES]) {
        game_return_node_block(bone);
        return;
    }
    for (i = 0; i < free_count; i++) {
        if (free_bones[i] == bone) {                    /* a model that shares its bones gives them back twice */
            return;
        }
    }
    memset(bone, 0, BONE_SIZE);
    free_bones[free_count++] = bone;
}
