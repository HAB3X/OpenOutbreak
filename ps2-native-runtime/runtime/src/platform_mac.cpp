// macOS's own side of platform.h (the rest is platform_posix.cpp's): Mach for the threads' time and scheduling, the settings
// in ~/Library/Application Support
#include "platform.h"

#include <mach/mach.h>
#include <mach/mach_time.h>
#include <mach/thread_policy.h>

#include <cstdlib>

namespace Ps2::Platform
{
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

std::string SettingsRoot()
{
    const char* home = getenv("HOME");
    return std::string(home != nullptr ? home : ".") + "/Library/Application Support/";
}
}
