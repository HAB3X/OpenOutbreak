// What differs between the hosts the runtime runs on: macOS and Linux (platform_posix.cpp, with each one's own scheduling,
// thread times and settings folder in platform_mac.cpp and platform_linux.cpp) and Windows (platform_win32.cpp). The rest of
// the runtime is the same code on all; docs/windows.md and docs/linux.md say why each piece is done the way it is there
#pragma once

#include "ps2/recomp.h"

#include <cstddef>
#include <ctime>
#include <string>
#include <vector>

namespace Ps2::Platform
{
// --- the EE's address space (memory.cpp)
// One block of memory seen at each of its places (offsets into the guest's 4 GB): main memory at its mirrors, the scratchpad
struct MemoryBlock
{
    u32 size;
    std::vector<u32> places;
    const char* name;
};
// The guest's 4 GB of the host's address space, with the blocks mapped at their places and nothing at the rest, so a stray
// guest address faults: its base (Fatal when it can't be had)
u8* MapGuestSpace(const std::vector<MemoryBlock>& blocks);

// What the fault handler hands the runtime's report: the host address touched (null when the fault isn't a memory access),
// and the fault's name as the host calls it
using FaultReport = void (*)(const void* address, const char* kind);
// The handler for the faults that end the program (a bad memory access, a bad instruction) set up: it calls the report, then
// the program ends as the host ends it for that fault (a crash report, a debugger's stop)
void HandleFaults(FaultReport report);
// The host's call stack written to a file descriptor from inside the fault handler (nothing allocated)
void WriteCallStack(int fd);
// The host's call stack as text, a line for each frame (the recompiled functions' names in it where the host gives names)
std::vector<std::string> CallStack();

// --- host stacks for the guest's own stacks (cpu.cpp)
// SIZE bytes of stack, its lowest GUARD bytes left inaccessible so an overflow faults: its lowest address
u8* AllocateStack(size_t size, size_t guard);

// --- threads (log.cpp)
// The calling thread scheduled as one with a frame's work to do each vblank (runtime.h's ThreadOnFrameDeadline); whether the
// host gave it, with why not in WHY
bool ThreadOnDeadline(std::string& why);
// A handle to the calling thread for its CPU time, good after the thread ends; its CPU time so far in seconds
using ThreadHandle = uintptr_t;
ThreadHandle CurrentThreadHandle();
double ThreadCpuSeconds(ThreadHandle thread);

// --- the log (log.cpp)
// From now on whatever is written to stderr (the runtime's, SDL's) still goes where stderr went and is handed to SINK too;
// whether that could be set up (the reason in errno's text when not)
bool TeeStderr(void (*sink)(const char* data, size_t size));
// What was written to stderr so far has reached the sink: for a program about to end at once (macOS's and Linux's tee is synchronous;
// Windows' goes through a pipe and a thread)
void FlushStderr();
// A file for the log, opened for appending from the start (UTF-8 path): its descriptor, or -1
int OpenLogFile(const std::string& path);

// --- places and time
// The folder the runtime keeps each game's settings folder in, ending in a separator (UTF-8): ~/Library/Application Support/
// on macOS, %APPDATA%\ on Windows, $XDG_DATA_HOME/ (~/.local/share/) on Linux
std::string SettingsRoot();
// The local time's offset from UTC at NOW, in seconds east (daylight saving included)
long UtcOffsetSeconds(time_t now);

// --- --control's command channel (control.cpp)
// Lines written to the channel named PATH handed to HANDLE, one at a time, on a thread of its own, for as long as the program
// runs: a FIFO at PATH on macOS and Linux, the named pipe \\.\pipe\<PATH's file name> on Windows. Whether the channel was made
bool ServeCommandLines(const std::string& path, void (*handle)(const std::string& line));
}
