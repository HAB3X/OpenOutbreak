// Compares the lowered C with the original machine code, function by function, over many inputs.
//
//   compare PROGRAMS LIMITS [--inputs N] [--only NAME] [--seed N] [--verbose] [--calls] [--tame] [--used-stack] [--peek ADDRESS] [--real FILES]
//                          [--play MEMORY]
//
// PROGRAMS lists the original's program files and where the PS2 loads them (tools/trial.py writes it). For each input both
// sides start from the same memory: the program files' bytes, and a made-up content for all other memory that depends only on
// the input's number. A page gets its content when it is first touched, so the test knows every page that either side read
// or wrote. Afterwards the result, all memory and every call to a function outside the trial (address, order, arguments)
// must be the same. Such a call answers both sides alike: vector maths, copying and text run in the original's code for both,
// the rest gives made-up answers.
//
// With --real FILES the memory also holds one of the disc's own room files: it goes through the game's loader, and then the
// functions that use it run on what the loader made.
//
// With --play MEMORY the memory is that of a moment of play (a script's order `memory`, platform/script.c), and our character moves
// from where it stands: steps every way, near the walls that are really there.
//
// What counts as the same although the bits differ, each counted and printed:
//   - an address of a local: the two sides' stacks are in different places;
//   - an address of a quoted text or a file's private table, when what is there is the same.
#include "../runtime/game_memory.h"
#include "helper_addresses.h"   // PS2 addresses of the few names this file needs (tools/trial.py)

#include <math.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <unistd.h>

#include "ps2/recomp.h"

enum {
    CHUNK = 16384,             // memory is opened in pieces of this size (a page on an Apple chip)
    MAX_TOUCHED = 1024,
    MAX_CALLS = 2000,          // after this many outside calls an input is stopped, on both sides
    ARENA = 0x01800000,        // where made-up addresses point
    ARENA_SIZE = 0x8000,
    GAME_SMALL_DATA = HELPER__gp,   // what the original keeps in register gp
    REAL_FILE = 0x01000000,         // where a room file from the disc is put
    REAL_FILE_COPY = 0x01200000,    // where the game's room loader reads it to
    ORACLE_STACK_LOW = 0x07D00000,
    ORACLE_STACK_TOP = 0x07E00000,
};
typedef enum { DONE, CALL_LIMIT, BREAK, BAD_ADDRESS, TIME, TOO_MUCH_MEMORY, OUTCOMES } Outcome;
static const char *const outcome_names[] = {"finished", "call limit", "stopped by the game's own check", "used an address the PS2 does not have",
                                            "ran out of time", "touched too much memory"};

extern const struct { u32 address; Ps2Function code; } oracle_functions[];
extern const u32 oracle_function_count;
extern const struct { u32 address; Ps2Function code; } oracle_shared[];
extern const u32 oracle_shared_count;

// ---- Made-up content --------------------------------------------------------------------------------------------------------

static u64 seed;
static bool used_stack;  // --used-stack: the original's stack starts with junk, which shows what reads a local never set
static bool tame;       // --tame: only decimals a PS2 can hold, and no whole number far out of any range
static int fill_mode;   // 0: zeros outside the arena; 1: made-up words everywhere

static u64 mix(u64 x) {
    x ^= x >> 30; x *= 0xBF58476D1CE4E5B9ull;
    x ^= x >> 27; x *= 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

static u32 float_bits(f32 f) { u32 u; memcpy(&u, &f, 4); return u; }

static u32 made_up_float(u64 r) {
    s32 n = (s32)(r >> 32) % 100000;
    switch (tame ? 31 : r % 32) {
    case 0: return 0;
    case 1: return (u32)(r >> 32);                              // any bits at all, infinity's and smaller among them
    case 2: return 0x7F7FFFFFu | ((u32)(r >> 32) & 0x80000000u);  // the largest number
    case 3: return (u32)(r >> 32) & 0x807FFFFFu;                // too small for the PS2: it reads 0
    default:
        if (r & 32) return float_bits((f32)n / 30000.0f);       // about -3.3 to 3.3: angles and directions
        if (r & 64) return float_bits((f32)n / 100.0f);         // -1000 to 1000: places
        return float_bits((f32)n * 0.5f);
    }
}

// An 8-byte decimal, above all those that are hard to make a 4-byte one of: halfway between two of those, just beside it, too small, too large.
static u64 made_up_double(u64 r) {
    u32 near = made_up_float(mix(r));
    f32 narrow;
    memcpy(&narrow, &near, 4);
    double wide = (double)narrow;
    u64 bits;
    memcpy(&bits, &wide, 8);
    const u64 HALF = 1ull << 28, SIGN = 1ull << 63, FRACTION = (1ull << 52) - 1;
    u64 exponent;
    if (r % 10 < 4) {                                                              // a stick's place
        wide = (double)((s32)(r >> 32) % 128);
        memcpy(&bits, &wide, 8);
        return bits;
    }
    switch (r / 10 % 7) {
    case 0: return bits;
    case 1: return bits ^ HALF;
    case 2: return (bits | HALF) + 1;
    case 3: return (bits | HALF) - 1;
    case 4: return bits | (2 * HALF - 1);                                          // the last before the next 4-byte one
    case 5: exponent = 1023 - 126 - 4 + (r >> 8) % 8; break;                       // about the smallest a 4-byte one can be
    default: exponent = 1023 + 128 - 4 + (r >> 8) % 8; break;                      // about the largest
    }
    return (mix(r + 1) & (SIGN | FRACTION)) | exponent << 52;
}

// Never one whose lowest byte is 0: a caller that reads an answer as one byte must still see "not 0".
static u32 made_up_address(u64 r) {
    u32 a = ARENA + ((u32)(r >> 20) % (ARENA_SIZE - 0x1000) & ~15u);
    return a & 0xFF ? a : a + 16;
}

static u32 made_up_word(u64 r) {
    u32 k = (u32)(r & 0xFF);
    r = mix(r);
    if (k < 80) return 0;
    if (k < 130) return (u32)(r % 9);
    if (k < 180) return made_up_address(r);
    if (k < 225) return made_up_float(r);
    if (k < 240) return (u32)(r % 5) | (u32)(r >> 20) % 5 << 16;
    if (k < 246 || tame) return (u32)(r % 5) * 0x01010101u;
    if (k < 250) return 0xFFFFFFFFu;
    return (u32)r;
}

// ---- Memory -----------------------------------------------------------------------------------------------------------------

typedef struct { u32 address, size; u8 *bytes; } Image;
static Image images[8];
static int image_count;
typedef struct { u32 address, bytes; s32 low, high; } Limit;
static Limit limits[32];   // numbers the game keeps in a range (tests/limits.tsv)
static int limit_count;
static u32 peek_address;   // for --peek: what a differing input starts with there
static Image real_file;   // --real: the room file in use
static Image play;        // --play: the game's memory at a moment of play
static u8 *own_data;   // a copy of the lowered C's own data, as the runtime placed it

static void add_image(u32 address, const u8 *bytes, u32 size) {
    if (image_count == 8) { fprintf(stderr, "compare: too many program files\n"); exit(2); }
    u8 *copy = malloc(size);
    memcpy(copy, bytes, size);
    images[image_count++] = (Image){address, size, copy};
}

static bool in_stack(u32 a) { return a >= GAME_STACK_LOW && a < GAME_STACK_TOP; }
static bool in_oracle_stack(u32 a) { return a >= ORACLE_STACK_LOW && a < ORACLE_STACK_TOP; }
static bool in_own_data(u32 a) { return a >= GAME_OWN_DATA && a < GAME_OWN_DATA_END; }

// Main memory, the scratchpad and the hardware's own addresses, and the places this test adds. A real PS2 stops with an
// error at any other.
static bool on_ps2(u32 a) {
    return a < GAME_RAM_SIZE || (a >= 0x70000000 && a < 0x70004000) || (a >= 0x10000000 && a < 0x12002000) || in_stack(a) ||
           in_oracle_stack(a) || in_own_data(a);
}

static void add_real_file(u32 address, u8 *out);
static void add_play(u32 address, u8 *out);

// What a chunk of memory holds when a run starts.
static void first_content(u32 address, u8 *out) {
    bool arena = address >= ARENA && address < ARENA + ARENA_SIZE;
    if (in_oracle_stack(address) && used_stack) {
        for (u32 i = 0; i < CHUNK; i += 4) {
            u32 w = made_up_float(mix(seed + address + i));
            memcpy(out + i, &w, 4);
        }
    } else if (in_stack(address) || in_oracle_stack(address) || (fill_mode == 0 && !arena)) {
        memset(out, 0, CHUNK);
    } else {
        for (u32 i = 0; i < CHUNK; i += 4) {
            u32 w = made_up_word(mix(seed * 0x9E3779B97F4A7C15ull + address + i));
            memcpy(out + i, &w, 4);
        }
    }
    if (in_own_data(address))
        memcpy(out, own_data + (address - GAME_OWN_DATA), CHUNK);
    for (int k = 0; k < image_count; k++) {
        const Image *m = &images[k];
        u32 from = m->address > address ? m->address : address;
        u64 to = (u64)address + CHUNK < (u64)m->address + m->size ? (u64)address + CHUNK : (u64)m->address + m->size;
        if (from < to)
            memcpy(out + (from - address), m->bytes + (from - m->address), to - from);
    }
    if (real_file.size)
        add_real_file(address, out);
    if (play.size && address < play.size)
        add_play(address, out);
    for (int k = 0; k < limit_count && fill_mode; k++) {
        const Limit *l = &limits[k];
        if (l->address >= address && l->address < address + CHUNK) {
            s32 v = l->low + (s32)(mix(seed ^ l->address) % (u32)(l->high - l->low + 1));
            memcpy(out + (l->address - address), &v, l->bytes);
        }
    }
}

static u32 touched[MAX_TOUCHED];
static int touched_count;
static sigjmp_buf leave;
static volatile sig_atomic_t running, ticks;

static void on_fault(int signal, siginfo_t *info, void *context) {
    (void)context;
    u64 offset = (u64)((u8 *)info->si_addr - game_memory);
    if (!running) {
        fprintf(stderr, "compare: a fault (signal %d) in the test itself, at %p (game address %llX)\n", signal, info->si_addr, (unsigned long long)offset);
        _exit(3);
    }
    if (offset >= 1ull << 32 || !on_ps2((u32)offset))
        siglongjmp(leave, BAD_ADDRESS);
    if (touched_count == MAX_TOUCHED)
        siglongjmp(leave, TOO_MUCH_MEMORY);
    u32 chunk = (u32)offset & ~(u32)(CHUNK - 1);
    if (mprotect(game_memory + chunk, CHUNK, PROT_READ | PROT_WRITE))
        _exit(4);
    first_content(chunk, game_memory + chunk);
    touched[touched_count++] = chunk;
}

static void on_break(int signal) { (void)signal; siglongjmp(leave, BREAK); }

static void on_tick(int signal) {
    (void)signal;
    if (running && ++ticks > 3)
        siglongjmp(leave, TIME);
}

static void close_memory(void) {
    for (int i = 0; i < touched_count; i++)
        mprotect(game_memory + touched[i], CHUNK, PROT_NONE);
    touched_count = 0;
}

// ---- Calls to functions outside the trial -----------------------------------------------------------------------------------

typedef struct { u32 address; char kinds[20]; u64 ints[8]; u32 floats[8]; } Call;
typedef struct { Outcome outcome; int calls; u64 result; u32 float_result; } Run;
static Call oracle_calls[MAX_CALLS], lowered_calls[MAX_CALLS];
static int call_count;
static bool show_calls;
static u32 outside_counts[GAME_RAM_SIZE / 4];   // for --calls: how often each outside function was called

// The same answer for both sides: often 0 or 1, sometimes an address.
static u32 answer(int call) {
    u64 r = mix(seed ^ (u64)(call + 1) * 0xD6E8FEB86659FD93ull);
    switch (r % 8) {
    case 0: case 1: return 0;
    case 2: case 3: return 1;
    case 4: return (u32)(r >> 32) % 16;
    case 5: return tame ? 2 : 0xFFFFFFFFu;
    default: return made_up_address(mix(r));
    }
}
static u32 float_answer(int call) { return made_up_float(mix(seed + (u64)call * 0xA0761D6478BD642Full) | 4); }

// Reading a file gives the real file, when there is one.
static bool reads_file(u32 address, u32 to, u32 *result) {
    if (!real_file.size || (address != HELPER_read_room_file && address != HELPER_Archive_ReadFile))
        return false;
    memcpy(game_memory + to, real_file.bytes, real_file.size);
    *result = real_file.size;
    return true;
}

static Ps2Function shared_code(u32 address) {
    for (u32 low = 0, high = oracle_shared_count; low < high;) {
        u32 middle = (low + high) / 2;
        if (oracle_shared[middle].address == address) return oracle_shared[middle].code;
        if (oracle_shared[middle].address < address) low = middle + 1; else high = middle;
    }
    return NULL;
}

void oracle_outside(Ps2Cpu *c, u32 address) {
    if (address == HELPER_DIntr || address == HELPER_EIntr) {      // Sony's library holds interrupts back during its sums; a PC has none
        c->r[2].sd[0] = 0;
        return;
    }
    // The compiler's helpers for 8-byte numbers: in ours they are steps of the processor, not calls
    if (address >= HELPER___muldi3 && address < HELPER_sceGsResetGraph && shared_code(address)) {
        shared_code(address)(c);
        return;
    }
    if (call_count == MAX_CALLS)
        siglongjmp(leave, CALL_LIMIT);
    Call *call = &oracle_calls[call_count];
    call->address = address;
    if (address < GAME_RAM_SIZE)
        outside_counts[address / 4]++;
    for (int i = 0; i < 8; i++) {
        call->ints[i] = c->r[4 + i].ud[0];
        call->floats[i] = c->f[12 + i].u;
    }
    u32 made = answer(call_count);
    u32 made_float = float_answer(call_count++);
    Ps2Function shared = shared_code(address);
    if (shared) {
        shared(c);
        return;
    }
    reads_file(address, (u32)call->ints[1], &made);
    c->r[2].sd[0] = (s32)made;
    c->f[0].u = made_float;
}

void game_outside_call(uint32_t address, const char *kinds, const void *arguments, void *result) {
    if (call_count == MAX_CALLS)
        siglongjmp(leave, CALL_LIMIT);
    Call *call = &lowered_calls[call_count];
    memset(call, 0, sizeof *call);
    call->address = address;
    snprintf(call->kinds, sizeof call->kinds, "%s", kinds);
    int ints = 0, floats = 0;
    for (int i = 0; kinds[1 + i]; i++) {
        const u8 *value = (const u8 *)arguments + 16 * i;
        if (kinds[1 + i] == '.') {   // printf's extra arguments: 8 bytes each, from the address given
            u32 extra;
            memcpy(&extra, value, 4);
            for (; ints < 8; extra += 8) memcpy(&call->ints[ints++], game_memory + extra, 8);
        } else if (kinds[1 + i] == 'f') {
            if (floats < 8) memcpy(&call->floats[floats++], value, 4);
        } else if (ints < 8) {
            memcpy(&call->ints[ints++], value, 8);
        }
    }
    u32 made = answer(call_count);
    u32 made_float = float_answer(call_count++);
    s64 wide = (s32)made;
    Ps2Function shared = shared_code(address);
    if (shared) {
        static Ps2Cpu cpu;
        memset(&cpu, 0, sizeof cpu);
        for (int i = 0; i < 8; i++) {
            cpu.r[4 + i].sd[0] = (s32)call->ints[i];
            cpu.f[12 + i].u = call->floats[i];
        }
        cpu.r[28].ud[0] = GAME_SMALL_DATA;
        cpu.r[29].ud[0] = game_stack - 256;
        shared(&cpu);
        wide = cpu.r[2].sd[0];
        made_float = cpu.f[0].u;
    } else if (reads_file(address, (u32)call->ints[1], &made)) {
        wide = made;
    }
    if (kinds[0] == 'f') memcpy(result, &made_float, 4);
    else memcpy(result, &wide, 8);
}

void game_function_started(const char *name) { (void)name; }   // no function here is asked to

// ---- What the translated original needs -------------------------------------------------------------------------------------

u8 *ps2_mem;
static Ps2Vu0Regs vu0;
Ps2Vu0Regs *ps2_vu0 = &vu0;
static u8 vu0_memory[4096];
u8 *ps2_vu0_mem = vu0_memory;
u32 ps2_vu0_cmsar0;
volatile int ps2_irq_pending;
void ps2_irq_service(Ps2Cpu *c) { (void)c; }

void ps2_call(Ps2Cpu *c, u32 address) {
    for (u32 low = 0, high = oracle_function_count; low < high;) {
        u32 middle = (low + high) / 2;
        if (oracle_functions[middle].address == address) { oracle_functions[middle].code(c); return; }
        if (oracle_functions[middle].address < address) low = middle + 1; else high = middle;
    }
    oracle_outside(c, address);
}

void ps2_break(Ps2Cpu *c, u32 pc) { (void)c; (void)pc; siglongjmp(leave, BREAK); }
void ps2_syscall(Ps2Cpu *c, u32 pc) { (void)c; fprintf(stderr, "compare: system call at %08x\n", pc); exit(2); }

// The original's text code switches interrupts off around its own bookkeeping; there are none here.
void ps2_di(Ps2Cpu *c) { (void)c; }
void ps2_ei(Ps2Cpu *c) { (void)c; }
u32 ps2_mfc0(Ps2Cpu *c, int reg) { (void)c; (void)reg; return 0; }

static __attribute__((noreturn)) void not_expected(const char *what) {
    fprintf(stderr, "compare: the original uses %s, which this test does not have\n", what);
    exit(2);
}
void ps2_mtc0(Ps2Cpu *c, int reg, u32 value) { (void)c; (void)reg; (void)value; not_expected("mtc0"); }
u32 ps2_eret(Ps2Cpu *c, u32 pc) { (void)c; (void)pc; not_expected("eret"); }

// The vector unit's control registers, as the EE manual numbers them: 0 to 15 whole numbers, then status and the like.
static u32 *vector_control(int reg) {
    switch (reg) {
    case 16: return &vu0.status;
    case 17: return &vu0.mac;
    case 18: return &vu0.clip;
    case 20: return &vu0.r;
    case 21: return &vu0.i;
    case 22: return &vu0.q;
    default: not_expected("a vector-unit control register");
    }
}
u32 vu0_cfc2(int reg) { return reg < 16 ? vu0.vi[reg] : *vector_control(reg); }
void vu0_ctc2(int reg, u32 value) {
    if (reg >= 16) *vector_control(reg) = value;
    else if (reg) vu0.vi[reg] = (u16)value;
}

// The hardware's addresses are plain memory here: a trial function must do the same with them on both sides.
#define PLAIN(bits) \
    u##bits ps2_io_read##bits(u32 a) { u##bits v; memcpy(&v, game_memory + a, sizeof v); return v; } \
    void ps2_io_write##bits(u32 a, u##bits v) { memcpy(game_memory + a, &v, sizeof v); }
PLAIN(8) PLAIN(16) PLAIN(32) PLAIN(64) PLAIN(128)

// ---- One input --------------------------------------------------------------------------------------------------------------

// The PS2 passes an 8-byte decimal like a whole number, a PC like any decimal, so each side has its own list.
typedef struct { u64 ints[8]; f32 floats[8]; u64 our_ints[8], our_decimals[8]; } Arguments;

static bool loader_only;

static Arguments a_step(void);

static Arguments make_arguments(const char *signature, u64 r) {
    if (loader_only)
        return (Arguments){.ints = {REAL_FILE}, .our_ints = {REAL_FILE}};
    if (play.size)
        return a_step();
    Arguments a = {0};
    int ints = 0, floats = 0, our_ints = 0, our_decimals = 0;
    for (const char *k = signature + 1; *k; k++) {
        r = mix(r + 0x9E3779B97F4A7C15ull);
        u64 q = mix(r);
        if (*k == 'f') {
            u32 bits = made_up_float(q);
            memcpy(&a.floats[floats++], &bits, 4);
            a.our_decimals[our_decimals++] = bits;
            continue;
        } else if (*k == 'd') {
            a.our_decimals[our_decimals++] = a.ints[ints++] = made_up_double(q);
            continue;
        } else if (*k == 'p') {
            a.ints[ints++] = r % 16 == 0 ? 0 : made_up_address(q);
        } else if (*k == 'h' || *k == 'b') {
            a.ints[ints++] = q % 100;
        } else {
            u32 v = r % 16 < 10 ? (u32)(q % 12) : r % 16 < 12 ? (u32)(q % 5000) : r % 16 < 14 ? made_up_address(q)
                    : tame ? 1 : r % 16 == 14 ? 0xFFFFFFFFu : (u32)q;
            a.ints[ints++] = (u64)(s64)(s32)v;
        }
        a.our_ints[our_ints++] = a.ints[ints - 1];
    }
    return a;
}

static void clear_vector_unit(void) {
    memset(&vu0, 0, sizeof vu0);
    vu0.vf[0].f[3] = 1.0f;
}

// A real file first goes through its loader (`first`), then the function under test works on what the loader made of it.
static const GameFunction *first;
static Ps2Function first_original;
static const Arguments first_arguments = {.ints = {REAL_FILE}};
static Run run_oracle(Ps2Function code, const Arguments *a) {
    static Ps2Cpu cpu;
    memset(&cpu, 0, sizeof cpu);
    clear_vector_unit();
    call_count = 0;
    ticks = 0;
    Run run = {0};
    int left = sigsetjmp(leave, 1);
    if (left == 0) {
        // The translation's sums drop tiny decimals as a PS2 does, but its comparisons leave that to the processor.
        game_float_mode(true);
        running = 1;
        for (int call = first ? 0 : 1; call < 2; call++) {
            const Arguments *with = call ? a : &first_arguments;
            for (int i = 0; i < 8; i++) {
                cpu.r[4 + i].ud[0] = with->ints[i];
                cpu.f[12 + i].f = with->floats[i];
            }
            cpu.r[28].ud[0] = GAME_SMALL_DATA;
            cpu.r[29].ud[0] = ORACLE_STACK_TOP - 256;
            (call ? code : first_original)(&cpu);
        }
        running = 0;
    }
    running = 0;
    game_float_mode(false);
    run.outcome = (Outcome)left;
    run.calls = call_count;
    run.result = cpu.r[2].ud[0];
    run.float_result = cpu.f[0].u;
    return run;
}

static Run run_lowered(const GameFunction *f, const Arguments *a) {
    static u64 result;
    static f32 float_result;
    game_stack = GAME_STACK_TOP - 256;
    clear_vector_unit();
    call_count = 0;
    ticks = 0;
    const u64 *i = a->our_ints;
    double d[8];                // a 4-byte decimal is the lower half of its register
    memcpy(d, a->our_decimals, sizeof d);
    int left = sigsetjmp(leave, 1);
    if (left == 0) {
        game_float_mode(true);
        running = 1;
        if (first)
            ((u64(*)(u64))first->code)(REAL_FILE);
        // Whole and decimal numbers are counted separately, so one shape of call fits every signature. An Intel system has
        // six places for whole numbers, an ARM one eight; the last two then go on the stack, after the others.
        if (f->signature[0] == 'f')
            float_result = ((f32(*)(u64, u64, u64, u64, u64, u64, double, double, double, double, double, double, double, double, u64, u64))f->code)(
                i[0], i[1], i[2], i[3], i[4], i[5], d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7], i[6], i[7]);
        else if (f->signature[0] == 'd') {
            double wide = ((double(*)(u64, u64, u64, u64, u64, u64, double, double, double, double, double, double, double, double, u64, u64))f->code)(
                i[0], i[1], i[2], i[3], i[4], i[5], d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7], i[6], i[7]);
            memcpy(&result, &wide, 8);
        }
        else
            result = ((u64(*)(u64, u64, u64, u64, u64, u64, double, double, double, double, double, double, double, double, u64, u64))f->code)(
                i[0], i[1], i[2], i[3], i[4], i[5], d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7], i[6], i[7]);
        running = 0;
    }
    running = 0;
    game_float_mode(false);
    return (Run){(Outcome)left, call_count, result, float_bits(float_result)};
}

// ---- Comparing --------------------------------------------------------------------------------------------------------------

typedef struct { u64 stack_addresses, text_addresses, words; } Excused;
static Excused excused;
static bool verbose;
static u8 oracle_after[MAX_TOUCHED][CHUNK];
static u32 oracle_touched[MAX_TOUCHED];
static int oracle_touched_count;

// The bytes at a game address after the lowered run, whether or not that run touched them.
static u8 lowered_byte(u32 address) {
    u32 chunk = address & ~(u32)(CHUNK - 1);
    for (int i = 0; i < touched_count; i++)
        if (touched[i] == chunk)
            return game_memory[address];
    static u8 content[CHUNK];
    static u32 held = 1;
    static u64 held_seed;
    static int held_mode;
    if (held != chunk || held_seed != seed || held_mode != fill_mode) {
        first_content(chunk, content);
        held = chunk; held_seed = seed; held_mode = fill_mode;
    }
    return content[address - chunk];
}

static u8 first_byte(u32 address) {
    static u8 content[CHUNK];
    first_content(address & ~(u32)(CHUNK - 1), content);
    return content[address & (CHUNK - 1)];
}

static bool same_word(u32 original, u32 ours) {
    if (original == ours)
        return true;
    if (in_oracle_stack(original) && (in_stack(ours) || in_own_data(ours))) {      // a correction may keep a local for a later function
        excused.stack_addresses++;
        return true;
    }
    if (in_own_data(ours) && original < GAME_RAM_SIZE) {
        for (u32 i = 0; i < 16; i++) {
            u8 x = lowered_byte(original + i), y = lowered_byte(ours + i);
            if (x != y) return false;
            if (x == 0) break;
        }
        excused.text_addresses++;
        return true;
    }
    return false;
}

static void describe(char *why, size_t size, const char *what, u32 original, u32 ours) {
    f32 a, b;
    memcpy(&a, &original, 4);
    memcpy(&b, &ours, 4);
    snprintf(why, size, "%s: original %08X, ours %08X (as decimals %.9g, %.9g)", what, original, ours, a, b);
}

static bool same_calls(const Run *o, const Run *n, char *why, size_t size) {
    int count = o->calls < n->calls ? o->calls : n->calls;
    for (int i = 0; i < count; i++) {
        const Call *a = &oracle_calls[i], *b = &lowered_calls[i];
        char what[80];
        if (a->address != b->address) {
            snprintf(why, size, "outside call %d: original calls %08X, ours %08X", i, a->address, b->address);
            return false;
        }
        int ints = 0, floats = 0;
        for (const char *k = b->kinds + 1; *k; k++) {
            snprintf(what, sizeof what, "outside call %d to %08X, argument %d", i, a->address, (int)(k - b->kinds));
            if (*k == '.') break;
            if (*k == 'f') {
                if (floats < 8 && a->floats[floats] != b->floats[floats]) {
                    describe(why, size, what, a->floats[floats], b->floats[floats]);
                    return false;
                }
                floats++;
            } else {
                if (ints < 8) {
                    u32 mask = *k == 'b' ? 0xFF : *k == 'h' ? 0xFFFF : 0xFFFFFFFF;
                    u32 x = (u32)a->ints[ints] & mask, y = (u32)b->ints[ints] & mask;
                    if (!same_word(x, y) || (*k == 'l' && a->ints[ints] != b->ints[ints])) {
                        describe(why, size, what, x, y);
                        return false;
                    }
                }
                ints++;
            }
        }
    }
    if (o->calls != n->calls) {
        const Call *extra = o->calls > n->calls ? &oracle_calls[count] : &lowered_calls[count];
        snprintf(why, size, "original makes %d outside calls, ours %d; the first one more is to %08X", o->calls, n->calls,
                 extra->address);
        return false;
    }
    return true;
}

static bool is_no_number(u64 bits) { return (bits & ~(1ull << 63)) > 0x7FFull << 52; }

static bool same_result(char kind, const Run *o, const Run *n, char *why, size_t size) {
    u32 a = (u32)o->result, b = (u32)n->result;
    switch (kind) {
    case 'v': return true;
    case 'f':
        a = o->float_result;
        b = n->float_result;
        // From 2^128 up the PS2 has numbers where a PC has infinity: ours is then the largest number.
        if (a == b || ((a & 0x7F800000) == 0x7F800000 && b == ((a & 0x80000000) | 0x7F7FFFFF)))
            return true;
        break;
    case 'b': a &= 0xFF; b &= 0xFF; if (a == b) return true; break;
    case 'h': a &= 0xFFFF; b &= 0xFFFF; if (a == b) return true; break;
    case 'd': if (is_no_number(o->result) && is_no_number(n->result)) return true;      // the bits of it differ
    // falls through
    case 'l': if (o->result == n->result) return true; break;
    default: if (same_word(a, b)) return true;
    }
    if (kind == 'd')
        snprintf(why, size, "result: original %016llX, ours %016llX", (unsigned long long)o->result, (unsigned long long)n->result);
    else
        describe(why, size, "result", a, b);
    return false;
}

static bool same_chunk(u32 chunk, const u8 *a, const u8 *b, char *why, size_t size) {
    if (in_stack(chunk) || in_oracle_stack(chunk) || in_own_data(chunk))       // the original has no such place of its own
        return true;
    bool same = true;
    excused.words += CHUNK / 4;
    if (memcmp(a, b, CHUNK) == 0)
        return true;
    for (u32 i = 0; i < CHUNK; i += 4) {
        u32 x, y;
        memcpy(&x, a + i, 4);
        memcpy(&y, b + i, 4);
        if (!same_word(x, y)) {
            char what[40];
            snprintf(what, sizeof what, "memory at %08X", chunk + i);
            if (!verbose) {
                describe(why, size, what, x, y);
                return false;
            }
            describe(why, size, what, x, y);   // --verbose: every word that differs, not only the first
            printf("  %s\n", why);
            same = false;
        }
    }
    return same;
}

static bool same_memory(char *why, size_t size) {
    static u8 before[CHUNK];
    for (int i = 0; i < oracle_touched_count; i++) {
        const u8 *ours = NULL;
        for (int k = 0; k < touched_count; k++)
            if (touched[k] == oracle_touched[i])
                ours = game_memory + touched[k];
        if (!ours) {
            first_content(oracle_touched[i], before);
            ours = before;
        }
        if (!same_chunk(oracle_touched[i], oracle_after[i], ours, why, size))
            return false;
    }
    for (int k = 0; k < touched_count; k++) {
        bool both = false;
        for (int i = 0; i < oracle_touched_count; i++)
            both |= oracle_touched[i] == touched[k];
        if (both)
            continue;
        first_content(touched[k], before);
        if (!same_chunk(touched[k], before, game_memory + touched[k], why, size))
            return false;
    }
    return true;
}

typedef enum { SAME, DIFFERENT, NO_ANSWER } Verdict;

static Verdict compare_input(const GameFunction *f, Ps2Function original, const Arguments *a, Outcome *end, char *why, size_t size) {
    close_memory();
    Run o = run_oracle(original, a);
    oracle_touched_count = touched_count;
    memcpy(oracle_touched, touched, sizeof touched);
    for (int i = 0; i < touched_count; i++)
        memcpy(oracle_after[i], game_memory + touched[i], CHUNK);
    close_memory();
    *end = o.outcome;
    if (o.outcome != DONE && o.outcome != CALL_LIMIT)
        return NO_ANSWER;
    Run n = run_lowered(f, a);
    if (n.outcome != o.outcome) {
        if (n.outcome == TIME) { *end = TIME; return NO_ANSWER; }
        snprintf(why, size, "original %s, ours %s", outcome_names[o.outcome], outcome_names[n.outcome]);
        return DIFFERENT;
    }
    if (!same_calls(&o, &n, why, size))
        return DIFFERENT;
    if (o.outcome == CALL_LIMIT)
        return SAME;
    return same_result(f->signature[0], &o, &n, why, size) && same_memory(why, size) ? SAME : DIFFERENT;
}

// ---- All functions ----------------------------------------------------------------------------------------------------------

static bool can_drive(const char *signature) {
    int ints = 0, floats = 0;
    for (const char *k = signature; *k; k++) {
        if (*k == 'x' || *k == '.') return false;
        if (k > signature) { if (*k == 'f') floats++; else ints++; }
    }
    return ints <= 8 && floats <= 8;
}

static Ps2Function oracle_at(u32 address) {
    for (u32 i = 0; i < oracle_function_count; i++)
        if (oracle_functions[i].address == address)
            return oracle_functions[i].code;
    return NULL;
}

static void load_programs(const char *list) {
    FILE *f = fopen(list, "r");
    if (!f) { perror(list); exit(2); }
    char path[1024];
    u32 address, offset, size;
    while (fscanf(f, "%x %x %x %1023[^\n]", &address, &offset, &size, path) == 4) {
        FILE *p = fopen(path, "rb");
        u8 *bytes = malloc(size);
        if (!p || fseek(p, offset, SEEK_SET) || fread(bytes, 1, size, p) != size) { perror(path); exit(2); }
        fclose(p);
        add_image(address, bytes, size);
        free(bytes);
    }
    fclose(f);
}

static void load_limits(const char *list) {
    FILE *f = fopen(list, "r");
    if (!f) { perror(list); exit(2); }
    Limit l;
    while (fscanf(f, "%x %u %d %d", &l.address, &l.bytes, &l.low, &l.high) == 4) {
        if (limit_count == 32) { fprintf(stderr, "compare: too many limits\n"); exit(2); }
        limits[limit_count++] = l;
    }
    fclose(f);
}

// ---- Totals and one function ------------------------------------------------------------------------------------------------

static struct {
    u64 same, differ, silent, not_driven, no_original, inputs, bad_inputs, ends[OUTCOMES];
} total;
static u64 inputs = 1000, first_seed = 1;

static void test_function(const GameFunction *f, const char *with) {
    Ps2Function original = oracle_at(f->address);
    if (!original || !can_drive(f->signature)) {
        *(original ? &total.not_driven : &total.no_original) += 1;
        if (verbose) printf("%s %s\n", original ? "NOT DRIVEN" : "NO ORIGINAL", f->name);
        return;
    }
    u64 good = 0, bad = 0, none = 0;
    for (u64 s = first_seed; s < first_seed + inputs; s++) {
        seed = s;
        fill_mode = real_file.size ? 0 : s % 4 != 0;
        Arguments a = make_arguments(f->signature, mix(s ^ 0x5851F42D4C957F2Dull));
        char why[300] = "";
        Outcome end;
        Verdict v = compare_input(f, original, &a, &end, why, sizeof why);
        if (v == NO_ANSWER) {
            total.ends[end]++;
            if (++none > 40 && good + bad < none / 20 && end == TIME) break;   // it waits for something for ever
        } else if (v == SAME) {
            good++;
        } else if (bad++ < 5) {
            printf("DIFFERS %s%s input %llu: %s\n", f->name, with, (unsigned long long)s, why);
            if (peek_address)
                printf("  arguments %llX %llX %llX %llX; %d at %08X\n", (unsigned long long)a.ints[0],
                       (unsigned long long)a.ints[1], (unsigned long long)a.ints[2], (unsigned long long)a.ints[3],
                       (s16)(first_byte(peek_address) | first_byte(peek_address + 1) << 8), peek_address);
        }
    }
    total.inputs += good + bad;
    total.bad_inputs += bad;
    *(bad ? &total.differ : good ? &total.same : &total.silent) += 1;
    if (!bad && !good)
        printf("NO ANSWER %s%s: the original finished for none of %llu inputs\n", f->name, with, (unsigned long long)none);
    else if (verbose)
        printf("%s %s%s: %llu inputs, %llu without an answer\n", bad ? "differs" : "same", f->name, with,
               (unsigned long long)(good + bad), (unsigned long long)none);
    fflush(stdout);
}

static const GameFunction *lowered_function(const char *name) {
    for (GameModule *m = game_modules; m; m = m->next)
        for (u32 k = 0; k < m->function_count; k++)
            if (!strcmp(m->functions[k].name, name))
                return &m->functions[k];
    fprintf(stderr, "compare: the trial has no function %s\n", name);
    exit(2);
}

// ---- Real room files --------------------------------------------------------------------------------------------------------

// Each kind of file: the loader that turns its offsets into addresses, and functions that then work on it.
static const struct {
    const char *kind, *loader, *users[7];
} real_kinds[] = {
    {"walls", "initialize_and_relocate_collision_grid", {"Coll_SweepSphereContacts", "Coll_GetGrid0Triangles", "Coll_ResolveHits"}},
    {"floor", "initialize_and_relocate_floor_grid_b",
     {"Coll_FindFloor", "Coll_GetFloorHeight", "Coll_GetFloorSubKind", "Coll_PutOnFloor", "Coll_GetGrid1Triangles",
      "Coll_IsOverGrid1"}},
    {"room", "load_relocate_dispatch_room_sections", {0}},
    {"script", "Script_LoadRoomScript", {"Script_RunRoomStart", "Script_RunRoomRoutine1", "Script_Update", "Script_StartIdleThreads"}},
};

// The file, the addresses the game would have for it, and an arena of places inside the room's grid.
static void add_real_file(u32 address, u8 *out) {
    for (u32 i = 0; i < CHUNK; i++) {
        u32 at = address + i;
        if (at >= REAL_FILE && at < REAL_FILE + real_file.size) out[i] = real_file.bytes[at - REAL_FILE];
    }
    const struct { u32 at, value, size; } set[] = {
        {HELPER_gOptions + 0x17, 1, 1},                  // useArchives, always 1 in the game
        {HELPER_gOptions + 0x60, REAL_FILE_COPY, 4},     // where the room file is read to
        {HELPER_gOptions + 0x64, REAL_FILE, 4},          // the room's script
    };
    for (int k = 0; k < 3; k++)
        if (set[k].at >= address && set[k].at < address + CHUNK)
            memcpy(out + (set[k].at - address), &set[k].value, set[k].size);
    if (address >= ARENA && address < ARENA + ARENA_SIZE) {
        s32 h[8];   // a grid file's header from byte 8: square size, squares each way, corner
        memcpy(h, real_file.bytes + 8, sizeof h);
        for (u32 i = 0; i < CHUNK; i += 4) {
            u64 r = mix(seed * 0x9E3779B97F4A7C15ull + address + i);
            // Every fourth number is a height; the others lie along the room, x and z alike.
            bool x = i % 16 == 0;
            f32 v = i % 16 == 4 ? (f32)((s32)(r % 6000) - 1000)
                    : (f32)(x ? h[4] : h[5]) + (f32)(r % 10000) / 10000.0f * (f32)(x ? h[0] : h[1]) * (f32)(x ? h[2] : h[3]);
            memcpy(out + i, &v, 4);
        }
    }
}

static void test_real_files(const char *list) {
    FILE *f = fopen(list, "r");
    if (!f) { perror(list); exit(2); }
    char kind[20], path[1024], with[80];
    while (fscanf(f, "%19s %1023[^\n]", kind, path) == 2) {
        FILE *p = fopen(path, "rb");
        static u8 bytes[REAL_FILE_COPY - REAL_FILE];
        if (!p) { perror(path); exit(2); }
        real_file = (Image){REAL_FILE, (u32)fread(bytes, 1, sizeof bytes, p), bytes};
        bool whole = feof(p);
        fclose(p);
        if (!whole) { fprintf(stderr, "compare: %s is over 2 MB\n", path); exit(2); }
        const char *name = strrchr(path, '/');
        snprintf(with, sizeof with, " on %s", name ? name + 1 : path);
        for (size_t k = 0; k < sizeof real_kinds / sizeof *real_kinds; k++) {
            if (strcmp(real_kinds[k].kind, kind)) continue;
            const GameFunction *loader = lowered_function(real_kinds[k].loader);
            u64 all = inputs;
            // The loader alone, on the file: its only argument is the file's address.
            first = NULL;
            loader_only = true;
            inputs = 1;
            test_function(loader, with);
            loader_only = false;
            inputs = all;
            first = loader;
            first_original = oracle_at(loader->address);
            for (int u = 0; real_kinds[k].users[u]; u++)
                test_function(lowered_function(real_kinds[k].users[u]), with);
        }
    }
    fclose(f);
}

// ---- A moment of play ---------------------------------------------------------------------------------------------------------

// Our character's record in the game's memory, and what it takes for a step: include/actor_fields.h in the decompilation.
enum { CHARACTER = 0x00476DD0, PLACE = 0x038, MASK = 0x190, MASK_2 = 0x194, SPHERE = 0x1AC, SPHERE_TURNED = 0x1CC };
enum { FROM = ARENA, TO = ARENA + 0x10, HIT = ARENA + 0x20, PUSH = ARENA + 0x30, FACING = ARENA + 0x40 };
static float farthest = 40;    // units from where the character stands that a step may start

static u32 play_word(u32 address) { u32 w; memcpy(&w, play.bytes + address, 4); return w; }
static f32 play_float(u32 address) { f32 f; memcpy(&f, play.bytes + address, 4); return f; }

static void add_play(u32 address, u8 *out) {
    memcpy(out, play.bytes + address, CHUNK);
    if (address != ARENA)
        return;
    f32 *place = (f32 *)out, turn = (f32)(mix(seed) % 62832) / 10000.0f, step = (f32)(mix(seed + 1) % 1200) / 100.0f;
    memset(out, 0, 0x50);
    for (int i = 0; i < 3; i++) {
        f32 away = i == 1 ? 0 : farthest * ((f32)(mix(seed * 3 + (u32)i) % 20001) / 10000.0f - 1);
        place[i] = play_float(CHARACTER + PLACE + 4 * (u32)i) + play_float(CHARACTER + SPHERE_TURNED + 4 * (u32)i) + away;
        place[4 + i] = place[i] + step * (i == 0 ? cosf(turn) : i == 2 ? sinf(turn) : 0);
    }
}

// What Char_MoveCollSphere hands to Coll_SweepSphereContacts.
static Arguments a_step(void) {
    Arguments a = {.ints = {FROM, TO, HIT, PUSH, FACING, play_word(CHARACTER + MASK), play_word(CHARACTER + MASK_2), 0}};
    a.floats[0] = play_float(CHARACTER + SPHERE + 12);
    memcpy(a.our_ints, a.ints, sizeof a.ints);
    u32 bits = float_bits(a.floats[0]);
    a.our_decimals[0] = bits;
    return a;
}

static void test_play(const char *file) {
    static u8 bytes[GAME_RAM_SIZE];
    FILE *f = fopen(file, "rb");
    if (!f || fread(bytes, 1, sizeof bytes, f) != sizeof bytes) { perror(file); exit(2); }
    fclose(f);
    play = (Image){0, sizeof bytes, bytes};
    test_function(lowered_function("Coll_SweepSphereContacts"), " in play");
}

int main(int argc, char **argv) {
    const char *only = NULL, *real = NULL, *moment = NULL;
    for (int i = 3; i < argc; i++) {
        if (!strcmp(argv[i], "--inputs") && i + 1 < argc) inputs = strtoull(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--seed") && i + 1 < argc) first_seed = strtoull(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--only") && i + 1 < argc) only = argv[++i];
        else if (!strcmp(argv[i], "--peek") && i + 1 < argc) peek_address = strtoul(argv[++i], NULL, 16);
        else if (!strcmp(argv[i], "--verbose")) verbose = true;
        else if (!strcmp(argv[i], "--used-stack")) used_stack = true;
        else if (!strcmp(argv[i], "--tame")) tame = true;
        else if (!strcmp(argv[i], "--real") && i + 1 < argc) real = argv[++i];
        else if (!strcmp(argv[i], "--play") && i + 1 < argc) moment = argv[++i];
        else if (!strcmp(argv[i], "--farthest") && i + 1 < argc) farthest = strtof(argv[++i], NULL);
        else if (!strcmp(argv[i], "--calls")) show_calls = true;
        else { fprintf(stderr, "compare: what is %s?\n", argv[i]); return 2; }
    }
    if (argc < 3 || !game_memory_start())
        return 2;
    game_place_program(NULL, 0, 0);
    load_programs(argv[1]);
    load_limits(argv[2]);
    own_data = malloc(GAME_OWN_DATA_END - GAME_OWN_DATA);
    memcpy(own_data, game_memory + GAME_OWN_DATA, GAME_OWN_DATA_END - GAME_OWN_DATA);
    ps2_mem = game_memory;
    mprotect(game_memory, 1ull << 32, PROT_NONE);

    static u8 signal_stack[1 << 16];
    sigaltstack(&(stack_t){.ss_sp = signal_stack, .ss_size = sizeof signal_stack}, NULL);
    struct sigaction action = {.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_NODEFER};
    action.sa_sigaction = on_fault;
    sigaddset(&action.sa_mask, SIGPROF);   // a page is opened, filled and noted as one step
    sigaction(SIGSEGV, &action, NULL);
    sigaction(SIGBUS, &action, NULL);
    struct sigaction simple = {.sa_handler = on_break, .sa_flags = SA_ONSTACK | SA_NODEFER};
    sigaction(SIGFPE, &simple, NULL);
    simple.sa_handler = on_tick;
    simple.sa_flags |= SA_RESTART;
    sigaction(SIGPROF, &simple, NULL);
    // Processor time, not the clock's: on a busy machine an input would be stopped before it had its turn.
    setitimer(ITIMER_PROF, &(struct itimerval){{0, 5000}, {0, 5000}}, NULL);

    if (real) {
        test_real_files(real);
    } else if (moment) {
        test_play(moment);
    } else {
        for (GameModule *m = game_modules; m; m = m->next)
            for (u32 k = 0; k < m->function_count; k++)
                if (!only || !strcmp(only, m->functions[k].name))
                    test_function(&m->functions[k], "");
    }
    if (show_calls)
        for (u32 i = 0; i < GAME_RAM_SIZE / 4; i++)
            if (outside_counts[i] > 1000)
                printf("OUTSIDE %08X %u\n", i * 4, outside_counts[i]);
    printf("functions: %llu the same, %llu differ, %llu without an answer; not run on their own: %llu (kind of argument), %llu "
           "(no original found)\n", (unsigned long long)total.same, (unsigned long long)total.differ,
           (unsigned long long)total.silent, (unsigned long long)total.not_driven, (unsigned long long)total.no_original);
    printf("inputs: %llu compared, %llu differ; left out because the original did not finish:", (unsigned long long)total.inputs,
           (unsigned long long)total.bad_inputs);
    for (int i = BREAK; i < OUTCOMES; i++)
        printf(" %llu %s%s", (unsigned long long)total.ends[i], outcome_names[i], i == OUTCOMES - 1 ? "\n" : ",");
    printf("counted as the same: %llu addresses of locals, %llu addresses of texts; memory words compared: %llu\n",
           (unsigned long long)excused.stack_addresses, (unsigned long long)excused.text_addresses,
           (unsigned long long)excused.words);
    return total.differ != 0;
}
