// The game's memory and code, as the lowered C sees them (docs/POINTERS.md).
//
// Every address the game keeps is 4 bytes and counts from game_memory, the start of a 4 GB range of this program's memory.
#pragma once

#include <stdbool.h>
#include <stdint.h>

// Where things are, as game addresses. The PS2's own memory is the first 32 MB; ours come well after it, so an address says
// at a glance whose it is.
enum {
    GAME_RAM_SIZE = 0x02000000,
    GAME_OWN_DATA = 0x04000000,      // the C's own unnamed data: text in quotes, tables private to a file
    GAME_OWN_DATA_END = 0x06000000,
    GAME_STACK_LOW = 0x07F00000,     // the main thread's second stack (grows down from GAME_STACK_TOP)
    GAME_STACK_TOP = 0x08000000,
    GAME_LARGER_TABLES = 0x0A000000, // tables of the game that need more room than they have (port/larger.tsv)
    GAME_LARGER_TABLES_END = 0x0A100000,
    GAME_ENGLISH = 0x0C000000,       // the English text (platform/english.c); shut while the disc's own text shows
    GAME_ENGLISH_END = 0x0C200000,
    GAME_MORE_MEMORY = 0x0C400000,   // a second store for models and textures (port/library/more_memory.c). The engine cuts addresses to 28 bits
    GAME_MORE_MEMORY_END = 0x0DC00000,   // in its lists for the graphics chip, so it lies below 0x10000000
    GAME_WORK_WAITS = 0x0DC00000,    // the game's work memory while a person's files are read (port/play/person_joins.c)
    GAME_WORK_WAITS_END = 0x0E000000,
    GAME_PICTURES = 0x0E000000,      // what a step's picture is put together in (port/drawing/picture_memory.c)
    GAME_PICTURES_END = 0x0F000000,
    GAME_LOOKS = 0x0F000000,         // models of 64 different enemies, before they are given to bodies (port/more_players.tsv)
    GAME_LOOKS_END = 0x0F100000,
    GAME_SCRATCHPAD = 0x70000000,    // the PS2's small fast memory, at its own address
    GAME_SCRATCHPAD_SIZE = 0x4000,
};

// Marks a lowered game function when our own C declares or calls it: `uint32_t GAME_CALL g_name(uint32_t);`. On Windows too,
// game code counts whole and decimal arguments separately, as the PS2 does. The answer has at least 4 bytes, never a bool: callers read them all.
#ifdef _WIN32
#define GAME_CALL __attribute__((sysv_abi))
#else
#define GAME_CALL
#endif

typedef struct GameFunction {
    const char *name;
    const char *signature;   // the result, then each argument: v none, p address, i/h/b/l 32/16/8/64-bit, f d decimal, x other
    void *code;
    uint32_t address;        // on the PS2; 0 when no list gives one
} GameFunction;

typedef struct GameRelocation {
    const uint32_t *add;     // the address to add to the 4 bytes there
    uint32_t at;             // in the module's own data
} GameRelocation;

// One lowered C file. tools/lower/lower.cpp writes these; the fields must stay in this order.
typedef struct GameModule {
    struct GameModule *next;
    const char *program;     // which of the game's programs it is part of: main, submain, demo
    uint32_t *own_address;
    const uint8_t *own_data;
    const GameRelocation *relocations;
    const GameFunction *functions;
    uint32_t own_size, relocation_count, function_count;
} GameModule;

extern uint8_t *game_memory;
extern _Thread_local uint32_t game_stack;
extern GameModule *game_modules;

// Reserves the game's memory. False, with the reason on stderr, when the system gives no room.
bool game_memory_start(void);

// Opens more of the range, which is shut where nothing is known to be. `start` and `size` are multiples of 16 KB.
bool game_memory_open(uint32_t start, uint32_t size);

// Whether these bytes are the game's to use: its memory, its stack, the C's own data or the scratchpad.
bool game_memory_has(uint32_t address, uint64_t size);

// Puts one program's functions and own data in place, or every program's when `program` is null. The PS2 loads several
// programs over each other: the functions of any other program between `start` and `end` are forgotten first.
void game_place_program(const char *program, uint32_t start, uint32_t end);

// Makes a function of ours the PC code for a PS2 address, for calls through the game's tables.
void game_set_code(uint32_t address, void *code);

// The PC code for a function the game knows by its PS2 address; null when there is none.
void *game_code_at(uint32_t address);

// The game is about to call the function at `address`, which it read at `place`, out of a table of so many bytes. Answers what to call. Without a
// guard that is `address` itself, as on the PS2; a guard hears of each read that was outside of its table, and may answer 0: no function.
uint32_t game_from_table(uint32_t address, uint32_t place, uint32_t table, uint32_t size);
typedef uint32_t (*GameTableGuard)(uint32_t address, uint32_t place, uint32_t table);
void game_guard_tables(GameTableGuard guard);

// Not 0: the game's code is to be left. It looks here where a function starts and where a loop goes round, and then calls game_leave, which calls what
// game_when_leaving was given. When that comes back the game goes on.
extern volatile int32_t game_leaves;
void game_leave(void);
void game_when_leaving(void (*leave)(void));

// A call to a function that has no PC code. The program using this runtime supplies it. `kinds` is as in GameFunction;
// each argument, and the result, has 16 bytes.
void game_outside_call(uint32_t address, const char *kinds, const void *arguments, void *result);

// A function asked to announce itself has started (the lowering tool's --announce). The program using this runtime supplies it.
void game_function_started(const char *name);

// Makes this thread's processor treat tiny (denormal) decimal numbers as 0, as the PS2 does, or stop doing so. Each thread
// that runs game code turns it on once.
void game_float_mode(bool ps2);

// A real pointer to a game address, and back. The way back stops the program when the pointer is not in the game's memory.
static inline void *game_pointer(uint32_t address) { return game_memory + address; }
uint32_t game_address(const void *pointer);
