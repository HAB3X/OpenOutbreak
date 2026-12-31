// The PS2's kernel, as far as the game uses it. The game runs in one thread: the one other it makes only waits for the power
// button, which a PC does not have.
#include "port.h"

#include <string.h>

enum { SEMAPHORES = 256, MAIN_THREAD = 1 };
typedef struct SemaphoreSettings {
    int32_t count, most, first, waiting;
    uint32_t attributes, option;
} SemaphoreSettings;
static struct { bool used; int32_t count, most; } semaphores[SEMAPHORES];

static int32_t *count_of(int32_t id) {
    if (id <= 0 || id >= SEMAPHORES || !semaphores[id].used)
        stop_program("semaphore %d does not exist", id);
    return &semaphores[id].count;
}

int32_t GAME_CALL g_CreateSema(uint32_t settings) {
    SemaphoreSettings s;
    memcpy(&s, game_pointer(settings), sizeof s);
    for (int32_t id = 1; id < SEMAPHORES; id++)
        if (!semaphores[id].used) {
            semaphores[id].used = true;
            semaphores[id].count = s.first;
            semaphores[id].most = s.most;
            return id;
        }
    return -1;
}

int32_t GAME_CALL g_DeleteSema(int32_t id) {
    count_of(id);
    semaphores[id].used = false;
    return id;
}

int32_t GAME_CALL g_SignalSema(int32_t id) {
    int32_t *count = count_of(id);
    if (*count < semaphores[id].most)
        ++*count;
    return id;
}

int32_t GAME_CALL g_iSignalSema(int32_t id) { return g_SignalSema(id); }

int32_t GAME_CALL g_PollSema(int32_t id) {
    int32_t *count = count_of(id);
    if (*count <= 0)
        return -1;
    --*count;
    return id;
}

int32_t GAME_CALL g_WaitSema(int32_t id) {
    if (g_PollSema(id) < 0)
        stop_program("the game waits for semaphore %d, which nothing will give", id);
    return id;
}

int32_t GAME_CALL g_GetThreadId(void) { return MAIN_THREAD; }

// Where the memory malloc hands out ends: the main thread's 64 KB stack lies above it.
uint32_t GAME_CALL g_EndOfHeap(void) { return GAME_RAM_SIZE - 0x10000; }

// malloc's lock: the game's memory has one user here.
void GAME_CALL g___malloc_lock(void) {}
void GAME_CALL g___malloc_unlock(void) {}
