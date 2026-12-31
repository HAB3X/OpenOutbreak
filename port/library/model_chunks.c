/* Finding a piece of a model file. The engine keeps these three private to chunk.c, but on the PS2 model_file.c calls them there too. */
#include "common.h"
#include "capcom/model_2.h"

ModelChunk *GetFileHeadAMO(u8 *file) {
    return (ModelChunk *)file;
}

/* The nth piece of this type inside another, or of any type. */
ModelChunk *GetSubDataAMO(ModelChunk *parent, s32 type, s32 n) {
    ModelChunk *piece = parent + 1;
    u32 i;

    for (i = 0; i < parent->count; i++) {
        if ((type == MODEL_CHUNK_ANY || piece->type == type) && n-- == 0) {
            return piece;
        }
        piece = MODEL_CHUNK_NEXT(piece);
    }
    return NULL;
}

/* 0 when there is one, -1 when there is none. */
s32 SearchDirectoryAMO(ModelChunk *parent, s32 type) {
    return GetSubDataAMO(parent, type, 0) != NULL ? 0 : -1;
}
