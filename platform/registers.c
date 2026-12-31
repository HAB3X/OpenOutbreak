// The hardware's own addresses that the game writes to directly. They are plain memory here: what the game puts there stays, and
// copier.c and tv.c keep the bits that change by themselves. All other hardware addresses are shut and stop the program.
#include "port.h"

void registers_start(void) {
    static const struct { uint32_t start, size; const char *what; } areas[] = {
        {0x10000000, 0x4000, "the timers, which the start-up only sets and never reads"},
        {0x10008000, 0x8000, "the copier"},
        {0x12000000, 0x4000, "the graphics chip"},
    };
    for (unsigned i = 0; i < COUNT(areas); i++)
        if (!game_memory_open(areas[i].start, areas[i].size))
            stop_program("the system gave no memory for the registers of %s", areas[i].what);
}
