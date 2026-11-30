// The EE's address space: a 4 GB reservation of the host's, with main memory mapped at its mirrors and the scratchpad at
// 0x70000000. A guest address is an offset into it, so a load is one host load. Addresses nothing is mapped at fault: the
// handler names the guest address.
#include "runtime.h"

#include "platform.h"

u8* ps2_mem = nullptr;
u32 Ps2::g_extraRamSize = 0;

namespace Ps2
{
namespace
{
// Main memory's mirrors: the kernel's segments (kseg0, kseg1) and the uncached and accelerated views
constexpr u32 Mirrors[] = {0x00000000u, 0x20000000u, 0x30000000u, 0x80000000u, 0xA0000000u};

std::vector<u32> MirrorsAt(u32 offset)
{
    std::vector<u32> places;
    for (u32 mirror : Mirrors)
    {
        places.push_back(mirror + offset);
    }
    return places;
}

void ReportFault(const void* address, const char* kind)
{
    const u8* at = static_cast<const u8*>(address);
    if (ps2_mem != nullptr && at >= ps2_mem && at < ps2_mem + 0x100000000ull)
    {
        fprintf(stderr, "\n[ps2] %s: the guest touched unmapped address 0x%08llx\n", kind,
                static_cast<unsigned long long>(at - ps2_mem));
    }
    else
    {
        fprintf(stderr, "\n[ps2] %s at host address %p\n", kind, address);
    }
    if (t_cpu != nullptr)
    {
        fprintf(stderr, "[ps2] ra=%08x sp=%08x a0=%08x a1=%08x v0=%08x\n", t_cpu->r[31].uw[0], t_cpu->r[29].uw[0],
                t_cpu->r[4].uw[0], t_cpu->r[5].uw[0], t_cpu->r[2].uw[0]);
    }
    fflush(stderr);
    Platform::WriteCallStack(2);
    // (stderr's writes above reached the log file too; the frames are written to fd 2 directly)
    if (LogFileDescriptor() >= 0)
    {
        Platform::WriteCallStack(LogFileDescriptor());
    }
}
}

void MemoryInit(u32 extraRamMb)
{
    std::vector<Platform::MemoryBlock> blocks = {{RamSize, MirrorsAt(0), "main memory"},
                                                 {ScratchpadSize, {ScratchpadBase}, "the scratchpad"}};
    // The game's extra memory: a second region after the PS2's 32 MB, at the same mirrors
    if (extraRamMb != 0)
    {
        if (extraRamMb > 224)
        {
            Fatal("extra main memory of %u MB reaches the hardware registers (224 at most)", extraRamMb);
        }
        g_extraRamSize = extraRamMb << 20;
        blocks.push_back({g_extraRamSize, MirrorsAt(ExtraRamBase), "extra main memory"});
    }
    ps2_mem = Platform::MapGuestSpace(blocks);
    Platform::HandleFaults(ReportFault);
}

extern "C" uint32_t ps2_extra_ram(void) { return g_extraRamSize; }

u8* DmaHost(u32 address)
{
    if (address & 0x80000000u)
    {
        return ps2_mem + ScratchpadBase + (address & (ScratchpadSize - 1));
    }
    return ps2_mem + EePhysical(address, RamSize - 1);
}

std::string ReadString(u32 address, u32 max)
{
    std::string out;
    for (u32 i = 0; i < max; i++)
    {
        char ch = static_cast<char>(ps2_mem[address + i]);
        if (ch == 0)
        {
            break;
        }
        out += ch;
    }
    return out;
}
}
