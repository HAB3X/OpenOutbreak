// macOS's side of platform.h: mmap and shared memory for the guest's address space, signals for its faults, Mach for the
// threads' time and scheduling
#include "platform.h"

#include "runtime.h"

#include <csignal>
#include <execinfo.h>
#include <fcntl.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <mach/thread_policy.h>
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

int TeeWrite(void*, const char* data, int size)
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
    g_sink(data, static_cast<size_t>(size));
    return size;
}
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

bool ThreadOnDeadline(std::string& why)
{
    // A vblank's period; half of it the work, done within the period, and the thread preemptible
    mach_timebase_info_data_t timebase;
    mach_timebase_info(&timebase);
    const double period = 1e9 / 59.94 * timebase.denom / timebase.numer;
    thread_time_constraint_policy_data_t policy;
    policy.period = static_cast<uint32_t>(period);
    policy.computation = static_cast<uint32_t>(period / 2);
    policy.constraint = static_cast<uint32_t>(period);
    policy.preemptible = TRUE;
    mach_port_t self = mach_thread_self();
    kern_return_t result = thread_policy_set(self, THREAD_TIME_CONSTRAINT_POLICY, reinterpret_cast<thread_policy_t>(&policy),
                                             THREAD_TIME_CONSTRAINT_POLICY_COUNT);
    mach_port_deallocate(mach_task_self(), self);
    if (result != KERN_SUCCESS)
    {
        why = "the time constraint policy wasn't given (" + std::to_string(result) + "): the interactive class only";
        return false;
    }
    return true;
}

// A send right of our own (mach_thread_self's): the name stays this thread's after it ends
ThreadHandle CurrentThreadHandle() { return mach_thread_self(); }

double ThreadCpuSeconds(ThreadHandle thread)
{
    thread_basic_info_data_t info;
    mach_msg_type_number_t count = THREAD_BASIC_INFO_COUNT;
    if (thread_info(static_cast<mach_port_t>(thread), THREAD_BASIC_INFO, reinterpret_cast<thread_info_t>(&info), &count) !=
        KERN_SUCCESS)
    {
        return -1;
    }
    return info.user_time.seconds + info.system_time.seconds +
           (info.user_time.microseconds + info.system_time.microseconds) / 1e6;
}

bool TeeStderr(void (*sink)(const char* data, size_t size))
{
    g_sink = sink;
    FILE* tee = funopen(nullptr, nullptr, TeeWrite, nullptr, nullptr);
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

std::string SettingsRoot()
{
    const char* home = getenv("HOME");
    return std::string(home != nullptr ? home : ".") + "/Library/Application Support/";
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
