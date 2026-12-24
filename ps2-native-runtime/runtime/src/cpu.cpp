// Calls by address (the function table), COP0 and the FPU's control registers, and the instructions that stop the program
#include <vector>
#include <cstring>
#include <cstdio>
#include <array>
#include <deque>
#include <atomic>
#include <cstdlib>
#include "runtime.h"

#include "platform.h"

#include <algorithm>
#include <map>
#include <memory>
#include <mutex>

namespace Ps2
{
const Ps2FunctionEntry* FindFunction(u32 address)
{
    const Ps2FunctionEntry* begin = ps2_function_table;
    const Ps2FunctionEntry* end = ps2_function_table + ps2_function_count;
    const Ps2FunctionEntry* it =
        std::upper_bound(begin, end, address, [](u32 a, const Ps2FunctionEntry& e) { return a < e.start; });
    if (it == begin)
    {
        return nullptr;
    }
    --it;
    return address < it->end ? it : nullptr;
}

void Call(Ps2Cpu* c, u32 address) { ps2_call(c, address); }

namespace
{
bool MemoryHolds(u32 address, u32 word) { return *reinterpret_cast<const u32*>(ps2_mem + address) == word; }

bool HeadInMemory(const Ps2OverlayFunction& f)
{
    for (u32 n = 0; n < 4; n++)
    {
        if (!MemoryHolds(f.start + 4 * n, f.head[n]))
        {
            return false;
        }
    }
    return true;
}

bool OverlayInMemory(const Ps2Overlay& o)
{
    for (u32 n = 0; n < o.checkCount; n++)
    {
        if (!MemoryHolds(o.check[n].address, o.check[n].word))
        {
            return false;
        }
    }
    return true;
}
}

// The overlay function starting at an address whose overlay is in memory (recomp.h), or a stop that says what's there
const Ps2OverlayFunction* FindOverlayFunction(u32 address)
{
    const Ps2OverlayFunction* begin = ps2_overlay_function_table;
    const Ps2OverlayFunction* end = begin + ps2_overlay_function_count;
    const Ps2OverlayFunction* first =
        std::lower_bound(begin, end, address, [](const Ps2OverlayFunction& f, u32 a) { return f.start < a; });
    // The candidates whose first words are in memory; when several are (the same code at the same address in two
    // overlays), the one whose overlay's check words are
    const Ps2OverlayFunction* head = nullptr;
    const Ps2OverlayFunction* found = nullptr;
    int heads = 0;
    int overlays = 0;
    for (const Ps2OverlayFunction* f = first; f != end && f->start == address; ++f)
    {
        if (HeadInMemory(*f))
        {
            head = f;
            heads++;
            if (OverlayInMemory(ps2_overlays[f->overlay]))
            {
                found = f;
                overlays++;
            }
        }
    }
    if (heads <= 1)
    {
        return head;
    }
    if (overlays != 1)
    {
        Fatal("call to %08x: %d overlays have this function's first words and %d of them are in memory", address, heads,
              overlays);
    }
    return found;
}
}

using namespace Ps2;

extern "C" thread_local int ps2_verify_running;
extern "C" thread_local unsigned long long ps2_verify_polls;
extern "C" thread_local unsigned ps2_verify_address;
extern "C" thread_local unsigned long long ps2_verify_polls_start;

// Set before the game runs: how the functions a game's own ported source stands in for run (recomp.h)
// Declared extern "C" in ps2/recomp.h: GCC rejects an initializer on a definition that says extern itself
int ps2_ported_mode = [] {
    const char* v = std::getenv("PS2_PORTED_MODE");
    if (v == nullptr)
        return 0;
    return std::strcmp(v, "recompiled") == 0 ? 1 : std::strcmp(v, "verify") == 0 ? 2 : std::strcmp(v, "select") == 0 ? 3 : 0;
}();

namespace
{
// The main memory and the registers the callers rely on, kept for the verify mode's comparison
struct Snapshot
{
    std::vector<u8> memory;
    Ps2Cpu cpu;
};

constexpr u32 VerifyMemoryBytes = 0x2000000;

void Take(Snapshot& s, const Ps2Cpu* c)
{
    s.memory.assign(ps2_mem, ps2_mem + VerifyMemoryBytes);
    s.cpu = *c;
}

void Put(const Snapshot& s, Ps2Cpu* c)
{
    std::memcpy(ps2_mem, s.memory.data(), VerifyMemoryBytes);
    *c = s.cpu;
}
}

namespace
{
// What a run did with each function the game's own ported source stands in for (not the default mode: the ported source runs
// there with nothing counted): the calls, those compared (verify mode) and those whose comparison differed
struct PortedCount
{
    u64 calls = 0;
    u64 checked = 0;
    u64 differed = 0;
    u64 pollsDiffered = 0;   // checks where the ported source polled a different number of times than the recompiled body
    u64 f0Only = 0;      // compared as different in f0 alone: meaningful only for a function that returns a float
    u64 v0Only = 0;      // compared as different in v0 (r2) alone: no difference for a function that returns void
};
std::mutex g_portedLock;
std::map<u32, PortedCount> g_portedCounts;

void CountPorted(u32 address, bool checked, bool differed, bool f0Only = false, bool pollsDiffer = false, bool v0Only = false)
{
    std::lock_guard<std::mutex> guard(g_portedLock);
    PortedCount& n = g_portedCounts[address];
    n.calls++;
    n.checked += checked ? 1 : 0;
    n.differed += differed ? 1 : 0;
    n.f0Only += f0Only ? 1 : 0;
    n.v0Only += v0Only ? 1 : 0;
    n.pollsDiffered += pollsDiffer ? 1 : 0;
}
}

namespace Ps2
{
void PortedReport(const char* path)
{
    std::lock_guard<std::mutex> guard(g_portedLock);
    if (FILE* f = std::fopen(path, "w"))
    {
        std::fprintf(f, "# address calls checked differed f0only pollsdiffer v0only\n");
        for (const auto& [address, n] : g_portedCounts)
        {
            std::fprintf(f, "%08x %llu %llu %llu %llu %llu %llu\n", address, static_cast<unsigned long long>(n.calls),
                         static_cast<unsigned long long>(n.checked), static_cast<unsigned long long>(n.differed),
                         static_cast<unsigned long long>(n.f0Only), static_cast<unsigned long long>(n.pollsDiffered),
                         static_cast<unsigned long long>(n.v0Only));
        }
        std::fclose(f);
    }
}
}

namespace
{
// The hex addresses in an environment variable, commas between
std::vector<u32> AddressList(const char* name)
{
    std::vector<u32> list;
    if (const char* v = std::getenv(name))
        for (const char* p = v; *p != '\0';)
        {
            char* end = nullptr;
            const unsigned long a = std::strtoul(p, &end, 16);
            if (end == p)
                break;
            list.push_back(static_cast<u32>(a));
            p = *end == ',' ? end + 1 : end;
        }
    return list;
}
}

extern "C" void ps2_ported_other_mode(Ps2Cpu* c, Ps2Function recompiled, Ps2Function ported, u32 address)
{
    if (ps2_ported_mode == 3)
    {
        // PS2_PORTED_MODE=select: the ported source runs for the functions in PS2_PORTED_ONLY (all when it is not set) except
        // those in PS2_PORTED_SKIP, the recompiled body for the rest (to find which converted function breaks a run)
        static const std::vector<u32> only = AddressList("PS2_PORTED_ONLY");
        static const std::vector<u32> skip = AddressList("PS2_PORTED_SKIP");
        const bool use = (only.empty() || std::find(only.begin(), only.end(), address) != only.end()) &&
                         std::find(skip.begin(), skip.end(), address) == skip.end();
        CountPorted(address, false, false);
        (use ? ported : recompiled)(c);
        return;
    }
    if (ps2_ported_mode == 1)
    {
        CountPorted(address, false, false);
        recompiled(c);
        return;
    }
    // Both, from the same state: the recompiled one's result stays, the ported one's is compared with it. PS2_VERIFY_FUNCTIONS
    // (hex addresses, commas between) narrows it to those functions: running one twice from a restored memory is only right for
    // a function that touches nothing but main memory (not the disc, the sound, the graphics or the other threads)
    static const std::vector<u32> only = AddressList("PS2_VERIFY_FUNCTIONS");
    if (!only.empty() && std::find(only.begin(), only.end(), address) == only.end())
    {
        // not one to check: the recompiled body, as the game runs (a ported function not yet checked may not be sound)
        CountPorted(address, false, false);
        recompiled(c);
        return;
    }
    // PS2_VERIFY_LIMIT=N: each function is compared for its first N calls only, the recompiled body alone after that (a function the
    // game calls tens of thousands of times would take hours)
    static const unsigned limit = [] {
        const char* v = std::getenv("PS2_VERIFY_LIMIT");
        return v != nullptr ? static_cast<unsigned>(std::strtoul(v, nullptr, 0)) : 0u;
    }();
    if (limit != 0)
    {
        static std::mutex limitLock;
        static std::map<u32, unsigned> seen;
        bool over;
        {
            std::lock_guard<std::mutex> guard(limitLock);    // not held while the function runs: it can call another checked one
            over = ++seen[address] > limit;
        }
        if (over)
        {
            CountPorted(address, false, false);
            recompiled(c);
            return;
        }
    }
    // A checked function can call another checked one: each depth of nesting has its own snapshots
    static thread_local std::deque<std::array<Snapshot, 3>> snapshots;   // a deque: an outer level's snapshots stay where they are
    const size_t depth = static_cast<size_t>(ps2_verify_running);
    if (snapshots.size() <= depth)
        snapshots.resize(depth + 1);
    Snapshot& before = snapshots[depth][0];
    Snapshot& rec = snapshots[depth][1];
    Snapshot& again = snapshots[depth][2];
    struct NoService
    {
        NoService() { ps2_verify_running++; }
        ~NoService() { ps2_verify_running--; }
    } noService;
    static std::atomic<unsigned> calls{0}, mismatches{0};
    Take(before, c);
    const unsigned long long polls0 = ps2_verify_polls;
    ps2_verify_address = address;
    ps2_verify_polls_start = polls0;
    recompiled(c);
    const unsigned long long pollsRecompiled = ps2_verify_polls - polls0;
    Take(rec, c);
    // The recompiled one again, from the same state: what differs between its two runs (the other threads' and the hardware's
    // writes) is not the ported source's to match
    Put(before, c);
    recompiled(c);
    Take(again, c);
    Put(before, c);
    const unsigned long long polls1 = ps2_verify_polls;
    ported(c);
    const unsigned long long pollsPorted = ps2_verify_polls - polls1;
    // The registers the game's callers rely on after a call: the results, the saved registers, the stack and global pointers
    bool differs = false;
    bool otherThanV0 = false;     // a difference in any register but v0, or in memory
    const int regs[] = {2, 16, 17, 18, 19, 20, 21, 22, 23, 28, 29, 30};
    for (int r : regs)
    {
        if (c->r[r].uw[0] != rec.cpu.r[r].uw[0])
        {
            std::fprintf(stderr, "[verify] %08x: register r%d ported %08x recompiled %08x\n", address, r, c->r[r].uw[0],
                         rec.cpu.r[r].uw[0]);
            differs = true;
            otherThanV0 |= r != 2;
        }
    }
    // f0 is the result of a function that returns a float, and the last float it left for any other: told apart by the return type
    // (the converted source's), so a difference in f0 alone is counted apart
    const bool f0Differs = c->f[0].u != rec.cpu.f[0].u && std::memcmp(&c->f[0], &rec.cpu.f[0], 4) != 0;
    // Memory below the stack pointer the call began with is the callee's dead scratch: left out
    const u32 stackTop = before.cpu.r[29].uw[0] & 0x1FFFFFF;
    const u32 stackLow = stackTop > 0x10000 ? stackTop - 0x10000 : 0;
    unsigned shown = 0, total = 0;
    for (u32 i = 0; i < VerifyMemoryBytes; i++)
    {
        if (ps2_mem[i] != rec.memory[i] && rec.memory[i] == again.memory[i] && !(i >= stackLow && i < stackTop))
        {
            if (shown < 4)
            {
                std::fprintf(stderr, "[verify] %08x: memory %08x ported %02x recompiled %02x (a0=%08x a1=%08x a2=%08x)\n", address, i,
                             ps2_mem[i], rec.memory[i], before.cpu.r[4].uw[0], before.cpu.r[5].uw[0], before.cpu.r[6].uw[0]);
                shown++;
            }
            total++;
            differs = true;
            otherThanV0 = true;
        }
    }
    if (total > shown)
        std::fprintf(stderr, "[verify] %08x: %u bytes of memory differ\n", address, total);
    const unsigned n = ++calls;
    {
        // How often each function was checked: said at its 1st, 10th, 100th and 1000th check (a function the run never reached
        // is not verified by it)
        static std::mutex lock;
        static std::map<u32, unsigned> perFunction;
        unsigned k;
        {
            std::lock_guard<std::mutex> guard(lock);
            k = ++perFunction[address];
        }
        if (k == 1 || k == 10 || k == 100 || k == 1000)
            std::fprintf(stderr, "[verify] %08x: %u calls checked\n", address, k);
    }
    CountPorted(address, true, differs, f0Differs && !differs, pollsPorted != pollsRecompiled, differs && !otherThanV0);
    if (differs)
        ++mismatches;
    if (n % 500 == 0)
        std::fprintf(stderr, "[verify] %u calls checked, %u differ\n", n, mismatches.load());
    // Carry on from the recompiled one's result
    Put(rec, c);
}

extern "C" void ps2_call(Ps2Cpu* c, u32 address)
{
    const Ps2FunctionEntry* f = FindFunction(address & 0x1FFFFFFF);
    if (f == nullptr)
    {
        if (const Ps2OverlayFunction* o = FindOverlayFunction(address & 0x1FFFFFFF))
        {
            PS2_LOG(LogCall, "call %08x (%s)", address, ps2_overlays[o->overlay].file);
            c->depth++;
            o->function(c);
            c->depth--;
            return;
        }
        for (u32 n = 0; n < ps2_overlay_count; n++)
        {
            const Ps2Overlay& o = ps2_overlays[n];
            if ((address & 0x1FFFFFFF) >= o.base && (address & 0x1FFFFFFF) < o.end && OverlayInMemory(o))
            {
                Fatal("call to %08x: not a function start of %s, the overlay in memory there (add it to its extra functions)",
                      address, o.file);
            }
        }
    }
    if (f == nullptr || f->start != (address & 0x1FFFFFFF))
    {
        if (f != nullptr)
        {
            Fatal("call to %08x: inside the function at %08x, not a start (add it to the config's extra functions)", address,
                  f->start);
        }
        Fatal("call to %08x: no code there", address);
    }
    PS2_LOG(LogCall, "call %08x", address);
    c->depth++;
    f->function(c);
    c->depth--;
}

namespace
{
// The host's places kept for the guest's setjmp buffers, by their addresses
std::mutex g_jumpLock;
struct Place
{
    ps2_host_jmp_buf buf;
};
std::map<u32, std::unique_ptr<Place>> g_jumps;

// The host stacks of the guest's own stacks (by the guest SP they started at): a game's thread restarted on the same stack
// gets the same host stack, as the old one's frames are gone in the guest too
constexpr size_t HostStackSize = 2 << 20;
std::map<u32, u8*> g_stacks;

struct StackStart
{
    Ps2Cpu* c;
};

__attribute__((noreturn)) void RunOnStack(void* arg)
{
    Ps2Cpu* c = static_cast<StackStart*>(arg)->c;
    // JR RA at the bottom of the guest's stack: on at whatever RA says, each time the code returns here
    for (;;)
    {
        ps2_call(c, c->r[31].uw[0]);
    }
}

// FUNCTION(ARG) called with the stack pointer at TOP (16-byte aligned), as the host's calling convention passes a first
// argument; it never returns (it leaves by PS2_HOST_LONGJMP), so nothing of this frame is kept
__attribute__((noreturn)) void CallOnHostStack(u8* top, void (*function)(void*), void* arg)
{
#if defined(__aarch64__)
    asm volatile("mov sp, %0\n\tmov x0, %2\n\tblr %1\n\tbrk #1" : : "r"(top), "r"(function), "r"(arg) : "memory");
#elif defined(__x86_64__) && defined(_WIN32)
    // Windows x64: the argument in rcx, and the 32 bytes of shadow space the callee may use above its return address
    asm volatile("mov %0, %%rsp\n\tsub $32, %%rsp\n\tcall *%1\n\tud2" : : "r"(top), "r"(function), "c"(arg) : "memory");
#elif defined(__x86_64__)
    // System V: the argument in rdi
    asm volatile("mov %0, %%rsp\n\tcall *%1\n\tud2" : : "r"(top), "r"(function), "D"(arg) : "memory");
#else
#error "a host stack switch for this processor"
#endif
    __builtin_unreachable();
}
}

extern "C" ps2_host_jmp_buf* ps2_setjmp_buffer(Ps2Cpu* c, u32 buffer)
{
    (void)c;
    std::lock_guard<std::mutex> lock(g_jumpLock);
    std::unique_ptr<Place>& place = g_jumps[buffer & 0x1FFFFFFF];
    if (!place)
    {
        place = std::make_unique<Place>();
    }
    return &place->buf;
}

extern "C" void ps2_longjmp(Ps2Cpu* c, u32 buffer)
{
    (void)c;
    ps2_host_jmp_buf* place = nullptr;
    {
        std::lock_guard<std::mutex> lock(g_jumpLock);
        auto it = g_jumps.find(buffer & 0x1FFFFFFF);
        if (it != g_jumps.end())
        {
            place = &it->second->buf;
        }
    }
    if (place == nullptr)
    {
        Fatal("longjmp to %08x: no setjmp kept a place there (a setjmp reached by an indirect call?)", buffer);
    }
    PS2_HOST_LONGJMP(*place);
}

extern "C" void ps2_switch_stack(Ps2Cpu* c, u32 sp, u32 pc)
{
    u8* stack;
    {
        std::lock_guard<std::mutex> lock(g_jumpLock);
        u8*& slot = g_stacks[sp & 0x1FFFFFFF];
        if (slot == nullptr)
        {
            // The lowest page left inaccessible: an overflow faults instead of running into other memory
            slot = Platform::AllocateStack(HostStackSize, 16384);
            if (slot == nullptr)
            {
                Fatal("no memory for a host stack for the guest's stack at %08x", sp);
            }
            PS2_LOG(LogThread, "a host stack for the guest's stack at %08x", sp);
        }
        stack = slot;
    }
    c->r[29].sd[0] = static_cast<s32>(sp);
    c->r[31].sd[0] = static_cast<s32>(pc);
    static thread_local StackStart start;
    start.c = c;
    CallOnHostStack(stack + HostStackSize, RunOnStack, &start);
}

extern "C" void ps2_undecodable(Ps2Cpu* c, u32 pc, u32 word)
{
    (void)c;
    Fatal("%08x: %08x isn't an instruction: this overlay's code decrypts itself as it runs, and the recompiled code is what's "
          "on the disc, still encrypted here",
          pc, word);
}

extern "C" void ps2_break(Ps2Cpu* c, u32 pc)
{
    (void)c;
    // A game's assert or its debugger stop: the program goes on, as it would with no debugger to stop it. Logged the first
    // time with where it was called from (a timeout's report may break on every turn of its loop)
    if (Once("break " + std::to_string(pc)))
    {
        Log("break at %08x (logged once)", pc);
        Backtrace();
    }
}

namespace
{
// COP0's EPC and ErrorEPC: only a game's own kernel-mode code uses them (the HLE kernel takes exceptions itself)
u32 g_epc = 0;
u32 g_errorEpc = 0;
}

extern "C" u32 ps2_eret(Ps2Cpu* c, u32 pc)
{
    u32 status = KernelStatus();
    bool error = (status & 4) != 0;
    u32 target = error ? g_errorEpc : g_epc;
    KernelSetStatus(c, status & ~(error ? 4u : 2u));
    PS2_LOG(LogKernel, "eret at %08x to %08x (%s)", pc, target, error ? "ErrorEPC" : "EPC");
    return target;
}

extern "C" u32 ps2_mfc0(Ps2Cpu* c, int reg)
{
    (void)c;
    switch (reg)
    {
    case 9: // Count: the core's clock, twice the bus's
        return static_cast<u32>(BusCycles() * 2);
    case 12:
        return KernelStatus();
    case 14:
        return g_epc;
    case 15: // PRId
        return 0x2E20;
    case 16: // Config
        return 0x440;
    case 30:
        return g_errorEpc;
    default:
        return 0;
    }
}

extern "C" void ps2_mtc0(Ps2Cpu* c, int reg, u32 value)
{
    switch (reg)
    {
    case 12:
        KernelSetStatus(c, value);
        return;
    case 14:
        g_epc = value;
        return;
    case 30:
        g_errorEpc = value;
        return;
    default:
        if (Once("mtc0 " + std::to_string(reg)))
        {
            PS2_LOG(LogKernel, "mtc0 $%d = %08x", reg, value);
        }
    }
}

extern "C" int ps2_cpcond0(Ps2Cpu* c)
{
    (void)c;
    // The DMAC's channels in D_PCR's CPC bits are all done: transfers finish when they're started
    return 1;
}

extern "C" u32 ps2_cfc1(Ps2Cpu* c, int reg)
{
    if (reg == 0)
    {
        return 0x2E30;
    }
    if (reg == 31)
    {
        return c->fcr31;
    }
    return 0;
}

extern "C" void ps2_ctc1(Ps2Cpu* c, int reg, u32 value)
{
    if (reg == 31)
    {
        c->fcr31 = value;
    }
}
