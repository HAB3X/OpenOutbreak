// Windows' side of platform.h: sections mapped into placeholders for the guest's address space, a vectored exception handler
// for its faults, MMCSS for the threads' scheduling. docs/windows.md says why each is done this way
#include "platform.h"

#include "runtime.h"

#include <windows.h>

#include <avrt.h>
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <thread>

namespace Ps2::Platform
{
namespace
{
constexpr u64 GuestSpace = 0x100000000ull;
// Views and reservations start and end on the allocation granularity
constexpr u64 Granularity = 0x10000;

u64 RoundUp(u64 value) { return (value + Granularity - 1) & ~(Granularity - 1); }

std::wstring Wide(const std::string& utf8)
{
    std::wstring out(static_cast<size_t>(MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, nullptr, 0)), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, out.data(), static_cast<int>(out.size()));
    out.pop_back();
    return out;
}

std::string Utf8(const wchar_t* wide)
{
    std::string out(static_cast<size_t>(WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr)), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide, -1, out.data(), static_cast<int>(out.size()), nullptr, nullptr);
    out.pop_back();
    return out;
}

// --- the guest's address space
// A block's view at one of its places (the size rounded up to the granularity: the scratchpad's 16 KB takes 64 KB here)
struct View
{
    u64 at;
    u64 size;
    HANDLE section;
    const char* name;
};

std::vector<View> Layout(const std::vector<MemoryBlock>& blocks)
{
    std::vector<View> views;
    for (const MemoryBlock& block : blocks)
    {
        const u64 size = RoundUp(block.size);
        HANDLE section = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, static_cast<DWORD>(size >> 32),
                                            static_cast<DWORD>(size), nullptr);
        if (section == nullptr)
        {
            Fatal("no memory for %s (CreateFileMapping: error %lu)", block.name, GetLastError());
        }
        for (u32 place : block.places)
        {
            if (place % Granularity != 0)
            {
                Fatal("%s at 0x%08x: not on Windows' 64 KB allocation granularity", block.name, place);
            }
            views.push_back({place, size, section, block.name});
        }
    }
    std::sort(views.begin(), views.end(), [](const View& a, const View& b) { return a.at < b.at; });
    for (size_t n = 1; n < views.size(); n++)
    {
        if (views[n - 1].at + views[n - 1].size > views[n].at)
        {
            Fatal("%s at 0x%08llx overlaps %s", views[n].name, static_cast<unsigned long long>(views[n].at),
                  views[n - 1].name);
        }
    }
    return views;
}

// Windows 10 1803's placeholders: the 4 GB reserved as one placeholder, split at the views' edges, and each view mapped in
// place of its piece, so no other thread's allocation can take the address space between the steps. VirtualAlloc2 and
// MapViewOfFile3 are looked up, so a Windows (or Wine) without them takes MapReleased's way
using VirtualAlloc2Function = PVOID(WINAPI*)(HANDLE, PVOID, SIZE_T, ULONG, ULONG, MEM_EXTENDED_PARAMETER*, ULONG);
using MapViewOfFile3Function = PVOID(WINAPI*)(HANDLE, HANDLE, PVOID, ULONG64, SIZE_T, ULONG, ULONG, MEM_EXTENDED_PARAMETER*,
                                              ULONG);

u8* MapIntoPlaceholders(const std::vector<View>& views, std::string& why)
{
    HMODULE kernelbase = GetModuleHandleW(L"kernelbase.dll");
    auto virtualAlloc2 = reinterpret_cast<VirtualAlloc2Function>(
        reinterpret_cast<void*>(kernelbase ? GetProcAddress(kernelbase, "VirtualAlloc2") : nullptr));
    auto mapViewOfFile3 = reinterpret_cast<MapViewOfFile3Function>(
        reinterpret_cast<void*>(kernelbase ? GetProcAddress(kernelbase, "MapViewOfFile3") : nullptr));
    if (virtualAlloc2 == nullptr || mapViewOfFile3 == nullptr)
    {
        why = "no VirtualAlloc2 or MapViewOfFile3";
        return nullptr;
    }
    HANDLE process = GetCurrentProcess();
    auto* base = static_cast<u8*>(
        virtualAlloc2(process, nullptr, GuestSpace, MEM_RESERVE | MEM_RESERVE_PLACEHOLDER, PAGE_NOACCESS, nullptr, 0));
    if (base == nullptr)
    {
        why = "VirtualAlloc2 (a placeholder): error " + std::to_string(GetLastError());
        return nullptr;
    }
    // The placeholder left is [rest, 4 GB): each split takes a piece off its front
    u64 rest = 0;
    auto split = [&](u64 end) {
        if (end > rest && end < GuestSpace && !VirtualFree(base + rest, end - rest, MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER))
        {
            return false;
        }
        rest = end;
        return true;
    };
    for (const View& view : views)
    {
        if (!split(view.at) || !split(view.at + view.size))
        {
            why = "a placeholder's split at " + std::to_string(rest) + ": error " + std::to_string(GetLastError());
            return nullptr; // (the address space reserved so far is left as it is: only addresses, not memory)
        }
        if (mapViewOfFile3(view.section, process, base + view.at, 0, view.size, MEM_REPLACE_PLACEHOLDER, PAGE_READWRITE,
                           nullptr, 0) == nullptr)
        {
            why = std::string(view.name) + "'s view (MapViewOfFile3): error " + std::to_string(GetLastError());
            return nullptr;
        }
    }
    return base;
}

// The older way: 4 GB found free, let go, and the views mapped and the gaps between them reserved at their addresses. Another
// thread can take some of the space between the release and the mapping, so the whole is tried again a few times
u8* MapReleased(const std::vector<View>& views)
{
    for (int attempt = 0; attempt < 16; attempt++)
    {
        auto* base = static_cast<u8*>(VirtualAlloc(nullptr, GuestSpace, MEM_RESERVE, PAGE_NOACCESS));
        if (base == nullptr)
        {
            Fatal("couldn't reserve the EE's address space (error %lu)", GetLastError());
        }
        VirtualFree(base, 0, MEM_RELEASE);
        std::vector<void*> mapped, reserved;
        bool whole = true;
        u64 at = 0;
        auto reserve = [&](u64 end) {
            if (end > at)
            {
                void* gap = VirtualAlloc(base + at, end - at, MEM_RESERVE, PAGE_NOACCESS);
                whole = whole && gap != nullptr;
                reserved.push_back(gap);
            }
        };
        for (const View& view : views)
        {
            reserve(view.at);
            void* v = MapViewOfFileEx(view.section, FILE_MAP_WRITE, 0, 0, view.size, base + view.at);
            whole = whole && v != nullptr;
            mapped.push_back(v);
            at = view.at + view.size;
        }
        reserve(GuestSpace);
        if (whole)
        {
            return base;
        }
        for (void* v : mapped)
        {
            if (v != nullptr)
            {
                UnmapViewOfFile(v);
            }
        }
        for (void* r : reserved)
        {
            if (r != nullptr)
            {
                VirtualFree(r, 0, MEM_RELEASE);
            }
        }
    }
    Fatal("couldn't map the EE's address space: other allocations took its addresses each time");
}

// --- faults
FaultReport g_report = nullptr;

const char* FatalExceptionName(DWORD code)
{
    switch (code)
    {
    case EXCEPTION_ACCESS_VIOLATION:
        return "access violation";
    case EXCEPTION_IN_PAGE_ERROR:
        return "in-page error";
    case EXCEPTION_ILLEGAL_INSTRUCTION:
        return "illegal instruction";
    case EXCEPTION_PRIV_INSTRUCTION:
        return "privileged instruction";
    case EXCEPTION_STACK_OVERFLOW:
        return "stack overflow";
    case EXCEPTION_INT_DIVIDE_BY_ZERO:
        return "integer division by zero";
    case EXCEPTION_DATATYPE_MISALIGNMENT:
        return "misaligned access";
    default:
        return nullptr;
    }
}

// An address as its module's file name and the offset into it (for addr2line), written into OUT
void Locate(const void* address, char* out, size_t size)
{
    HMODULE module = nullptr;
    char path[MAX_PATH] = "?";
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           static_cast<const char*>(address), &module))
    {
        GetModuleFileNameA(module, path, sizeof(path));
    }
    const char* name = path;
    for (const char* c = path; *c != 0; c++)
    {
        if (*c == '\\' || *c == '/')
        {
            name = c + 1;
        }
    }
    snprintf(out, size, "%s+0x%llx", name,
             static_cast<unsigned long long>(static_cast<const u8*>(address) - reinterpret_cast<const u8*>(module)));
}

void Report(EXCEPTION_POINTERS* e, const char* name)
{
    const EXCEPTION_RECORD& r = *e->ExceptionRecord;
    const bool access = r.ExceptionCode == EXCEPTION_ACCESS_VIOLATION || r.ExceptionCode == EXCEPTION_IN_PAGE_ERROR;
    g_report(access ? reinterpret_cast<const void*>(r.ExceptionInformation[1]) : nullptr, name);
    char where[MAX_PATH + 32];
    Locate(r.ExceptionAddress, where, sizeof(where));
    fprintf(stderr, "[ps2] the instruction at %s\n", where);
    fflush(stderr);
    FlushStderr();
}

bool OnThreadStack(u64 sp)
{
    ULONG_PTR low = 0, high = 0;
    GetCurrentThreadStackLimits(&low, &high);
    return sp >= low && sp < high;
}

// First, before any handler of the program's: a fault in the guest's address space, or on one of the guest's switched stacks
// (AllocateStack's), where Windows' own search for a handler can't walk the frames and would end the program unreported, is
// reported and ends the program. Any other is left to whoever handles it, and the unhandled filter reports it if no one does
LONG CALLBACK FirstChance(EXCEPTION_POINTERS* e)
{
    const EXCEPTION_RECORD& r = *e->ExceptionRecord;
    const char* name = FatalExceptionName(r.ExceptionCode);
    if (name == nullptr)
    {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    const bool access = r.ExceptionCode == EXCEPTION_ACCESS_VIOLATION || r.ExceptionCode == EXCEPTION_IN_PAGE_ERROR;
    const u8* at = access ? reinterpret_cast<const u8*>(r.ExceptionInformation[1]) : nullptr;
    const bool guest = at != nullptr && ps2_mem != nullptr && at >= ps2_mem && at < ps2_mem + GuestSpace;
    if (!guest && OnThreadStack(e->ContextRecord->Rsp))
    {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    Report(e, name);
    TerminateProcess(GetCurrentProcess(), r.ExceptionCode);
    return EXCEPTION_CONTINUE_SEARCH;
}

LONG WINAPI Unhandled(EXCEPTION_POINTERS* e)
{
    const char* name = FatalExceptionName(e->ExceptionRecord->ExceptionCode);
    char other[48];
    if (name == nullptr)
    {
        snprintf(other, sizeof(other), "exception 0x%08lx", e->ExceptionRecord->ExceptionCode);
        name = other;
    }
    Report(e, name);
    return EXCEPTION_CONTINUE_SEARCH;
}

// --- stderr's tee: fd 2 is a pipe's writing end; a thread reads it and writes to where stderr went and to the sink
void (*g_sink)(const char*, size_t) = nullptr;
int g_original = -1;
HANDLE g_pipeRead = nullptr;
std::atomic<int> g_teeBusy{0};
}

u8* MapGuestSpace(const std::vector<MemoryBlock>& blocks)
{
    const std::vector<View> views = Layout(blocks);
    std::string why;
    if (getenv("PS2_WIN32_NO_PLACEHOLDERS") == nullptr)
    {
        if (u8* base = MapIntoPlaceholders(views, why))
        {
            return base;
        }
    }
    else
    {
        why = "PS2_WIN32_NO_PLACEHOLDERS";
    }
    Log("memory: no placeholders (%s): the address space mapped the older way", why.c_str());
    return MapReleased(views);
}

void HandleFaults(FaultReport report)
{
    g_report = report;
    AddVectoredExceptionHandler(1, FirstChance);
    SetUnhandledExceptionFilter(Unhandled);
}

void WriteCallStack(int fd)
{
    void* frames[48];
    const USHORT n = CaptureStackBackTrace(0, 48, frames, nullptr);
    for (USHORT i = 0; i < n; i++)
    {
        char line[MAX_PATH + 48];
        Locate(frames[i], line, sizeof(line) - 1);
        const size_t length = strlen(line);
        line[length] = '\n';
        _write(fd, line, static_cast<unsigned>(length + 1));
    }
}

std::vector<std::string> CallStack()
{
    void* frames[64];
    const USHORT n = CaptureStackBackTrace(0, 64, frames, nullptr);
    std::vector<std::string> lines;
    for (USHORT i = 0; i < n; i++)
    {
        char line[MAX_PATH + 48];
        Locate(frames[i], line, sizeof(line));
        lines.push_back(line);
    }
    return lines;
}

u8* AllocateStack(size_t size, size_t guard)
{
    void* p = VirtualAlloc(nullptr, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (p == nullptr)
    {
        return nullptr;
    }
    DWORD old;
    VirtualProtect(p, guard, PAGE_NOACCESS, &old);
    return static_cast<u8*>(p);
}

// The Multimedia Class Scheduler's "Games" task: Windows' scheduling for threads with work due each frame
bool ThreadOnDeadline(std::string& why)
{
    DWORD task = 0;
    if (AvSetMmThreadCharacteristicsW(L"Games", &task) == nullptr)
    {
        why = "the Multimedia Class Scheduler's Games task wasn't given (error " + std::to_string(GetLastError()) + ")";
        return false;
    }
    return true;
}

// A handle of our own to the thread: it stays this thread's after the thread ends
ThreadHandle CurrentThreadHandle()
{
    HANDLE copy = nullptr;
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &copy, THREAD_QUERY_LIMITED_INFORMATION, FALSE,
                    0);
    return reinterpret_cast<ThreadHandle>(copy);
}

double ThreadCpuSeconds(ThreadHandle thread)
{
    FILETIME created, ended, kernel, user;
    if (!GetThreadTimes(reinterpret_cast<HANDLE>(thread), &created, &ended, &kernel, &user))
    {
        return -1;
    }
    auto ticks = [](const FILETIME& f) { return (static_cast<u64>(f.dwHighDateTime) << 32) | f.dwLowDateTime; };
    return static_cast<double>(ticks(kernel) + ticks(user)) * 1e-7;
}

bool TeeStderr(void (*sink)(const char* data, size_t size))
{
    int ends[2];
    if (_pipe(ends, 1 << 16, _O_BINARY | _O_NOINHERIT) != 0)
    {
        return false;
    }
    fflush(stderr);
    // A program without a console has no stderr to keep: only the sink gets the writes
    g_original = _fileno(stderr) >= 0 ? _dup(_fileno(stderr)) : -1;
    if (_fileno(stderr) < 0 && freopen("NUL", "w", stderr) == nullptr)
    {
        return false;
    }
    if (_dup2(ends[1], _fileno(stderr)) != 0)
    {
        return false;
    }
    _close(ends[1]);
    setvbuf(stderr, nullptr, _IONBF, 0);
    g_sink = sink;
    g_pipeRead = reinterpret_cast<HANDLE>(_get_osfhandle(ends[0]));
    std::thread([reader = ends[0]] {
        char buffer[4096];
        for (;;)
        {
            const int n = _read(reader, buffer, sizeof(buffer));
            if (n <= 0)
            {
                return;
            }
            g_teeBusy++;
            if (g_original >= 0)
            {
                _write(g_original, buffer, static_cast<unsigned>(n));
            }
            g_sink(buffer, static_cast<size_t>(n));
            g_teeBusy--;
        }
    }).detach();
    return true;
}

void FlushStderr()
{
    if (g_pipeRead == nullptr)
    {
        return;
    }
    // Until the pipe is empty and the reader has written what it took, for a second at most
    for (int wait = 0; wait < 1000; wait++)
    {
        DWORD waiting = 0;
        if (!PeekNamedPipe(g_pipeRead, nullptr, 0, nullptr, &waiting, nullptr) || (waiting == 0 && g_teeBusy == 0))
        {
            return;
        }
        Sleep(1);
    }
}

int OpenLogFile(const std::string& path)
{
    return _wopen(Wide(path).c_str(), _O_WRONLY | _O_CREAT | _O_TRUNC | _O_APPEND | _O_BINARY | _O_NOINHERIT,
                  _S_IREAD | _S_IWRITE);
}

std::string SettingsRoot()
{
    const wchar_t* appData = _wgetenv(L"APPDATA");
    return appData != nullptr ? Utf8(appData) + "\\" : std::string(".\\");
}

long UtcOffsetSeconds(time_t now)
{
    struct tm local;
    localtime_s(&local, &now);
    // The local time read as UTC, less the time: the offset
    return static_cast<long>(_mkgmtime(&local) - now);
}

bool ServeCommandLines(const std::string& path, void (*handle)(const std::string& line))
{
    const size_t slash = path.find_last_of("/\\");
    const std::wstring name = L"\\\\.\\pipe\\" + Wide(slash == std::string::npos ? path : path.substr(slash + 1));
    auto open = [name] {
        return CreateNamedPipeW(name.c_str(), PIPE_ACCESS_INBOUND, PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT, 1, 0, 4096, 0,
                                nullptr);
    };
    HANDLE first = open();
    if (first == INVALID_HANDLE_VALUE)
    {
        return false;
    }
    Log("--control: the named pipe %s", Utf8(name.c_str()).c_str());
    std::thread([first, open, handle] {
        // A writer at a time; the line goes on across writers, as a FIFO's would
        std::string line;
        for (HANDLE pipe = first; pipe != INVALID_HANDLE_VALUE; pipe = open())
        {
            // (A writer that came before this wait is connected already, and may have written and gone: its lines are read)
            if (ConnectNamedPipe(pipe, nullptr) || GetLastError() == ERROR_PIPE_CONNECTED || GetLastError() == ERROR_NO_DATA)
            {
                char buffer[512];
                DWORD n = 0;
                while (ReadFile(pipe, buffer, sizeof(buffer), &n, nullptr) && n > 0)
                {
                    for (DWORD i = 0; i < n; i++)
                    {
                        if (buffer[i] == '\n')
                        {
                            handle(line);
                            line.clear();
                        }
                        else if (buffer[i] != '\r')
                        {
                            line += buffer[i];
                        }
                    }
                }
                DisconnectNamedPipe(pipe);
            }
            CloseHandle(pipe);
        }
    }).detach();
    return true;
}
}
