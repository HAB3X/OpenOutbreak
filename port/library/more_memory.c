/* A second store of memory for models, textures and motions. The game's own has 14 MB, of which three people and a room take 12.6; eight need about 17. What
   does not fit in the first any more, even tidied, goes into the second. As long as it fits, all is as in the original. */
#include "common.h"
#include "plmem.h"

enum { START = 0x0C400000, END = 0x0DC00000 };       /* GAME_MORE_MEMORY in runtime/game_memory.h */
enum { BLOCKS = 4096, ALIGNED = 0x40 };         /* as the first store has them; its handles are 1 to BLOCKS, ours follow */

static Heap more;
static HeapBlock blocks[BLOCKS];

s32 game_mflRegister(u32 size);
u32 game_mflRetrieve(s32 handle);
s32 game_mflRelease(s32 handle);
u32 game_mflCompact(void);

/* The engine asks this one last, after tidying. */
s32 mflRegister(u32 size) {
    s32 handle = game_mflRegister(size);

    if (handle != 0 || size == 0) {
        return handle;
    }
    if (more.cnt == 0) {
        plmemInit(&more, blocks, BLOCKS, START, END - START, ALIGNED, 1);
    }
    handle = plmemRegisterS(&more, size);
    return handle != 0 ? BLOCKS + handle : 0;
}

u32 mflRetrieve(s32 handle) {
    return handle > BLOCKS ? plmemRetrieve(&more, handle - BLOCKS) : game_mflRetrieve(handle);
}

s32 mflRelease(s32 handle) {
    return handle > BLOCKS ? plmemRelease(&more, handle - BLOCKS) : game_mflRelease(handle);
}

u32 mflCompact(void) {
    if (more.cnt != 0) {
        plmemCompact(&more);
    }
    return game_mflCompact();
}
