// File 3's own screens' elements, in one place: a dark panel look, rows with a highlight that glides, cards, a footer of key hints. They are
// drawn with the game's own solid box and font (NativeSettings::DrawBox, DrawText), in the picture's 640 x 448, so they sit on the game's
// frame like its own screens; everything is one line of text that is cut to fit (nothing wraps). The screens read keys, the mouse and the pad
// through Ui::Input, so each works with all three the same way, and right click does nothing.
#pragma once

#include "ps2/recomp.h"

#include <cstdint>
#include <string>

namespace Ui
{
// A colour as the game's boxes and font take it: 0x80 is a channel's full value, r, g, b of 0 to 255
constexpr uint32_t Rgb(int r, int g, int b, int a = 0x80)
{
    return (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(b / 2) << 16) | (static_cast<uint32_t>(g / 2) << 8) | static_cast<uint32_t>(r / 2);
}

namespace Colour
{
constexpr uint32_t Backdrop = Rgb(8, 10, 16), BackdropTop = Rgb(18, 24, 40), Panel = Rgb(18, 22, 34), PanelEdge = Rgb(58, 70, 100);
constexpr uint32_t Text = Rgb(236, 240, 250), Dim = Rgb(140, 150, 172), Accent = Rgb(255, 176, 56), AccentSoft = Rgb(86, 56, 18);
constexpr uint32_t File1 = Rgb(255, 120, 96), File2 = Rgb(96, 170, 255), Row = Rgb(26, 32, 50), Hover = Rgb(255, 255, 255, 0x18);
}

struct Rect
{
    int x0, y0, x1, y1;
    bool Contains(int x, int y) const { return x >= x0 && x < x1 && y >= y0 && y < y1; }
};

// The font moves on half its size for each letter
inline int TextWidth(const std::string& text, int size = 0x14) { return static_cast<int>(text.size()) * (size / 2); }
// `text` cut to `width` pixels (no wrapping: the end is an ellipsis)
std::string Fit(const std::string& text, int width, int size = 0x14);

// One frame's input for a screen, from the pad (kept for the screen while it is up), the keyboard (as the pad: the game's own keys) and the mouse
struct Input
{
    bool up = false, down = false, left = false, right = false, confirm = false, back = false, pageUp = false, pageDown = false;
    int mouseX = -1, mouseY = -1;      // where the pointer is (-1: not over the picture)
    bool moved = false;                // the pointer moved this frame
    bool clicked = false;              // the left button went down (right click is nothing)
    int clickX = -1, clickY = -1;
    int wheel = 0;                     // wheel notches this frame (up is negative)
};
// Read this frame's input (call once a frame; `held` is the previous frame's held buttons, kept by the caller's Pad)
struct Pad
{
    uint32_t held = 0;
    int repeat = 0;
    Input Read();
};

// The elements
// A box that hides what is under it: the game's solid box at its full alpha lets a fifth of the picture through, so a panel is laid four times
void Solid(Ps2Cpu* c, const Rect& r, uint32_t rgba);
void Backdrop(Ps2Cpu* c);                                           // the whole picture
void Panel(Ps2Cpu* c, const Rect& r, uint32_t edge = Colour::PanelEdge);
void Header(Ps2Cpu* c, const std::string& title, const std::string& right);
// A list row: `glide` is where the highlight is now (it moves toward the selected row on its own)
void Row(Ps2Cpu* c, const Rect& r, bool selected, bool hover, const std::string& label, const std::string& note, uint32_t noteColour);
void Highlight(Ps2Cpu* c, const Rect& r);
// A key hint pill ("OK", "Back") in the footer, left to right from x; returns the next x
int Hint(Ps2Cpu* c, int x, int y, const std::string& key, const std::string& what);
void Footer(Ps2Cpu* c, const std::string& left);
// A value moved a step toward a target (for a highlight that glides)
float Glide(float now, float target);
}
