/* The game's copy, clear and fill loops. Like the originals they work upwards, one step at a time, and test the count after
   the first step: overlapping blocks repeat as they do on the PS2, and a count of 0 is a fault in the caller. */
#include "rows.h"

typedef struct { u32 w[4]; } Words4;
typedef struct { u32 w[8]; } Words8;
typedef struct { u64 d[2]; } Doubles2;
typedef struct { u64 d[4]; } Doubles4;
typedef struct { Row r[2]; } Rows2;
typedef struct { Row r[4]; } Rows4;

#define COPY_LOOP(name, type, place)                          \
    void name(const void *from, void *to, s32 count) {        \
        const type *in = (const type *)place(from);           \
        type *out = (type *)place(to);                        \
        do {                                                  \
            type step = *in++;                                \
            *out++ = step;                                    \
        } while (--count != 0);                               \
    }
#define ANYWHERE(p) (p)

COPY_LOOP(flPS2_Mem_move, u32, ANYWHERE)
COPY_LOOP(flPS2_Mem_move16, Words4, ANYWHERE)
COPY_LOOP(flPS2_Mem_move16_8A, Doubles2, ANYWHERE)
COPY_LOOP(flPS2_Mem_move16_16A, Row, rows_at)
COPY_LOOP(flPS2_Mem_move32, Words8, ANYWHERE)
COPY_LOOP(flPS2_Mem_move32_8A, Doubles4, ANYWHERE)
COPY_LOOP(flPS2_Mem_move32_16A, Rows2, rows_at)
COPY_LOOP(flPS2_Mem_move64, Rows4, rows_at)

void flPS2_Fill_Mem(u32 *to, s32 count, u32 value) {
    do {
        *to++ = value;
    } while (--count != 0);
}

void flPS2_Clear_Mem(u32 *to, u32 count) {
    flPS2_Fill_Mem(to, count, 0);
}

void flPS2_Fill_Mem16_16A(u128 *to, s32 count, u128 value) {
    u128 *out = (u128 *)rows_at(to);

    do {
        *out++ = value;
    } while (--count != 0);
}

void flPS2_Clear_Mem16_16A(u128 *to, s32 count) {
    flPS2_Fill_Mem16_16A(to, count, 0);
}
