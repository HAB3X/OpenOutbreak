// File 3's UI elements without a game: text fitting, the highlight's glide and the pad's presses and repeats (the game's drawing and the runtime's input stood in)
#include "ui_kit.h"

#include "native_settings.h"
#include "ps2/runtime.h"

#include <cstdio>

static int g_pad = 0;
extern "C"
{
int ps2_read_pad(void) { return g_pad; }
int ps2_mouse_moved(float*, float*) { return 0; }
int ps2_take_click(float*, float*) { return 0; }
int ps2_take_mouse_event(int*, float*, float*) { return 0; }
}
namespace NativeSettings
{
void DrawBox(Ps2Cpu*, int, int, int, int, uint32_t) {}
void DrawText(Ps2Cpu*, int, int, uint32_t, const std::string&, int) {}
}

static int g_failed = 0;
#define CHECK(cond)                                                                                                          \
    do                                                                                                                       \
    {                                                                                                                        \
        if (!(cond))                                                                                                         \
        {                                                                                                                    \
            std::printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond);                                                    \
            g_failed++;                                                                                                      \
        }                                                                                                                    \
    } while (0)

int main()
{
    // text is cut to its width with an ellipsis, never wrapped (the font is half its size wide a letter: 10 pixels at 0x14)
    CHECK(Ui::Fit("abc", 100) == "abc");
    CHECK(Ui::Fit("abcdefghij", 50) == "ab...");
    CHECK(Ui::Fit("abcdefghij", 100) == "abcdefghij");
    CHECK(Ui::Fit("abcdefghij", 20) == "ab");                 // (too narrow for an ellipsis: just cut)
    CHECK(Ui::Fit("", 100).empty());
    CHECK(Ui::TextWidth("abc", 0x14) == 30);

    // the highlight glides and arrives exactly
    float at = 0;
    for (int i = 0; i < 40; i++)
    {
        at = Ui::Glide(at, 100);
    }
    CHECK(at == 100);
    CHECK(Ui::Glide(5, 5) == 5);
    CHECK(Ui::Glide(0, 100) > 0 && Ui::Glide(0, 100) < 100);

    // a press is the frame a button goes down; a held direction repeats after a wait
    Ui::Pad pad;
    g_pad = 1 << 13;                                          // circle
    Ui::Input in = pad.Read();
    CHECK(in.confirm && !in.back);
    CHECK(!pad.Read().confirm);                               // (still held: not a new press)
    g_pad = 0;
    pad.Read();
    g_pad = 1 << 14;                                          // cross
    CHECK(pad.Read().back);
    g_pad = 1 << 6;                                           // down
    pad.Read();
    int repeats = 0;
    g_pad = 1 << 6;
    for (int frame = 0; frame < 60; frame++)
    {
        repeats += pad.Read().down ? 1 : 0;
    }
    CHECK(repeats >= 10 && repeats <= 14);                    // (after 14 frames, then every 4th)

    if (g_failed == 0)
    {
        std::printf("ui kit: all checks passed\n");
    }
    return g_failed == 0 ? 0 : 1;
}
