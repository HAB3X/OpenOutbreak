// Linux's own side of platform.h (the rest is platform_posix.cpp's): the threads' CPU clocks, the settings in the XDG data
// folder (docs/linux.md)
#include "platform.h"

#include <pthread.h>

#include <cstdlib>

namespace Ps2::Platform
{
// Linux gives an ordinary user's program no deadline scheduling: SCHED_DEADLINE and the real-time policies need privileges
// (CAP_SYS_NICE, or an RLIMIT_RTPRIO a desktop doesn't give), and a real-time thread that spins would hold its core from the
// desktop's own. The frame threads keep the ordinary policy
bool ThreadOnDeadline(std::string& why)
{
    why = "Linux: the frame threads keep the ordinary scheduling (no deadline policy without privileges)";
    return false;
}

// The thread's CPU-time clock (pthread_getcpuclockid's, read while the thread runs). After the thread ends the kernel refuses
// the clock (EINVAL), and ThreadCpuSeconds says so: the log keeps the last time it read
ThreadHandle CurrentThreadHandle()
{
    clockid_t clock = 0;
    pthread_getcpuclockid(pthread_self(), &clock);
    return static_cast<ThreadHandle>(static_cast<intptr_t>(clock));
}

double ThreadCpuSeconds(ThreadHandle thread)
{
    timespec t = {};
    if (clock_gettime(static_cast<clockid_t>(static_cast<intptr_t>(thread)), &t) != 0)
    {
        return -1;
    }
    return static_cast<double>(t.tv_sec) + static_cast<double>(t.tv_nsec) / 1e9;
}

// $XDG_DATA_HOME, else ~/.local/share (the XDG base directories' default): the settings folder holds the memory cards and
// the logs too, so it is the data folder, not the configuration one
std::string SettingsRoot()
{
    const char* data = getenv("XDG_DATA_HOME");
    if (data != nullptr && data[0] == '/')
    {
        return std::string(data) + "/";
    }
    const char* home = getenv("HOME");
    return std::string(home != nullptr ? home : ".") + "/.local/share/";
}
}
