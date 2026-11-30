// The host-dependent parts of the runtime (platform.h), checked on the host they're built for: ps2_platform_test.
// - the guest's address space: main memory seen at each mirror, the extra memory at its mirrors, the scratchpad
// - the guest's stacks: a switch to a stack of its own, a second switch from there, a longjmp back to the first switched stack
//   and one back to the host's own; the caller's nonvolatile registers (Windows x64's xmm6-15 among them) kept across that
// - the fault handler: a guest address nothing is mapped at, and a host fault on a switched stack, each named before the
//   program ends (each in a child run of this program)
// - the log: a log file in a folder with a non-ASCII name, everything written before an immediate exit in it (a child run)
// - the thread times, the UTC offset, the settings folder, --control's channel
// Exits non-zero on any failure
#include "../../src/platform.h"
#include "../../src/runtime.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>

#if defined(_WIN32)
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

using namespace Ps2;
namespace fs = std::filesystem;

namespace
{
int g_failures = 0;

void Check(bool ok, const std::string& what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    std::fflush(stdout);
    if (!ok)
    {
        g_failures++;
    }
}

// --- the stacks: the guest's functions, run by ps2_switch_stack as a game's threads are
constexpr u32 JumpMain = 0x00080000;   // the host's own stack's place
constexpr u32 JumpFirst = 0x00080100;  // the first switched stack's
constexpr u32 First = 0x00100000;      // runs on the first switched stack
constexpr u32 Second = 0x00100100;     // runs on the second
constexpr u32 FaultOnStack = 0x00100200;

std::atomic<uintptr_t> g_firstStack{0}, g_secondStack{0};
std::atomic<int> g_backOnFirst{0};

// Every nonvolatile vector register changed (the code that runs before a longjmp leaves them as it likes)
void ClobberVectorRegisters()
{
#if defined(__x86_64__)
    asm volatile("pcmpeqd %%xmm6, %%xmm6\n\tpcmpeqd %%xmm7, %%xmm7\n\tpcmpeqd %%xmm8, %%xmm8\n\tpcmpeqd %%xmm9, %%xmm9\n\t"
                 "pcmpeqd %%xmm10, %%xmm10\n\tpcmpeqd %%xmm11, %%xmm11\n\tpcmpeqd %%xmm12, %%xmm12\n\t"
                 "pcmpeqd %%xmm13, %%xmm13\n\tpcmpeqd %%xmm14, %%xmm14\n\tpcmpeqd %%xmm15, %%xmm15"
                 :
                 :
                 : "xmm6", "xmm7", "xmm8", "xmm9", "xmm10", "xmm11", "xmm12", "xmm13", "xmm14", "xmm15");
#elif defined(__aarch64__)
    asm volatile("movi v8.2d, #-1\n\tmovi v9.2d, #-1\n\tmovi v10.2d, #-1\n\tmovi v11.2d, #-1\n\tmovi v12.2d, #-1\n\t"
                 "movi v13.2d, #-1\n\tmovi v14.2d, #-1\n\tmovi v15.2d, #-1"
                 :
                 :
                 : "v8", "v9", "v10", "v11", "v12", "v13", "v14", "v15");
#endif
}

void SecondFunction(Ps2Cpu* c)
{
    volatile int here = 0;
    g_secondStack = reinterpret_cast<uintptr_t>(&here);
    ClobberVectorRegisters();
    ps2_longjmp(c, JumpFirst);
}

void FirstFunction(Ps2Cpu* c)
{
    volatile int here = 0x1234;
    g_firstStack = reinterpret_cast<uintptr_t>(&here);
    if (PS2_HOST_SETJMP(*ps2_setjmp_buffer(c, JumpFirst)) == 0)
    {
        ps2_switch_stack(c, 0x01E00000, Second);
    }
    // Back from the second stack: this frame is as it was
    g_backOnFirst = here == 0x1234 ? 1 : -1;
    ClobberVectorRegisters();
    ps2_longjmp(c, JumpMain);
}

void FaultOnStackFunction(Ps2Cpu*)
{
    volatile int* nowhere = reinterpret_cast<volatile int*>(16);
    *nowhere = 1;
}
}

// This test's function table, a game's would be the recompiled one (sorted by address)
extern "C" {
const Ps2FunctionEntry ps2_function_table[3] = {
    {First, First + 0x100, FirstFunction},
    {Second, Second + 0x100, SecondFunction},
    {FaultOnStack, FaultOnStack + 0x100, FaultOnStackFunction},
};
const u32 ps2_function_count = 3;
const Ps2OverlayFunction ps2_overlay_function_table[1] = {};
const u32 ps2_overlay_function_count = 0;
const Ps2Overlay ps2_overlays[1] = {};
const u32 ps2_overlay_count = 0;
}

namespace
{
Ps2Cpu g_cpu = {};

// From the host's stack to the first switched one and back by longjmp; the values held in nonvolatile registers across it
// come back as they were (the setjmp's function keeps its caller's registers)
__attribute__((noinline)) bool SwitchAndComeBack()
{
    if (PS2_HOST_SETJMP(*ps2_setjmp_buffer(&g_cpu, JumpMain)) == 0)
    {
        ps2_switch_stack(&g_cpu, 0x01F00000, First);
    }
    return true;
}

__attribute__((noinline)) bool VectorRegistersKept()
{
#if defined(__x86_64__)
    // Known values in xmm6 and xmm15 (nonvolatile on Windows x64; on System V every xmm register is the caller's to keep, and
    // the compiler keeps them around the call itself)
    const double six = 6.5, fifteen = 15.25;
    double sixAfter = 0, fifteenAfter = 0;
    asm volatile("movsd %0, %%xmm6\n\tmovsd %1, %%xmm15" : : "m"(six), "m"(fifteen) : "xmm6", "xmm15");
    SwitchAndComeBack();
    asm volatile("movsd %%xmm6, %0\n\tmovsd %%xmm15, %1" : "=m"(sixAfter), "=m"(fifteenAfter));
#if defined(_WIN32)
    return sixAfter == six && fifteenAfter == fifteen;
#else
    (void)sixAfter, (void)fifteenAfter;
    return true;
#endif
#elif defined(__aarch64__)
    const double eight = 8.5;
    double eightAfter = 0;
    asm volatile("ldr d8, %0" : : "m"(eight) : "v8");
    SwitchAndComeBack();
    asm volatile("str d8, %0" : "=m"(eightAfter));
    return eightAfter == eight;
#endif
}

void StackTest()
{
    volatile int mine = 0;
    const uintptr_t own = reinterpret_cast<uintptr_t>(&mine);
    const bool kept = VectorRegistersKept();
    Check(g_firstStack != 0 && g_secondStack != 0, "stacks: both guest functions ran");
    auto distant = [own](uintptr_t a) { return (a > own ? a - own : own - a) > (1u << 20); };
    Check(distant(g_firstStack) && distant(g_secondStack) &&
              (g_firstStack > g_secondStack ? g_firstStack - g_secondStack : g_secondStack - g_firstStack) > (1u << 20),
          "stacks: each guest function on a host stack of its own");
    Check(g_backOnFirst == 1, "stacks: longjmp from the second stack back to the first, its frame intact");
    Check(true, "stacks: longjmp from the first stack back to the host's own");
    Check(kept, "stacks: the caller's nonvolatile vector registers kept across the switches and longjmps");
    // The same guest stack again: the same host stack, and the whole round again
    g_firstStack = 0, g_secondStack = 0, g_backOnFirst = 0;
    const bool again = VectorRegistersKept();
    Check(again && g_backOnFirst == 1, "stacks: the same round a second time (the host stacks reused)");
}

// --- the address space
// A word written and read at guest addresses through volatile accesses: to the compiler two different addresses never hold
// the same bytes, so with plain ones it may read a mirror before the write to the other address (clang 21 at -O2 on arm64
// Linux did: the mirror read 0)
void Poke(u32 at, u32 value) { *reinterpret_cast<volatile u32*>(ps2_mem + at) = value; }
u32 Peek(u32 at) { return *reinterpret_cast<volatile const u32*>(ps2_mem + at); }

void MemoryTest()
{
    MemoryInit(16);
    const u32 word = 0xC0FFEE42;
    Poke(0x00100000, word);
    bool mirrors = true;
    for (u32 mirror : {0x20000000u, 0x30000000u, 0x80000000u, 0xA0000000u})
    {
        mirrors = mirrors && Peek(mirror + 0x00100000) == word;
    }
    Check(mirrors, "memory: a store to main memory seen at its four mirrors");
    const u32 other = 0x12345678;
    Poke(0xA1FFFFFC, other);
    Check(Peek(0x01FFFFFC) == other, "memory: main memory's last word through kseg1");
    Poke(0x82000010, word);
    Check(Peek(0x02000010) == word && g_extraRamSize == (16u << 20), "memory: the extra 16 MB at its mirrors");
    Poke(0x02FFFFFC, other);
    Check(Peek(0x32FFFFFC) == other, "memory: the extra memory's last word");
    Poke(ScratchpadBase + ScratchpadSize - 4, word);
    Check(Peek(ScratchpadBase + ScratchpadSize - 4) == word, "memory: the scratchpad");
}

// --- the children: each ends the program as a fault or an exit does
[[noreturn]] void ChildFaultGuest()
{
    MemoryInit(0);
    volatile u8 value = ps2_mem[0x10000000];
    (void)value;
    std::printf("the read went through\n");
    std::exit(0);
}

[[noreturn]] void ChildFaultOnStack()
{
    MemoryInit(0);
    ps2_switch_stack(&g_cpu, 0x01F00000, FaultOnStack);
}

const fs::path& LogFolder()
{
    static const fs::path folder = fs::temp_directory_path() / fs::path(u8"ps2 platform tést ログ");
    return folder;
}

[[noreturn]] void ChildLog()
{
    LogToFile(LogFolder().string());
    for (int n = 0; n < 200; n++)
    {
        Log("line %d of the log, written just before the program ends at once", n);
    }
    Log("the last line");
    ExitNow(3);
}

// This program run again with ARG, its output (stdout and stderr) and its exit status
std::string RunChild(const char* self, const char* arg, int& status)
{
    const fs::path out = fs::temp_directory_path() / (std::string("ps2_platform_") + arg + ".txt");
    const std::string command = std::string("\"") + self + "\" " + arg + " > \"" + out.string() + "\" 2>&1";
#if defined(_WIN32)
    // cmd.exe drops the outer quotes of a command that starts with one
    status = std::system(("\"" + command + "\"").c_str());
#else
    const int wait = std::system(command.c_str());
    status = WIFEXITED(wait) ? WEXITSTATUS(wait) : 128 + WTERMSIG(wait);
#endif
    std::ifstream in(out);
    std::stringstream text;
    text << in.rdbuf();
    return text.str();
}

void ChildTests(const char* self)
{
    int status = 0;
    std::string out = RunChild(self, "fault-guest", status);
    Check(status != 0 && out.find("the guest touched unmapped address 0x10000000") != std::string::npos,
          "faults: an unmapped guest address named, and the program ended");
    std::printf("     (its report: %s)\n", out.substr(0, out.find('\n', out.find("unmapped"))).c_str());
    out = RunChild(self, "fault-stack", status);
    Check(status != 0 && out.find("at host address") != std::string::npos,
          "faults: a host fault on a switched stack reported, and the program ended");
    std::error_code ec;
    fs::remove_all(LogFolder(), ec);
    out = RunChild(self, "log", status);
    std::ifstream log(LogFolder() / "logs" / "latest.log");
    std::stringstream text;
    text << log.rdbuf();
    Check(status == 3 && text.str().find("[ps2] the last line") != std::string::npos &&
              text.str().find("line 199 of the log") != std::string::npos,
          "log: a log file in a folder with a non-ASCII name has every line written before an immediate exit");
    Check(out.find("[ps2] the last line") != std::string::npos, "log: and stderr has them too");
    // The runtime opens its files by UTF-8 paths with fopen: on Windows the program's manifest makes UTF-8 the code page
    FILE* f = std::fopen((LogFolder() / "logs" / "latest.log").string().c_str(), "rb");
    Check(f != nullptr, "files: fopen opens a UTF-8 path with non-ASCII characters");
    if (f != nullptr)
    {
        std::fclose(f);
    }
    fs::remove_all(LogFolder(), ec);
}

// --- the rest
bool RunningOnWine()
{
#if defined(_WIN32)
    HMODULE ntdll = GetModuleHandleA("ntdll.dll");
    return ntdll != nullptr && GetProcAddress(ntdll, "wine_get_version") != nullptr;
#else
    return false;
#endif
}

void ThreadTimeTest()
{
    const Platform::ThreadHandle self = Platform::CurrentThreadHandle();
    const double before = Platform::ThreadCpuSeconds(self);
    volatile double sum = 0;
    const auto start = std::chrono::steady_clock::now();
    while (std::chrono::steady_clock::now() - start < std::chrono::milliseconds(300))
    {
        for (int n = 0; n < 10000; n++)
        {
            sum = sum + n;
        }
    }
    const double after = Platform::ThreadCpuSeconds(self);
    const std::string what = "threads: a busy 0.3 s counted (" + std::to_string(after - before) + " s)";
    if (RunningOnWine() && after == 0)
    {
        // Wine 8 on macOS gives a thread's times only through GetCurrentThread()'s pseudo-handle, and zeros through any other
        std::printf("skip %s: Wine on macOS doesn't count a thread's time through its own handle\n", what.c_str());
        return;
    }
    Check(before >= 0 && after - before > 0.1 && after - before < 2, what);
    double ended = -1;
    std::thread([&ended] {
        const Platform::ThreadHandle h = Platform::CurrentThreadHandle();
        std::thread([h, &ended] {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            ended = Platform::ThreadCpuSeconds(h);
        }).join();
    }).join();
    Check(ended >= 0, "threads: a thread's time read through its handle");
}

std::atomic<int> g_commands{0};
std::string g_command;

void CommandTest()
{
    const std::string path = (fs::temp_directory_path() / "ps2_platform_control").string();
    Check(Platform::ServeCommandLines(path,
                                      [](const std::string& line) {
                                          g_command = line;
                                          g_commands++;
                                      }),
          "control: the channel made");
#if defined(_WIN32)
    HANDLE pipe = CreateFileA("\\\\.\\pipe\\ps2_platform_control", GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    DWORD written = 0;
    const bool sent = pipe != INVALID_HANDLE_VALUE && WriteFile(pipe, "peek 100000\n", 12, &written, nullptr);
    if (pipe != INVALID_HANDLE_VALUE)
    {
        CloseHandle(pipe);
    }
#else
    const int fd = open(path.c_str(), O_WRONLY);
    const bool sent = fd >= 0 && write(fd, "peek 100000\n", 12) == 12;
    if (fd >= 0)
    {
        close(fd);
    }
#endif
    for (int n = 0; n < 100 && g_commands == 0; n++)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    Check(sent && g_commands == 1 && g_command == "peek 100000", "control: a line written to it handed over");
}

void PlacesTest()
{
    const long offset = Platform::UtcOffsetSeconds(time(nullptr));
    Check(offset > -14 * 3600 && offset < 15 * 3600 && offset % 900 == 0,
          "time: the UTC offset (" + std::to_string(offset / 60) + " minutes)");
    const std::string root = Platform::SettingsRoot();
    Check(!root.empty() && (root.back() == '/' || root.back() == '\\'), "settings: the folder's root (" + root + ")");
}
}

int main(int argc, char** argv)
{
    if (argc == 2 && std::string(argv[1]) == "fault-guest")
    {
        ChildFaultGuest();
    }
    if (argc == 2 && std::string(argv[1]) == "fault-stack")
    {
        ChildFaultOnStack();
    }
    if (argc == 2 && std::string(argv[1]) == "log")
    {
        ChildLog();
    }
    MemoryTest();
    StackTest();
    ThreadTimeTest();
    PlacesTest();
    CommandTest();
    ChildTests(argv[0]);
    std::printf(g_failures == 0 ? "all passed\n" : "%d failed\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
