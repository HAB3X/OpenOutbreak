// The arithmetic behind Interface size and High contrast text (hud.h), with no game in it: where a drawing is scaled from, how far it can
// grow on the 640 x 448 picture, the colours High contrast draws in, and how long subtitles are broken into lines
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace HudLayout
{
constexpr int PictureWidth = 640, PictureHeight = 448;

// A drawing's size on the picture: its boxes and text spread over [low, high] on each axis
struct Bounds
{
    int low[2], high[2];
};

// Where a drawing is scaled from and by how much: the corner or edge of the picture nearest its middle (an axis's 0, its middle or its
// far side), and the percent asked for held back to what fits on the picture (never below 100)
struct Placement
{
    int anchor[2];
    float scale;
};
Placement Place(const Bounds& bounds, int percent);

// A coordinate after scaling about the anchor
int Scaled(int value, int anchor, float scale);

// A colour or box as the game's solid boxes and font take it (src/hud.h's Rgb: a channel's full value is 0x80): High contrast's
// solid backing in place of a see-through one, and the brightest a line's colour can be without changing its hue
uint32_t ContrastBox(uint32_t rgba);
uint32_t ContrastText(uint32_t rgba);

// Text broken into lines of at most `chars` letters at the spaces (a longer word keeps its line), at most `lines` of them; what doesn't fit
// is left out, so the last line ends in "..."
std::vector<std::string> WrapLines(const std::string& text, int chars, int lines);
}
