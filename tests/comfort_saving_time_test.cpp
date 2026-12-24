// The two time savers of 24 December, without a game: the menus' fades arriving at once (src/comfort_fades.cpp) and file reads moved on
// as the loader asks (src/comfort_loading.cpp). Each acts only with its row On, and never in a scenario played as the untouched game
// (src/original.h). Prints one line and returns nonzero on a failure.
#include "comfort.h"
#include "comfort_features.h"
#include "controls.h"
#include "mod_settings.h"
#include "original.h"

#include <cstdio>

// --- the game's side, stood in for ---------------------------------------------------------------------------------------------
static bool g_inMenu = false;
namespace BiohazardControls
{
bool InMenu() { return g_inMenu; }
}

static const uint32_t FileServer = 0x129d60;
static const Comfort::Layout g_game = {.fileServer = FileServer};
namespace Comfort
{
const Layout& Game() { return g_game; }
}

// A file read: `g_left` runs of the file server until it ends; ADXF_GetStat answers 2 while it goes on and 3 at its end
static int g_left = 0, g_serverRuns = 0, g_fadeSteps = 0;
static bool g_wrongCall = false;
constexpr uint32_t Handle = 0x00345678;

void ps2_call(Ps2Cpu* c, u32 address)
{
    g_wrongCall = g_wrongCall || address != FileServer;
    g_serverRuns++;
    if (g_left > 0)
    {
        g_left--;
    }
    c->r[4].ud[0] = 0xDEAD; // (the server leaves its own values in the registers)
    c->r[2].ud[0] = 0xBEEF;
    c->r[31].ud[0] = 0xF00D;
}

static void ReadState(Ps2Cpu* c)
{
    g_wrongCall = g_wrongCall || c->r[4].uw[0] != Handle;
    c->r[2].sd[0] = g_left > 0 ? 2 : 3;
}

static void FadeStepped(Ps2Cpu*) { g_fadeSteps++; }

static int g_failures = 0;
#define CHECK(condition)                                                          \
    do                                                                            \
    {                                                                             \
        if (!(condition))                                                         \
        {                                                                         \
            std::fprintf(stderr, "FAILED line %d: %s\n", __LINE__, #condition);   \
            g_failures++;                                                         \
        }                                                                         \
    } while (0)

// One ask for the state of a read with `left` server runs to go: the state answered, and how often the server ran
static int Ask(int left, int& runs)
{
    static Ps2Cpu cpu;
    cpu.r[4].ud[0] = Handle;
    cpu.r[31].ud[0] = 0x100;
    g_left = left;
    g_serverRuns = 0;
    Comfort::ReadStatus(&cpu, ReadState);
    runs = g_serverRuns;
    g_wrongCall = g_wrongCall || cpu.r[31].ud[0] != 0x100; // (the caller's return address is as it was)
    return cpu.r[2].sd[0];
}

static int FadeSteps()
{
    static Ps2Cpu cpu;
    g_fadeSteps = 0;
    Comfort::FadeStep(&cpu, FadeStepped);
    return g_fadeSteps;
}

int main()
{
    Comfort::FadesAddSettings();
    Comfort::LoadingAddSettings();
    const int fades = ModSettings::Find("Comfort", "Instant menu fades"), loading = ModSettings::Find("Comfort", "Fast loading");
    CHECK(fades >= 0 && loading >= 0);
    int runs = 0;

    // Both start Off: the game's own pace
    g_inMenu = true;
    CHECK(FadeSteps() == 1);
    CHECK(Ask(3, runs) == 2 && runs == 0);

    // Instant menu fades: many steps a frame while a menu is up, the one step anywhere else
    ModSettings::Put(fades, 1);
    CHECK(FadeSteps() > 60);
    g_inMenu = false;
    CHECK(FadeSteps() == 1);
    g_inMenu = true;

    // Fast loading: a read still going is run to its end in the one ask; one that has ended is left alone; a very long one is left to the next ask
    ModSettings::Put(loading, 1);
    CHECK(Ask(3, runs) == 3 && runs == 3);
    CHECK(Ask(0, runs) == 3 && runs == 0);
    CHECK(Ask(100000, runs) == 2 && runs > 0 && runs < 1000);

    // A scenario played as the untouched game: neither acts, though both rows are still On
    Mods::SetOriginal(true);
    CHECK(FadeSteps() == 1);
    CHECK(Ask(3, runs) == 2 && runs == 0);
    Mods::SetOriginal(false);
    CHECK(FadeSteps() > 60);
    CHECK(Ask(3, runs) == 3 && runs == 3);

    CHECK(!g_wrongCall);
    std::printf("comfort saving time: %s\n", g_failures == 0 ? "passed" : "FAILED");
    return g_failures == 0 ? 0 : 1;
}
