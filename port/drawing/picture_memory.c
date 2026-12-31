/* The memory that a step's picture is put together in: matrices, lights and orders for all that is drawn. The PS2 had 512 KB for it, twice in turn, which is
   enough for the few that a room of the disc holds. With a crowd in the room the game wrote on past the end. */
#include "common.h"
#include "ps2mem.h"
#include "system.h"

enum { START = 0x0E000000, HALF = 0x800000 };                   /* GAME_PICTURES in runtime/game_memory.h */

/* This step's half, from its beginning */
void flPS2SystemTmpBuffFlush(void) {
    flPs2State.bufBase = START + flPs2State.bufIndex * HALF;
    flPs2State.bufCur = flPs2State.bufBase;
    flPs2State.bufEnd = flPs2State.bufBase + HALF;
}
