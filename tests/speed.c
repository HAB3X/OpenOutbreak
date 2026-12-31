// Times the pieces of work in speed_kernels.c: built the ordinary way (8-byte pointers) and lowered (4-byte ones).
//
//   speed        prints nanoseconds for each, the best of many runs, and stops if the two give different answers
#include "../runtime/game_memory.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef int (*Ordinary)(void *, int);
#define KERNELS(X) X(speed_list_in_cache, 1000) X(speed_list_in_memory, 1000) X(speed_bones, 100) X(speed_grid, 50) X(speed_unpack, 50)
#define DECLARE(name, rounds) int name(void *, int); uint32_t GAME_CALL g_##name(uint32_t, uint32_t);
KERNELS(DECLARE)
int speed_arena_size(void);
void speed_setup(void *);
void GAME_CALL g_speed_setup(uint32_t);
uint32_t GAME_CALL g_speed_arena_size(void);

void game_function_started(const char *name) { (void)name; }

void game_outside_call(uint32_t address, const char *kinds, const void *arguments, void *result) {
    (void)kinds; (void)arguments; (void)result;
    fprintf(stderr, "speed: a call to %08X\n", address);
    exit(2);
}

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e9 + t.tv_nsec;
}

int main(void) {
    enum { RUNS = 40, GAME_ARENA = 0x00100000 };
    if (!game_memory_start())
        return 2;
    game_place_program(NULL, 0, 0);
    void *arena = calloc(1, speed_arena_size());
    speed_setup(arena);
    if (g_speed_arena_size() > GAME_RAM_SIZE - GAME_ARENA) return 2;
    g_speed_setup(GAME_ARENA);
    int wrong = 0;
    game_float_mode(true);
#define TIME(name, rounds)                                                                                          \
    {                                                                                                               \
        double ordinary = 1e18, lowered = 1e18;                                                                     \
        int a = 0, b = 0;                                                                                           \
        for (int i = 0; i < RUNS; i++) {                                                                            \
            double t0 = now();                                                                                      \
            a = name(arena, rounds);                                                                                \
            double t1 = now();                                                                                      \
            b = (int)g_##name(GAME_ARENA, rounds);                                                                  \
            double t2 = now();                                                                                      \
            if (t1 - t0 < ordinary) ordinary = t1 - t0;                                                             \
            if (t2 - t1 < lowered) lowered = t2 - t1;                                                               \
        }                                                                                                           \
        printf("%-22s ordinary %9.0f ns, lowered %9.0f ns, ratio %.2f%s\n", #name + 6, ordinary, lowered,           \
               lowered / ordinary, a == b ? "" : "  DIFFERENT ANSWERS");                                            \
        wrong += a != b;                                                                                            \
    }
    KERNELS(TIME)
    return wrong != 0;
}
