#include "full_speed.h"

#include <time.h>

enum { SECOND = 1000000000 };

#ifndef _WIN32

void keep_full_speed(void) {}

int64_t thread_work(void) {
    struct timespec t;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
    return t.tv_sec * (int64_t)SECOND + t.tv_nsec;
}

void wait_for(int64_t nanoseconds) { nanosleep(&(struct timespec){nanoseconds / SECOND, (long)(nanoseconds % SECOND)}, NULL); }

#else

#include <windows.h>
#include <x86intrin.h>

// Windows may take a program for one that can wait: it then runs on the slow cores that some processors have, and its short waits become long ones. That makes
// pictures late for no reason of ours. Unknown to Windows before 10, where the call only fails.
void keep_full_speed(void) {
    enum { POWER_THROTTLING = 4, VERSION = 1, SLOW_CORES = 1, COARSE_TIMER = 4 };      // ProcessPowerThrottling and its marks, which older headers lack
    struct { ULONG version, decided, on; } how = {VERSION, SLOW_CORES | COARSE_TIMER, 0};
    if (!SetProcessInformation(GetCurrentProcess(), (PROCESS_INFORMATION_CLASS)POWER_THROTTLING, &how, sizeof how)) {
        how.decided = SLOW_CORES;                                                      // Windows 10 does not know the other one
        SetProcessInformation(GetCurrentProcess(), (PROCESS_INFORMATION_CLASS)POWER_THROTTLING, &how, sizeof how);
    }
}

// Windows' own count of a thread's time goes in steps of 15.6 ms, longer than a picture is seen. Its count of the processor's cycles is exact; how many make a
// second is measured beside the clock, from the first call on.
int64_t thread_work(void) {
    static uint64_t first_cycle;
    static LARGE_INTEGER first, a_second;
    LARGE_INTEGER now;
    ULONG64 worked;
    QueryPerformanceCounter(&now);
    uint64_t cycle = __rdtsc();
    if (!first_cycle) {
        first_cycle = cycle;
        first = now;
        QueryPerformanceFrequency(&a_second);
        return 0;
    }
    if (now.QuadPart == first.QuadPart || !QueryThreadCycleTime(GetCurrentThread(), &worked))
        return 0;
    double seconds = (double)(now.QuadPart - first.QuadPart) / (double)a_second.QuadPart;
    return (int64_t)((double)worked / (double)(cycle - first_cycle) * seconds * SECOND);
}

// Sleep() may take a millisecond or two more than asked. This timer does not, from Windows 10 on; without it Sleep has to do.
void wait_for(int64_t nanoseconds) {
    enum { HIGH_RESOLUTION = 2 };
    static _Thread_local HANDLE timer;                     // the sound's thread waits too
    static _Thread_local BOOL asked;
    if (!asked)
        timer = CreateWaitableTimerExW(NULL, NULL, HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    asked = TRUE;
    LARGE_INTEGER due = {.QuadPart = -(nanoseconds / 100)};
    if (timer && due.QuadPart && SetWaitableTimer(timer, &due, 0, NULL, NULL, FALSE))
        WaitForSingleObject(timer, INFINITE);
    else
        Sleep((DWORD)(nanoseconds / 1000000));
}

#endif
