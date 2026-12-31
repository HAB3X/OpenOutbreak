#include "game_memory.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/mman.h>
#endif

static const uint64_t RANGE = 1ull << 32;
// Kept shut on both sides. One step from any game address (at most 2 GB either way) that leaves the range lands here and
// stops the program, instead of touching memory that is not the game's.
static const uint64_t GUARD = 1ull << 31;

uint8_t *game_memory;
_Thread_local uint32_t game_stack;
GameModule *game_modules;

// PS2 code addresses are a multiple of 4 and below 32 MB, so a plain table finds each at once.
static void **code_table;
enum { CODE_SLOTS = GAME_RAM_SIZE / 4 };

// Runs before main, once for each lowered file.
void game_add_module(GameModule *module) {
    module->next = game_modules;
    game_modules = module;
}

static uint8_t *reserve(uint64_t size) {
#ifdef _WIN32
    return VirtualAlloc(NULL, size, MEM_RESERVE, PAGE_NOACCESS);
#else
    void *p = mmap(NULL, size, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
    return p == MAP_FAILED ? NULL : p;
#endif
}

static bool open_pages(uint8_t *at, uint64_t size) {
#ifdef _WIN32
    return VirtualAlloc(at, size, MEM_COMMIT, PAGE_READWRITE) != NULL;
#else
    return mprotect(at, size, PROT_READ | PROT_WRITE) == 0;
#endif
}

// Every module has its place before any is filled, because an address in one may point into another.
static bool give_places(void) {
    uint32_t next = GAME_OWN_DATA;
    for (GameModule *m = game_modules; m; m = m->next) {
        *m->own_address = next;
        next = (next + m->own_size + 63) & ~63u;
        if (next > GAME_OWN_DATA_END) {
            fprintf(stderr, "game memory: the C files' own data is over %u MB\n", (GAME_OWN_DATA_END - GAME_OWN_DATA) >> 20);
            return false;
        }
    }
    return true;
}

static void place_own_data(const GameModule *m) {
    uint8_t *data = game_memory + *m->own_address;
    if (m->own_size)
        memcpy(data, m->own_data, m->own_size);
    for (uint32_t i = 0; i < m->relocation_count; i++) {
        uint32_t value;
        memcpy(&value, data + m->relocations[i].at, 4);
        value += *m->relocations[i].add;
        memcpy(data + m->relocations[i].at, &value, 4);
    }
}

void game_set_code(uint32_t address, void *code) {
    if (address && address / 4 < CODE_SLOTS)
        code_table[address / 4] = code;
}

void game_place_program(const char *program, uint32_t start, uint32_t end) {
    for (uint32_t a = start; a < end; a += 4)
        game_set_code(a, NULL);
    for (GameModule *m = game_modules; m; m = m->next) {
        if (program && strcmp(program, m->program) != 0)
            continue;
        place_own_data(m);
        for (uint32_t i = 0; i < m->function_count; i++)
            game_set_code(m->functions[i].address, m->functions[i].code);
    }
    // A file of ours counts to one program but may stand in for functions of several (port/play/rules_people.c). What it has in this one was cleared above.
    for (GameModule *m = game_modules; m; m = m->next)
        for (uint32_t i = 0; i < m->function_count; i++) {
            uint32_t address = m->functions[i].address;
            if (address >= start && address < end && !game_code_at(address))
                game_set_code(address, m->functions[i].code);
        }
}

bool game_memory_open(uint32_t start, uint32_t size) { return open_pages(game_memory + start, size); }

bool game_memory_has(uint32_t address, uint64_t size) {
    static const struct { uint32_t start, end; } areas[] = {
        {0, GAME_RAM_SIZE},
        {GAME_OWN_DATA, GAME_OWN_DATA_END},
        {GAME_STACK_LOW, GAME_STACK_TOP},
        {GAME_LARGER_TABLES, GAME_LARGER_TABLES_END},
        {GAME_ENGLISH, GAME_ENGLISH_END},
        {GAME_MORE_MEMORY, GAME_LOOKS_END},
        {GAME_SCRATCHPAD, GAME_SCRATCHPAD + GAME_SCRATCHPAD_SIZE},
    };
    for (unsigned i = 0; i < sizeof areas / sizeof *areas; i++)
        if (address >= areas[i].start && address <= areas[i].end && size <= areas[i].end - address)
            return true;
    return false;
}

bool game_memory_start(void) {
    uint8_t *range = reserve(RANGE + 2 * GUARD);
    code_table = calloc(CODE_SLOTS, sizeof *code_table);
    if (!range || !code_table) {
        fprintf(stderr, "game memory: the system gave no room for the game's 4 GB address range\n");
        return false;
    }
    game_memory = range + GUARD;
    if (!game_memory_open(0, GAME_RAM_SIZE) || !game_memory_open(GAME_OWN_DATA, GAME_OWN_DATA_END - GAME_OWN_DATA) ||
        !game_memory_open(GAME_STACK_LOW, GAME_STACK_TOP - GAME_STACK_LOW) ||
        !game_memory_open(GAME_LARGER_TABLES, GAME_LARGER_TABLES_END - GAME_LARGER_TABLES) ||
        !game_memory_open(GAME_MORE_MEMORY, GAME_LOOKS_END - GAME_MORE_MEMORY) ||
        !game_memory_open(GAME_SCRATCHPAD, GAME_SCRATCHPAD_SIZE)) {
        fprintf(stderr, "game memory: the system did not open the game's memory\n");
        return false;
    }
    game_stack = GAME_STACK_TOP;
    if (!give_places())
        return false;
    // Every file's data at once, though its program comes later: our pages use some of play's files at the title already (docs/POINTERS.md)
    for (const GameModule *m = game_modules; m; m = m->next)
        place_own_data(m);
    return true;
}

void *game_code_at(uint32_t address) {
    return address / 4 < CODE_SLOTS && address % 4 == 0 ? code_table[address / 4] : NULL;
}

volatile int32_t game_leaves;
static void (*when_leaving)(void);
void game_when_leaving(void (*leave)(void)) { when_leaving = leave; }
void game_leave(void) {
    if (when_leaving)
        when_leaving();
}

static GameTableGuard table_guard;
void game_guard_tables(GameTableGuard guard) { table_guard = guard; }

uint32_t game_from_table(uint32_t address, uint32_t place, uint32_t table, uint32_t size) {
    return place - table < size || !table_guard ? address : table_guard(address, place, table);
}

void game_float_mode(bool ps2) {
#if defined(__aarch64__)
    const uint64_t flush = 1ull << 24;   // FPCR.FZ
    uint64_t mode;
    __asm__ volatile("mrs %0, fpcr" : "=r"(mode));
    mode = ps2 ? mode | flush : mode & ~flush;
    __asm__ volatile("msr fpcr, %0" : : "r"(mode));
#else
    const unsigned flush = 0x8040;       // MXCSR: results (FTZ) and inputs (DAZ)
    unsigned mode;
    __asm__ volatile("stmxcsr %0" : "=m"(mode));
    mode = ps2 ? mode | flush : mode & ~flush;
    __asm__ volatile("ldmxcsr %0" : : "m"(mode));
#endif
}

uint32_t game_address(const void *pointer) {
    uint64_t address = (uint64_t)((const uint8_t *)pointer - game_memory);
    if (address >= RANGE) {
        fprintf(stderr, "game memory: %p is not in the game's memory\n", pointer);
        abort();
    }
    return (uint32_t)address;
}
