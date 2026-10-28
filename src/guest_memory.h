// Where the game's memory is, for the native code that checks a pointer before reading through it: the PS2's 32 MB above
// the kernel's first megabyte, and the runtime's extra main memory at 0x02000000 where the game has it (Ps2GameInfo's
// extraRamMb: File 1's models' heap, its models' packets among what's built there). A check of "below 0x2000000" alone
// turns those away
#pragma once

#include "ps2/runtime.h"

#include <cstdint>

namespace GuestMemory
{
constexpr uint32_t Low = 0x100000, Main = 0x2000000, ExtraBase = 0x2000000;

// A pointer word as main memory takes it (the mirrors' and cache bits off): the PS2's 32 MB, or the extra memory kept whole
inline uint32_t Pointer(uint32_t p)
{
    const uint32_t physical = p & 0x1FFFFFFF, extra = ps2_extra_ram();
    return extra != 0 && physical >= ExtraBase && physical - ExtraBase < extra ? physical : p & 0x1FFFFFF;
}

// Whether `n` bytes from the guest address `a` are game memory
inline bool Holds(uint32_t a, uint32_t n)
{
    if (a >= Low && a < Main && n <= Main - a)
    {
        return true;
    }
    const uint32_t extra = ps2_extra_ram();
    return extra != 0 && a >= ExtraBase && a - ExtraBase < extra && n <= extra - (a - ExtraBase);
}
}
