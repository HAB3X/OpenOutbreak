// The menus' pictures shown a step sooner (src/menu_pictures.h), without a game: a PS2 of two buffers (one on the screen, one hidden) and
// the game's frame's end's order (the wait for the swap, then the picture made sent into the hidden buffer), run through menus, play and
// a Classic (PS2) scenario. Prints one line and returns nonzero on a failure.
#include "controls.h"
#include "menu_pictures.h"
#include "original.h"

#include "check.h"

namespace
{
constexpr uint32_t Vblanks = 0x100, Interval = 0x104, MovieOn = 0x10C;
u8 g_memory[0x200];
bool g_inMenu = false, g_scenario = false, g_original = false;

int g_buffers[2] = {0, 0}; // the picture (its step's number) in each buffer
int g_shown = 0;           // the buffer on the screen
int g_made = 0;            // the picture made, waiting to be sent
int g_blanks = 0;          // vertical blanks since the start

void Blank(bool swap)
{
    g_blanks++;
    wr32(Vblanks, rd32(Vblanks) + 1);
    if (swap && rd32(Vblanks) > rd32(Interval))
    {
        g_shown ^= 1;
        wr32(Interval, rd32(Interval + 4));
    }
}

void SendAsGame(Ps2Cpu*) { g_buffers[g_shown ^ 1] = g_made; }
void Sound(Ps2Cpu*) {}
void WaitBlank(Ps2Cpu*) { Blank(false); }
void WaitFlipAsGame(Ps2Cpu*)
{
    const int before = g_shown;
    while (g_shown == before)
    {
        Blank(true);
    }
}

// One step of the game: the frame's end, then the next picture made. The picture on the screen after it, and the blanks it took
struct Step
{
    int shown, blanks;
};
Step RunStep(Ps2Cpu& c, int number)
{
    const int before = g_blanks;
    MenuPictures::WaitFlip(&c, WaitFlipAsGame);
    wr32(Vblanks, 0);
    MenuPictures::Send(&c, SendAsGame);
    g_made = number;
    return {g_buffers[g_shown], g_blanks - before};
}
}

u8* ps2_mem = g_memory;
u8 ps2_io_read8(u32) { return 0; }
u32 ps2_io_read32(u32) { return 0; }
void ps2_io_write32(u32, u32) {}
bool BiohazardControls::InMenu() { return g_inMenu; }
bool BiohazardControls::GameTaskUp() { return g_scenario; }
bool Mods::Original() { return g_original; }

int main()
{
    static const MenuPictures::Layout layout = {SendAsGame, Sound, WaitBlank, WaitBlank, Vblanks, Interval, MovieOn};
    MenuPictures::Use(layout);
    wr32(Interval, 1);
    wr32(Interval + 4, 1);
    static Ps2Cpu cpu = {};
    int step = 1, last = 0;
    // `steps` steps: every one takes the game's two blanks, no picture older than the one before it comes back, and at the end the one
    // shown is `late` steps behind the one just made
    const auto run = [&](bool menu, bool scenario, bool original, int steps, int late) {
        g_inMenu = menu;
        g_scenario = scenario;
        g_original = original;
        Step s = {};
        for (int n = 0; n < steps; n++, step++)
        {
            s = RunStep(cpu, step);
            CHECK(s.blanks == 2);
            CHECK(s.shown >= last);
            last = s.shown;
        }
        CHECK(step - 1 - s.shown == late);
    };
    run(false, false, false, 6, 2); // a movie, a loading screen: the PS2's order
    run(true, false, false, 6, 1);  // a menu: a step sooner
    run(false, true, false, 6, 2);  // play
    run(true, true, false, 6, 2);   // the status screen, the map or the pause over play
    run(true, false, false, 1, 1);  // a menu up for one step
    run(false, false, false, 6, 2);
    run(true, false, false, 6, 1);
    run(true, false, true, 6, 2);   // a Classic (PS2) scenario's own menus

    return Finish("menu pictures");
}
