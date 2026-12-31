#ifdef _WIN32
#include "callers_windows.h"

#include "port.h"

static const uint8_t *program_start(uint32_t *size) {
    const uint8_t *start = (const uint8_t *)GetModuleHandleA(NULL);
    *size = ((const IMAGE_NT_HEADERS *)(start + ((const IMAGE_DOS_HEADER *)start)->e_lfanew))->OptionalHeader.SizeOfImage;
    return start;
}

bool callers_is_ours(const void *place) {
    uint32_t size;
    const uint8_t *start = program_start(&size);
    return (uintptr_t)place - (uintptr_t)start < size;
}

static const GameFunction *game_function(const void *place) {
    const GameFunction *found = NULL;
    for (const GameModule *m = game_modules; m; m = m->next)
        for (uint32_t i = 0; i < m->function_count; i++)
            if (m->functions[i].code && (uintptr_t)m->functions[i].code <= (uintptr_t)place && (!found || (uintptr_t)m->functions[i].code > (uintptr_t)found->code))
                found = &m->functions[i];
    return found;
}

// The game's functions lie together. Nothing says where the last one ends, so that one is left out: what comes after it is not the game's.
bool callers_is_game_code(const void *place) {
    static uintptr_t first = UINTPTR_MAX, last;
    if (!last)
        for (const GameModule *m = game_modules; m; m = m->next)
            for (uint32_t i = 0; i < m->function_count; i++) {
                uintptr_t code = (uintptr_t)m->functions[i].code;
                first = code && code < first ? code : first;
                last = code > last ? code : last;
            }
    return (uintptr_t)place >= first && (uintptr_t)place < last;
}

void callers_name(const void *place, char name[CALLERS_LONGEST]) {
    uint32_t size;
    const uint8_t *start = program_start(&size);
    const GameFunction *function = callers_is_game_code(place) ? game_function(place) : NULL;
    if (function)
        snprintf(name, CALLERS_LONGEST, "g_%s + %llu", function->name, (unsigned long long)((uintptr_t)place - (uintptr_t)function->code));
    else if (callers_is_ours(place))
        snprintf(name, CALLERS_LONGEST, "the program + %llX", (unsigned long long)((uintptr_t)place - (uintptr_t)start));
    else
        snprintf(name, CALLERS_LONGEST, "a library, %p", place);
}

static bool comes_after_a_call(const uint8_t *place) {
    return callers_is_ours(place - 8) && (place[-5] == 0xE8 || (place[-2] == 0xFF && (place[-1] & 0x38) == 0x10) || (place[-3] == 0xFF && (place[-2] & 0x38) == 0x10) ||
                                          (place[-6] == 0xFF && (place[-5] & 0x38) == 0x10));
}

void callers_print(const void *stack) {
    enum { MOST = 40 };
    void *const *end = ((NT_TIB *)NtCurrentTeb())->StackBase, *const *at = (void *const *)((uintptr_t)stack & ~7ull);
    MEMORY_BASIC_INFORMATION page;
    for (int found = 0; at < end && found < MOST; at++) {
        char name[CALLERS_LONGEST];
        if (!callers_is_ours(*at) || VirtualQuery(*at, &page, sizeof page) == 0 || !(page.Protect & (PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE)) ||
            !comes_after_a_call(*at))
            continue;
        callers_name(*at, name);
        fprintf(stderr, "%-3d %s\n", found++, name);
    }
}
#endif
