// The watch on locals that are read before they are set (docs/UNSET.md). Code that tools/lower made with --watch-unset calls it.
#include "game_memory.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t mark = 0xE7B3C5A9;
static struct { const char *where; uint64_t times; } seen[4096];

static void tell(void) {
    for (unsigned i = 0; i < 4096; i++)
        if (seen[i].where)
            printf("unset\t%s\t%llu\n", seen[i].where, (unsigned long long)seen[i].times);
}

__attribute__((constructor)) static void begin(void) {
    const char *other = getenv("UNSET_MARK");
    if (other)
        mark = (uint32_t)strtoul(other, NULL, 16);
    atexit(tell);
}

void game_locals_unset(uint32_t frame, uint32_t size) {
    for (uint32_t i = 0; i < size; i += 4)
        memcpy(game_memory + frame + i, &mark, 4);
}

static void note(const char *where) {
    for (unsigned i = (unsigned)((uintptr_t)where >> 3) % 4096, n = 0; n < 4096; i = (i + 1) % 4096, n++) {
        if (!seen[i].where) {
            seen[i].where = where;
            printf("unset first\t%s\n", where);
        }
        if (seen[i].where == where) {
            seen[i].times++;
            return;
        }
    }
}

void game_read(const uint8_t *host, uint32_t size, const char *where) {
    uint64_t address = (uint64_t)(host - game_memory);
    if (size >= 4) {
        for (uint32_t i = 0; i + 4 <= size; i += 4) {
            uint32_t w;
            memcpy(&w, host + i, 4);
            if (w == mark) {
                note(where);
                return;
            }
        }
    } else if (address >= GAME_STACK_LOW && address < GAME_STACK_TOP) {
        for (uint32_t i = 0; i < size; i++)
            if (host[i] != (uint8_t)(mark >> 8 * ((address + i) & 3)))
                return;
        note(where);
    }
}

