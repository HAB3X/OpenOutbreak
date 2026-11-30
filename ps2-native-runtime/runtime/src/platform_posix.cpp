// What macOS and Linux share of platform.h: mmap and shared memory for the guest's address space, signals for its faults,
// execinfo's call stacks, a FIFO for --control. The threads' scheduling and time and the settings' folder are each host's
// own (platform_mac.cpp, platform_linux.cpp)
#include "platform.h"

#include "runtime.h"

#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <execinfo.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <thread>

namespace Ps2::Platform
{
namespace
{
// A block's memory: a shared memory object, mapped at each place
void MapBlock(u8* base, const MemoryBlock& block, int index)
{
    char name[64];
    snprintf(name, sizeof(name), "/ps2ram.%d.%d", static_cast<int>(getpid()), index);
    int fd = shm_open(name, O_RDWR | O_CREAT | O_EXCL, 0600);
    if (fd < 0)
    {
        Fatal("shm_open failed (%s)", block.name);
    }
    shm_unlink(name);
    if (ftruncate(fd, block.size) != 0)
    {
        Fatal("ftruncate failed (%s)", block.name);
    }
    for (u32 place : block.places)
    {
        void* at = mmap(base + place, block.size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, fd, 0);
        if (at == MAP_FAILED)
        {
            Fatal("couldn't map %s at 0x%08x", block.name, place);
        }
    }
    close(fd);
}

FaultReport g_report = nullptr;

void FaultHandler(int sig, siginfo_t* info, void*)
{
    g_report(info->si_addr, sig == SIGBUS ? "SIGBUS" : "SIGSEGV");
    signal(sig, SIG_DFL);
    raise(sig);
}

// stderr's writes, to where stderr went and to the sink
void (*g_sink)(const char*, size_t) = nullptr;

// funopen's (macOS) and fopencookie's (glibc) write function: SIZE bytes written, all of them
long TeeWrite(const char* data, size_t size)
{
    for (const char* at = data; at < data + size;)
    {
        const ssize_t n = write(STDERR_FILENO, at, static_cast<size_t>(data + size - at));
        if (n < 0 && errno == EINTR)
        {
            continue;
        }
        if (n <= 0)
        {
            break;
        }
        at += n;
    }
    g_sink(data, size);
    return static_cast<long>(size);
}
#if defined(__APPLE__)
int TeeFunopenWrite(void*, const char* data, int size) { return static_cast<int>(TeeWrite(data, static_cast<size_t>(size))); }
#else
ssize_t TeeCookieWrite(void*, const char* data, size_t size) { return TeeWrite(data, size); }
#endif
}

u8* MapGuestSpace(const std::vector<MemoryBlock>& blocks)
{
    void* base = mmap(nullptr, 0x100000000ull, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
    if (base == MAP_FAILED)
    {
        Fatal("couldn't reserve the EE's address space");
    }
    for (size_t n = 0; n < blocks.size(); n++)
    {
        MapBlock(static_cast<u8*>(base), blocks[n], static_cast<int>(n));
    }
    return static_cast<u8*>(base);
}

void HandleFaults(FaultReport report)
{
    g_report = report;
    struct sigaction sa = {};
    sa.sa_sigaction = FaultHandler;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigaction(SIGSEGV, &sa, nullptr);
    sigaction(SIGBUS, &sa, nullptr);
}

void WriteCallStack(int fd)
{
    void* frames[48];
    int n = backtrace(frames, 48);
    backtrace_symbols_fd(frames, n, fd);
}

std::vector<std::string> CallStack()
{
    void* frames[64];
    int n = backtrace(frames, 64);
    char** names = backtrace_symbols(frames, n);
    std::vector<std::string> lines(names, names + n);
    free(names);
    return lines;
}

u8* AllocateStack(size_t size, size_t guard)
{
    void* p = mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (p == MAP_FAILED)
    {
        return nullptr;
    }
    mprotect(p, guard, PROT_NONE);
    return static_cast<u8*>(p);
}

bool TeeStderr(void (*sink)(const char* data, size_t size))
{
    g_sink = sink;
#if defined(__APPLE__)
    FILE* tee = funopen(nullptr, nullptr, TeeFunopenWrite, nullptr, nullptr);
#else
    FILE* tee = fopencookie(nullptr, "w", cookie_io_functions_t{nullptr, TeeCookieWrite, nullptr, nullptr});
#endif
    if (tee == nullptr)
    {
        return false;
    }
    setvbuf(tee, nullptr, _IONBF, 0);
    stderr = tee;
    return true;
}

// (TeeWrite wrote everything before it returned)
void FlushStderr() {}

int OpenLogFile(const std::string& path)
{
    return open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_APPEND | O_CLOEXEC, 0644);
}

long UtcOffsetSeconds(time_t now)
{
    struct tm local;
    localtime_r(&now, &local);
    return local.tm_gmtoff;
}

bool ServeCommandLines(const std::string& path, void (*handle)(const std::string& line))
{
    unlink(path.c_str());
    if (mkfifo(path.c_str(), 0600) != 0)
    {
        return false;
    }
    std::thread([path, handle] {
        for (;;)
        {
            // Opened for reading and writing, so it never sees an end of file when a writer closes
            int fd = open(path.c_str(), O_RDWR);
            if (fd < 0)
            {
                return;
            }
            std::string line;
            char c;
            while (read(fd, &c, 1) == 1)
            {
                if (c == '\n')
                {
                    handle(line);
                    line.clear();
                }
                else
                {
                    line += c;
                }
            }
            close(fd);
        }
    }).detach();
    return true;
}
}
