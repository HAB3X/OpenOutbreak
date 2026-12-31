// The original game with nothing of the old port's but its stand-ins for Capcom's own programs on the second processor. It can be played by
// a script (platform/script.h), the same one the port is given: ORIGINAL_SCRIPT names the file.
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../../platform/script.h"
#include "game_addresses.h"
#include "movie_clock.h"
#include "network.h"
#include "ps2/recomp.h"
#include "ps2/runtime.h"
#include "tsnd.h"

void sound_log_start();          // sound_log.cpp
// Parts of the old port's runtime that its header for games does not show (runtime/src/runtime.h)
#ifdef CAN_LEAVE_PAINTING_OUT
namespace Gs { extern std::atomic<int> gsPaints; }
#endif
namespace Ps2
{
void GsLiveSnapshot(const std::string& name);
void GsLiveStop();
}

// The PS2 draws a step's picture while the next step runs, so the one asked for is complete 2 refreshes later. The runtime takes a picture
// at the refresh after it is asked.
constexpr int ShownAfter = 2 - 1;
struct Wanted
{
    std::string name;
    int refreshes;
};
static std::vector<Wanted> wanted;
static int ending = -1;
static bool scripted = false;

static uint32_t Read(uint32_t address)
{
    uint32_t value;
    std::memcpy(&value, ps2_mem + address, sizeof value);
    return value;
}

static void Write(uint32_t address, uint32_t value) { std::memcpy(ps2_mem + address, &value, sizeof value); }

// Painting takes most of the time, and only what a script asks to see is looked at. ORIGINAL_PAINTS: "all", or the refreshes at which a run before this
// one was asked for pictures ("120,340"): those before each are painted, for what stays on the screen from one picture to the next.
static const int PaintedBefore = std::getenv("ORIGINAL_PAINTS_BEFORE") ? std::atoi(std::getenv("ORIGINAL_PAINTS_BEFORE")) : 30;
static bool paints_all = true;
static std::vector<int> asked_at;
static int refresh = 0;

static bool IsPainted()
{
    for (const int at : asked_at)
    {
        if (refresh >= at - PaintedBefore && refresh <= at + 4 * ShownAfter + 4)
        {
            return true;
        }
    }
    return paints_all;
}

// A movie runs far too slowly here for its pictures to be compared. This gives the box it is drawn in no size.
static void HideMovie()
{
    constexpr uint32_t MovieMemory = ADDRESS_gMovieMem, Boxes = 0x10, FirstCorner = 19 * 8, LastCorner = 21 * 8;
    const uint32_t memory = Read(MovieMemory);
    for (uint32_t i = 0; memory != 0 && i < 2; i++)
    {
        const uint32_t box = Read(memory + Boxes + 4 * i);
        if (box != 0)
        {
            Write(box + LastCorner, Read(box + FirstCorner));
        }
    }
}

static void AtRefresh()
{
    MovieClockRefresh();
    if (script_hides_movie())
    {
        HideMovie();
    }
    refresh++;
#ifdef CAN_LEAVE_PAINTING_OUT
    Gs::gsPaints = IsPainted() ? 1 : 0;
#endif
    for (Wanted& w : wanted)
    {
        if (w.refreshes-- == 0)
        {
            Ps2::GsLiveSnapshot(w.name);
        }
    }
    if (ending > 0 && --ending == 0)
    {
        Ps2::GsLiveStop();
    }
}

// In front of the library's own (0 for port 1), so that a press reaches the game in the same step as in the port, however short it is.
extern "C" void original_scePad2Read(Ps2Cpu* c);
extern "C" void log_scePad2Read(Ps2Cpu* c)
{
    enum { READ_SIZE = 18, PRESSURES = 6 };
    static const uint8_t bits[READ_SIZE - PRESSURES] = {5, 7, 4, 6, 12, 13, 14, 15, 10, 11, 8, 9};      // as in platform/controllers.c
    if (!scripted)
    {
        original_scePad2Read(c);
        return;
    }
    const ScriptPad pad = script_at_pad_read();
    uint8_t* out = ps2_mem + (c->r[5].uw[0] & 0x01FFFFFF);
    out[0] = static_cast<uint8_t>(~pad.buttons);
    out[1] = static_cast<uint8_t>(~pad.buttons >> 8);
    std::memcpy(out + 2, pad.sticks, sizeof pad.sticks);
    for (int i = 0; i < READ_SIZE - PRESSURES; i++)
    {
        out[PRESSURES + i] = pad.buttons >> bits[i] & 1 ? 0xFF : 0;
    }
    c->r[2].sd[0] = READ_SIZE;
}

static void WriteMemory(const char* name)
{
    constexpr size_t Size = 0x02000000;
    const char* folder = std::getenv("ORIGINAL_MEMORY");
    if (folder == nullptr)
    {
        return;
    }
    std::FILE* file = std::fopen((std::string(folder) + "/" + name + ".bin").c_str(), "wb");
    if (file == nullptr || std::fwrite(ps2_mem, 1, Size, file) != Size || std::fclose(file) != 0)
    {
        std::fprintf(stderr, "the game's memory could not be written to %s\n", folder);
        std::exit(1);
    }
}

static void Say(const char* text) { std::fprintf(stderr, "%s\n", text); }

int main(int count, char** arguments)
{
    static Ps2GameInfo game = {"Biohazard Outbreak, original", BOOT_FILE, BOOT_FILE_SIZE};
    game.folder = "OpenOutbreak native test";
    sound_log_start();
    if (const char* script = std::getenv("ORIGINAL_SCRIPT"))
    {
        static const ScriptHost host = {
            Read,
            Write,
            [](const char* name)
            {
                wanted.push_back({name, ShownAfter});
                std::fprintf(stderr, "picture asked for at refresh %d\n", refresh);
            },
            WriteMemory,
            nullptr,          // no branch
            Say,
            [](const char* text) { Say(text); std::exit(1); },
            [] { Say("script: finished"); ending = 4 * ShownAfter; },
        };
        script_open(script, &host);
        game.vblank = AtRefresh;
        scripted = true;
        const char* paints = std::getenv("ORIGINAL_PAINTS");
        paints_all = paints != nullptr && std::strcmp(paints, "all") == 0;
        for (const char* at = paints; at != nullptr && !paints_all && *at != '\0'; at = std::strchr(at, ',') ? std::strchr(at, ',') + 1 : "")
        {
            asked_at.push_back(std::atoi(at));
        }
    }
    Tsnd::Register();
    Network::RegisterLoadHigh();
    Network::RegisterUsbSearcher();
    return ps2_main(count, arguments, &game);
}
