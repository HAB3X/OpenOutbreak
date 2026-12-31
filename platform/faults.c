// A use of memory that is not there ends the program with a report that names the place in the game and in the code.
#if defined(__linux__)
#define _GNU_SOURCE              // dladdr and the names of the registers
#endif
#include "port.h"
#include "way_out.h"

#ifndef _WIN32
#include <dlfcn.h>
#include <signal.h>
#include <stddef.h>
#include <sys/ucontext.h>

typedef struct Place {
    void *instruction, *caller;      // caller: where the function goes back to, if it has called no other yet
} Place;

static Place place_of(const ucontext_t *context) {
#if defined(__APPLE__) && defined(__aarch64__)
    return (Place){(void *)context->uc_mcontext->__ss.__pc, (void *)context->uc_mcontext->__ss.__lr};
#elif defined(__APPLE__)
    return (Place){(void *)context->uc_mcontext->__ss.__rip, *(void **)context->uc_mcontext->__ss.__rsp};
#elif defined(__aarch64__)
    return (Place){(void *)context->uc_mcontext.pc, (void *)context->uc_mcontext.regs[30]};
#else
    return (Place){(void *)context->uc_mcontext.gregs[REG_RIP], *(void **)context->uc_mcontext.gregs[REG_RSP]};
#endif
}

static void go_on_at(ucontext_t *context, void (*code)(void)) {
#if defined(__APPLE__) && defined(__aarch64__)
    context->uc_mcontext->__ss.__pc = (uintptr_t)code;
#elif defined(__APPLE__)
    context->uc_mcontext->__ss.__rip = (uintptr_t)code;
    context->uc_mcontext->__ss.__rsp = ((context->uc_mcontext->__ss.__rsp - 256) & ~15ull) - 8;       // as a call leaves it
#elif defined(__aarch64__)
    context->uc_mcontext.pc = (uintptr_t)code;
#else
    context->uc_mcontext.gregs[REG_RIP] = (greg_t)(uintptr_t)code;
    context->uc_mcontext.gregs[REG_RSP] = ((context->uc_mcontext.gregs[REG_RSP] - 256) & ~15ll) - 8;
#endif
}

// The lowering tool puts the game's functions into a section of their own; the linker knows where it begins and ends.
#ifdef __APPLE__
extern const char game_code_start[] __asm("section$start$__TEXT$__game"), game_code_end[] __asm("section$end$__TEXT$__game");
#else
extern const char game_code_start[] __asm("__start_game_code") __attribute__((weak)), game_code_end[] __asm("__stop_game_code") __attribute__((weak));
#endif
static bool is_game_code(const void *place) { return (const char *)place >= game_code_start && (const char *)place < game_code_end; }

static void on_fault(int number, siginfo_t *info, void *context) {
    Place at = place_of(context);
    uint64_t offset = (uint64_t)((uint8_t *)info->si_addr - game_memory);
    // In a match another player's numbers can lead there. The game's step is left, but only from its own code or from a copy of memory it asked for:
    // there nothing of ours is half done.
    if (offset < 1ull << 32 && (is_game_code(at.instruction) || is_game_code(at.caller)) && way_out_is_open()) {
        go_on_at(context, way_out_after_fault);
        return;
    }
    // The list of callers that stop_program prints leaves out a function that calls no other, so it is named here.
    Dl_info place = {0};
    void *instruction = at.instruction;
    const char *name = dladdr(instruction, &place) && place.dli_sname ? place.dli_sname : "no known function";
    unsigned long within = place.dli_saddr ? (unsigned long)((char *)instruction - (char *)place.dli_saddr) : 0;
    if (offset < 1ull << 32)
        stop_program("the game used address %08llX, where it has no memory, in %s + %lu", (unsigned long long)offset, name, within);
    stop_program("a fault in the program itself: signal %d at %p, in %s + %lu", number, info->si_addr, name, within);
}

void catch_faults(void) {
    static uint8_t stack[1 << 17];   // a fault may be a full stack, so its report needs one of its own
    sigaltstack(&(stack_t){.ss_sp = stack, .ss_size = sizeof stack}, NULL);
    struct sigaction action = {.sa_flags = SA_SIGINFO | SA_ONSTACK};
    action.sa_sigaction = on_fault;
    sigaction(SIGSEGV, &action, NULL);
    sigaction(SIGBUS, &action, NULL);
}
#else
#include "callers_windows.h"

// The game's functions leave no word in the program for Windows on how they use the stack. So Windows cannot find the way back through them, and a
// fault has to be taken here, before it tries.
static LONG CALLBACK on_fault(EXCEPTION_POINTERS *what) {
    const EXCEPTION_RECORD *fault = what->ExceptionRecord;
    CONTEXT *at = what->ContextRecord;
    const void *instruction = (const void *)at->Rip;
    bool memory = fault->ExceptionCode == EXCEPTION_ACCESS_VIOLATION || fault->ExceptionCode == EXCEPTION_IN_PAGE_ERROR;
    if (!memory && fault->ExceptionCode != EXCEPTION_STACK_OVERFLOW && fault->ExceptionCode != EXCEPTION_ILLEGAL_INSTRUCTION &&
        fault->ExceptionCode != EXCEPTION_INT_DIVIDE_BY_ZERO)
        return EXCEPTION_CONTINUE_SEARCH;
    if (!callers_is_ours(instruction) && !(memory && fault->ExceptionInformation[1] - (uintptr_t)game_memory < 1ull << 32))
        return EXCEPTION_CONTINUE_SEARCH;                       // a driver's, which may well look after it itself
    uint64_t offset = memory ? (uint64_t)fault->ExceptionInformation[1] - (uintptr_t)game_memory : UINT64_MAX;
    const void *caller = fault->ExceptionCode == EXCEPTION_STACK_OVERFLOW ? NULL : *(void **)at->Rsp;
    if (offset < 1ull << 32 && (callers_is_game_code(instruction) || callers_is_game_code(caller)) && way_out_is_open()) {
        at->Rip = (uintptr_t)way_out_after_fault;
        at->Rsp = ((at->Rsp - 256) & ~15ull) - 8;               // as a call leaves it
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    char place[CALLERS_LONGEST];
    callers_name(instruction, place);
    fflush(stdout);
    if (offset < 1ull << 32)
        fprintf(stderr, "[%5u] the game used address %08llX, where it has no memory, in %s\n", game_step(), (unsigned long long)offset, place);
    else
        fprintf(stderr, "[%5u] a fault in the program itself: %08lX at %p, in %s\n", game_step(), fault->ExceptionCode,
                memory ? (void *)fault->ExceptionInformation[1] : instruction, place);
    callers_print((const void *)at->Rsp);
    fflush(stderr);
    TerminateProcess(GetCurrentProcess(), 1);
    return EXCEPTION_CONTINUE_SEARCH;
}

void catch_faults(void) {
    ULONG room = 1 << 16;                     // a fault may be a full stack, and its report needs some
    SetThreadStackGuarantee(&room);
    AddVectoredExceptionHandler(1, on_fault);
}
#endif
