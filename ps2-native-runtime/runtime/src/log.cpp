#include "runtime.h"

#include "platform.h"

#include <cstdio>
#include <mutex>
#include <string>
#include <set>
#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <ctime>
#include <sys/time.h>
#include <filesystem>

namespace Ps2
{
u32 g_logMask = 0;
static std::mutex g_logLock;

// With PS2_LOG_TIME set, every line starts with the time of day (to the millisecond), so two games' logs and a server's log can be laid side by side
static void PutTime()
{
    static const bool wanted = getenv("PS2_LOG_TIME") != nullptr;
    if (!wanted)
    {
        return;
    }
    timeval now;
    gettimeofday(&now, nullptr);
    const time_t seconds = now.tv_sec;   // (MinGW has no localtime_r, and its tv_sec is a long: the portable call, under the log lock)
    const tm local = *localtime(&seconds);
    fprintf(stderr, "%02d:%02d:%02d.%03d ", local.tm_hour, local.tm_min, local.tm_sec, static_cast<int>(now.tv_usec / 1000));
}

void Log(const char* format, ...)
{
    std::lock_guard<std::mutex> lock(g_logLock);
    va_list args;
    va_start(args, format);
    PutTime();
    fputs("[ps2] ", stderr);
    vfprintf(stderr, format, args);
    fputc('\n', stderr);
    va_end(args);
}

void Fatal(const char* format, ...)
{
    {
        std::lock_guard<std::mutex> lock(g_logLock);
        va_list args;
        va_start(args, format);
        fputs("[ps2] fatal: ", stderr);
        vfprintf(stderr, format, args);
        fputc('\n', stderr);
        va_end(args);
        if (t_cpu != nullptr)
        {
            fprintf(stderr, "[ps2] ra=%08x sp=%08x a0=%08x a1=%08x a2=%08x v0=%08x v1=%08x\n", t_cpu->r[31].uw[0],
                    t_cpu->r[29].uw[0], t_cpu->r[4].uw[0], t_cpu->r[5].uw[0], t_cpu->r[6].uw[0], t_cpu->r[2].uw[0],
                    t_cpu->r[3].uw[0]);
        }
    }
    Backtrace();
    ExitNow(1);
}

void ExitNow(int code)
{
    fflush(stderr);
    Platform::FlushStderr();
    _exit(code);
}

// The host's call stack: recompiled functions are named by their guest addresses, so this is the guest's call stack too
void Backtrace()
{
    std::string line;
    for (const std::string& frame : Platform::CallStack())
    {
        const size_t f = frame.find("f_");
        if (f != std::string::npos && frame.size() - f >= 10)
        {
            line += frame.substr(f, 10) + " ";
        }
    }
    fprintf(stderr, "[ps2] guest stack: %s\n", line.c_str());
}

namespace
{
int g_logFile = -1;
std::atomic<size_t> g_logFileBytes{0};

void WriteAll(int fd, const char* data, size_t size)
{
    while (size > 0)
    {
        const ssize_t n = write(fd, data, size);
        if (n < 0 && errno == EINTR)
        {
            continue;
        }
        if (n <= 0)
        {
            return;
        }
        data += n;
        size -= static_cast<size_t>(n);
    }
}

// stderr's writes to the log file (besides where stderr went: Platform::TeeStderr), written as they come so a crash loses none
void LogSink(const char* data, size_t size)
{
    if (g_logFile >= 0)
    {
        const size_t before = g_logFileBytes.fetch_add(size);
        if (before + size <= LogFileLimit)
        {
            WriteAll(g_logFile, data, size);
        }
        else if (before <= LogFileLimit)
        {
            static const char full[] = "\n[ps2] the log file stops here: it's at its size limit (the rest went to stderr only)\n";
            WriteAll(g_logFile, full, sizeof(full) - 1);
        }
    }
}
}

void LogToFile(const std::string& settingsDir)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path dir = fs::path(settingsDir) / "logs";
    fs::create_directories(dir, ec);
    if (fs::exists(dir / "latest.log", ec))
    {
        fs::rename(dir / "latest.log", dir / "previous.log", ec);
    }
    const std::string path = (dir / "latest.log").string();
    const int fd = Platform::OpenLogFile(path);
    if (fd < 0)
    {
        Log("the log file %s can't be written: %s", path.c_str(), strerror(errno));
        return;
    }
    {
        std::lock_guard<std::mutex> lock(g_logLock);
        g_logFile = fd;
        if (!Platform::TeeStderr(LogSink))
        {
            g_logFile = -1;
            close(fd);
            fprintf(stderr, "[ps2] the log file can't be set up: %s\n", strerror(errno));
            return;
        }
    }
    const time_t now = time(nullptr);
    char when[64];
    strftime(when, sizeof(when), "%Y-%m-%d %H:%M:%S", localtime(&now));
    Log("log started %s (%s)", when, path.c_str());
}

int LogFileDescriptor() { return g_logFile; }

bool Once(const std::string& key)
{
    static std::set<std::string> seen;
    std::lock_guard<std::mutex> lock(g_logLock);
    return seen.insert(key).second;
}

namespace
{
struct CountedThread
{
    ThreadRole role;
    // The thread's own handle for its CPU time: it stays this thread's after it ends, when its time stops at the last read
    Platform::ThreadHandle handle;
    double seconds;
};
std::mutex g_countedLock;
std::vector<CountedThread> g_counted;
}

void ThreadOnFrameDeadline()
{
    ThreadOnPerformanceCores();
    static const bool wanted = [] {
        const char* setting = getenv("PS2_REALTIME");
        return setting == nullptr || std::strcmp(setting, "0") != 0;
    }();
    if (!wanted)
    {
        return;
    }
    std::string why;
    if (!Platform::ThreadOnDeadline(why) && Once("realtime"))
    {
        // (Logged and gone on with: the thread keeps its ordinary scheduling)
        Log("threads: %s", why.c_str());
    }
}

void ThreadCounted(ThreadRole role)
{
    static thread_local bool counted = false;
    if (counted)
    {
        return;
    }
    counted = true;
    std::lock_guard<std::mutex> lock(g_countedLock);
    g_counted.push_back({role, Platform::CurrentThreadHandle(), 0.0});
}

double ThreadsCpuSeconds(ThreadRole role)
{
    std::lock_guard<std::mutex> lock(g_countedLock);
    double total = 0;
    for (CountedThread& t : g_counted)
    {
        if (t.role != role)
        {
            continue;
        }
        const double seconds = Platform::ThreadCpuSeconds(t.handle);
        if (seconds >= 0)
        {
            t.seconds = seconds;
        }
        total += t.seconds;
    }
    return total;
}
}

#ifdef PS2_TRACE_ENTER
// The function entry counts of a PS2_TRACE_ENTER build: one counter for each word of the guest's 32 MB
static uint32_t g_enterCounts[1u << 23];

uint32_t ps2_watch_low = 0xFFFFFFFFu, ps2_watch_size = 0;
static int g_watchCount = 0;
// $PS2_TRACE_WATCH_SKIP=N: the first N stores are not logged (a start-up clearing the range would use up the 40);
// $PS2_TRACE_WATCH_MAX=N: log N stores (40)
static int g_watchSkip = -1, g_watchMax = 40;
// The last function entries (a store's own function is among them: the shadow stack the backtrace uses is not kept)
static uint32_t g_recentEntries[16];
static unsigned g_recentAt = 0;

void ps2_trace_store(uint32_t address, uint64_t value, int bytes)
{
    if (g_watchSkip < 0)
    {
        const char* skip = getenv("PS2_TRACE_WATCH_SKIP");
        g_watchSkip = skip ? atoi(skip) : 0;
        if (const char* max = getenv("PS2_TRACE_WATCH_MAX"))
        {
            g_watchMax = atoi(max);
        }
    }
    if (g_watchSkip > 0)
    {
        g_watchSkip--;
        return;
    }
    if (g_watchCount++ < g_watchMax)
    {
        Ps2::Log("store %d bytes to %08x = %llx; recent entries (newest first): %x %x %x %x %x %x", bytes, address,
                 static_cast<unsigned long long>(value), g_recentEntries[(g_recentAt - 1) & 15], g_recentEntries[(g_recentAt - 2) & 15],
                 g_recentEntries[(g_recentAt - 3) & 15], g_recentEntries[(g_recentAt - 4) & 15],
                 g_recentEntries[(g_recentAt - 5) & 15], g_recentEntries[(g_recentAt - 6) & 15]);
        Ps2::Backtrace();
    }
}

// --control's watch: stores into [low, low + size) logged from now on, the count of logged ones started again
void Ps2::TraceWatch(uint32_t low, uint32_t size)
{
    ps2_watch_low = low;
    ps2_watch_size = size;
    g_watchCount = 0;
    g_watchSkip = 0;
}

static void InitWatch()
{
    const char* r = getenv("PS2_TRACE_WATCH");
    if (r == nullptr)
    {
        return;
    }
    char* end;
    ps2_watch_low = static_cast<uint32_t>(strtoul(r, &end, 16));
    ps2_watch_size = *end == ':' ? static_cast<uint32_t>(strtoul(end + 1, nullptr, 16)) : 4;
}

// $PS2_TRACE_ARGS: comma separated hex addresses whose first entries (to 40) print their argument registers and RA
static uint32_t g_traceArgs[16];
static int g_traceArgCount = -1;

void ps2_trace_enter(uint32_t address)
{
    g_recentEntries[g_recentAt++ & 15] = address;
    if (g_traceArgCount < 0)
    {
        g_traceArgCount = 0;
        InitWatch();
        const char* list = getenv("PS2_TRACE_ARGS");
        while (list != nullptr && *list != 0 && g_traceArgCount < 16)
        {
            char* end;
            g_traceArgs[g_traceArgCount++] = static_cast<uint32_t>(strtoul(list, &end, 16));
            list = *end == ',' ? end + 1 : end;
        }
    }
    // $PS2_TRACE_LOG=LOW-HIGH (hex): every entry of a function inside the range is logged with a0 and ra (a script handler's record pointer)
    static uint32_t logLow = 1, logHigh = 0;
    static int logInit = 0;
    if (!logInit)
    {
        logInit = 1;
        const char* r = getenv("PS2_TRACE_LOG");
        if (r != nullptr)
        {
            char* end;
            logLow = static_cast<uint32_t>(strtoul(r, &end, 16));
            logHigh = *end == '-' ? static_cast<uint32_t>(strtoul(end + 1, nullptr, 16)) : 0;
        }
    }
    if (logLow <= address && address < logHigh && Ps2::t_cpu != nullptr)
    {
        Ps2::Log("enter %08x a0=%08x ra=%08x", address, Ps2::t_cpu->r[4].uw[0], Ps2::t_cpu->r[31].uw[0]);
    }
    // $PS2_TRACE_DUMP=ADDR:PATH: main memory written to PATH the first time the function ADDR is entered
    static uint32_t dumpAt = 0;
    static std::string dumpPath;
    static int dumpInit = 0;
    if (!dumpInit)
    {
        dumpInit = 1;
        if (const char* r = getenv("PS2_TRACE_DUMP"))
        {
            char* end;
            dumpAt = static_cast<uint32_t>(strtoul(r, &end, 16));
            dumpPath = *end == ':' ? end + 1 : "";
        }
    }
    if (dumpAt != 0 && address == dumpAt)
    {
        dumpAt = 0;
        if (FILE* f = fopen(dumpPath.c_str(), "wb"))
        {
            fwrite(Ps2::Ram(), 1, 32u << 20, f);
            fclose(f);
            Ps2::Log("memory written to %s on entering %08x", dumpPath.c_str(), address);
        }
    }
    // $PS2_TRACE_FIND=LOW-HIGH (hex): the first 80 entries with an argument register inside the range
    static uint32_t findLow = 1, findHigh = 0;
    static int findInit = 0, findCount = 0;
    if (!findInit)
    {
        findInit = 1;
        const char* r = getenv("PS2_TRACE_FIND");
        if (r != nullptr)
        {
            char* end;
            findLow = static_cast<uint32_t>(strtoul(r, &end, 16));
            findHigh = *end == '-' ? static_cast<uint32_t>(strtoul(end + 1, nullptr, 16)) : 0;
        }
    }
    if (findLow <= findHigh && findCount < 80 && Ps2::t_cpu != nullptr)
    {
        const Ps2Cpu* c = Ps2::t_cpu;
        for (int reg = 4; reg < 8; reg++)
        {
            uint32_t v = c->r[reg].uw[0];
            if (v >= findLow && v < findHigh)
            {
                findCount++;
                Ps2::Log("find %08x a%d=%08x (a0=%08x a1=%08x a2=%08x a3=%08x) ra=%08x", address, reg - 4, v, c->r[4].uw[0],
                         c->r[5].uw[0], c->r[6].uw[0], c->r[7].uw[0], c->r[31].uw[0]);
                break;
            }
        }
    }
    for (int i = 0; i < g_traceArgCount; i++)
    {
        if (g_traceArgs[i] == address && (g_enterCounts[(address & 0x1FFFFFFF) >> 2] < 40 || g_enterCounts[(address & 0x1FFFFFFF) >> 2] % 100 == 0) && Ps2::t_cpu != nullptr)
        {
            const Ps2Cpu* c = Ps2::t_cpu;
            Ps2::Log("enter %08x #%u a0=%08x a1=%08x a2=%08x a3=%08x ra=%08x", address,
                     g_enterCounts[(address & 0x1FFFFFFF) >> 2], c->r[4].uw[0], c->r[5].uw[0], c->r[6].uw[0], c->r[7].uw[0],
                     c->r[31].uw[0]);
        }
    }
    uint32_t& n = g_enterCounts[(address & 0x1FFFFFFF) >> 2];
    if (n != 0xFFFFFFFFu)
    {
        n++;
    }
}

namespace Ps2
{
void TraceEnterDump(const char* file)
{
    const char* path = file != nullptr ? file : getenv("PS2_TRACE_FILE");
    if (path == nullptr)
    {
        return;
    }
    FILE* f = fopen(path, "w");
    if (f == nullptr)
    {
        Log("PS2_TRACE_FILE %s: cannot write", path);
        return;
    }
    for (uint32_t i = 0; i < (1u << 23); i++)
    {
        if (g_enterCounts[i] != 0)
        {
            fprintf(f, "%08x %u\n", i << 2, g_enterCounts[i]);
        }
    }
    fclose(f);
}
}
#endif
