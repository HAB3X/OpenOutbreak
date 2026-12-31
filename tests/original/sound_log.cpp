// Writes down what the original game asks of its two sound libraries: every list of requests to Capcom's driver, and every call that
// starts, stops or changes a stream. tools/original.py has the translator call log_X in place of X. Off unless SOUND_LOG names a file.
#include "ps2/iop.h"
#include "ps2/sound.h"

#include <cstdio>
#include <cstdlib>

namespace {
using namespace Ps2;

int step = 0, milliseconds = 0;
bool inside = false;         // the library's functions call each other; only the game's own calls count

FILE* log_file()
{
    static const char* path = std::getenv("SOUND_LOG");
    static FILE* file = path ? std::fopen(path, "w") : nullptr;
    static bool ready = file && std::setvbuf(file, nullptr, _IOLBF, 0) == 0;     // the runtime ends without closing files
    return ready ? file : nullptr;
}

// Capcom's driver, as the old port stands in for it, with a note of each request on the way in
void register_logged(u32 number, const char* name, RpcServer server)
{
    if (number == 0) {
        server = [server](RpcCall& call) {
            if (FILE* file = log_file()) {
                std::fprintf(file, "%d %d driver ", step, milliseconds);
                for (u32 i = 0; i < call.inSize; i++)
                    std::fprintf(file, "%02x", call.in[i]);
                std::fputc('\n', file);
            }
            server(call);
        };
    }
    IopRegisterServer(number, name, server);
}
}

// Before the game starts, so that the milliseconds are those of the sound file.
void sound_log_start()
{
    if (log_file())
        Ps2::SoundAddTimer(48, [] { milliseconds++; });
}

#define IopRegisterServer register_logged
#include "tsnd.cpp"
#undef IopRegisterServer

#define LOGGED(name, arguments)                                                                                                  \
    extern "C" void original_##name(Ps2Cpu* c);                                                                                  \
    extern "C" void log_##name(Ps2Cpu* c)                                                                                        \
    {                                                                                                                            \
        FILE* file = inside ? nullptr : log_file();                                                                              \
        if (file) {                                                                                                              \
            std::fprintf(file, "%d %d %s", step, milliseconds, #name);                                                           \
            for (int i = 0; i < arguments; i++)                                                                                  \
                std::fprintf(file, " %d", static_cast<int>(c->r[4 + i].uw[0]));                                                  \
            std::fputc('\n', file);                                                                                              \
        }                                                                                                                        \
        bool outer = inside;                                                                                                     \
        inside = true;                                                                                                           \
        original_##name(c);                                                                                                      \
        inside = outer;                                                                                                          \
    }
// original_NAME is the game's own function; tools/original.py has the same list.
LOGGED(ADXT_EntryAfs, 3)
LOGGED(ADXT_StartSeamless, 1)
LOGGED(ADXT_StartAfs, 3)
LOGGED(ADXT_Stop, 1)
LOGGED(ADXT_Pause, 2)
LOGGED(ADXT_SetWaitPlayStart, 2)
LOGGED(ADXT_SetOutVol, 2)
LOGGED(ADXT_SetOutputMono, 1)

extern "C" void original_run_system_frame_step(Ps2Cpu* c);
extern "C" void log_run_system_frame_step(Ps2Cpu* c)
{
    step++;
    original_run_system_frame_step(c);
}
