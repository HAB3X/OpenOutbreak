// Interface size and High contrast text's arithmetic (src/hud_layout.h): where a drawing is scaled from, how far it can grow on the
// picture, the colours, and the subtitles' lines. A failed check prints its line and the run fails.
#include "hud_layout.h"

#include <cstdio>

using namespace HudLayout;

namespace
{
int g_failures = 0;

#define CHECK(condition)                                                                                                       \
    do                                                                                                                         \
    {                                                                                                                          \
        if (!(condition))                                                                                                      \
        {                                                                                                                      \
            std::printf("%s:%d: %s\n", __FILE__, __LINE__, #condition);                                                        \
            g_failures++;                                                                                                      \
        }                                                                                                                      \
    } while (0)

// A colour as src/hud.h's Rgb makes it
constexpr uint32_t Rgb(int r, int g, int b, int a = 0x80)
{
    return (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(b / 2) << 16) | (static_cast<uint32_t>(g / 2) << 8) | static_cast<uint32_t>(r / 2);
}

void Placing()
{
    // The performance counter's box (top right): scaled from the top right corner, it grows left and down
    Bounds counter = {{480, 6}, {636, 30}};
    Placement p = Place(counter, 200);
    CHECK(p.anchor[0] == 640 && p.anchor[1] == 0);
    CHECK(p.scale == 2.0f);
    CHECK(Scaled(636, p.anchor[0], p.scale) == 632); // its right edge moves in by twice its gap to the picture's edge
    CHECK(Scaled(480, p.anchor[0], p.scale) == 320);
    CHECK(Scaled(30, p.anchor[1], p.scale) == 60);
    // The run timer at the bottom left grows up and right
    Bounds timer = {{6, 414}, {100, 438}};
    p = Place(timer, 150);
    CHECK(p.anchor[0] == 0 && p.anchor[1] == 448 && p.scale == 1.5f);
    CHECK(Scaled(414, p.anchor[1], p.scale) == 448 - 51); // 34 above the bottom edge becomes 51
    // A box in the middle at the bottom (the skip hint) is scaled about the bottom middle
    Bounds skip = {{200, 392}, {440, 428}};
    p = Place(skip, 200);
    CHECK(p.anchor[0] == 320 && p.anchor[1] == 448);
    CHECK(Scaled(200, p.anchor[0], p.scale) >= 0 && Scaled(440, p.anchor[0], p.scale) <= 640);
    // The controls panel is tall (56 to 366): 200% would leave the picture, so it grows only as far as it fits
    Bounds panel = {{16, 56}, {320, 366}};
    p = Place(panel, 200);
    CHECK(p.scale > 1.0f && p.scale < 2.0f);
    CHECK(Scaled(366, p.anchor[1], p.scale) <= 448 && Scaled(56, p.anchor[1], p.scale) >= 0);
    // A drawing that already fills the picture is not scaled (and never shrunk)
    Bounds full = {{0, 0}, {640, 448}};
    CHECK(Place(full, 200).scale == 1.0f);
    // 100% is no change
    CHECK(Place(counter, 100).scale == 1.0f);
    CHECK(Scaled(123, 640, 1.0f) == 123);
}

void Colours()
{
    // A see-through backing goes solid black; a bar of full alpha is left as it is
    CHECK(ContrastBox(Rgb(8, 14, 32, 0x50)) == 0x80000000u);
    CHECK(ContrastBox(Rgb(40, 50, 70, 0x60)) == 0x80000000u);
    CHECK(ContrastBox(Rgb(110, 235, 130)) == Rgb(110, 235, 130));
    // Near-white text goes pure white; coloured text keeps its hue, at full brightness
    CHECK(ContrastText(Rgb(235, 235, 235)) == 0x80808080u); // (0x80 is a channel's full value)
    CHECK(ContrastText(Rgb(235, 240, 255)) == 0x80808080u);
    CHECK(ContrastText(Rgb(110, 235, 130)) == 0x8047803Cu); // green 117 of 128 to 128: red 55 to 60, blue 65 to 71
    const uint32_t amber = ContrastText(Rgb(255, 190, 80));
    CHECK((amber & 0xFF) == 0x80 && ((amber >> 8) & 0xFF) < 0x80 && ((amber >> 16) & 0xFF) < ((amber >> 8) & 0xFF)); // still amber
    CHECK(ContrastText(Rgb(255, 90, 80, 0x40)) >> 24 == 0x40); // (the fade is kept)
    CHECK(ContrastText(0x80000000u) != 0); // (black text does not divide by zero)
}

void Lines()
{
    auto lines = WrapLines("The key is in the dining room", 12, 4);
    CHECK(lines.size() == 3 && lines[0] == "The key is" && lines[1] == "in the" && lines[2] == "dining room");
    CHECK(WrapLines("short", 20, 2).size() == 1);
    CHECK(WrapLines("", 20, 2).empty());
    // A word longer than a line keeps its own line
    lines = WrapLines("a extraordinarily b", 8, 4);
    CHECK(lines.size() == 3 && lines[1] == "extraordinarily");
    // More lines than allowed: cut, the last ending in dots
    lines = WrapLines("one two three four five six seven eight", 9, 2);
    CHECK(lines.size() == 2 && lines[1].size() >= 3 && lines[1].substr(lines[1].size() - 3) == "...");
}
}

int main()
{
    Placing();
    Colours();
    Lines();
    if (g_failures != 0)
    {
        std::printf("%d checks failed\n", g_failures);
        return 1;
    }
    std::printf("hud_layout: all checks passed\n");
    return 0;
}
