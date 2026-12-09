#include "ui_kit.h"

#include "native_settings.h"
#include "ps2/runtime.h"

#include <algorithm>
#include <cmath>

namespace Ui
{
std::string Fit(const std::string& text, int width, int size)
{
    const int chars = std::max(0, width / (size / 2));
    if (static_cast<int>(text.size()) <= chars)
    {
        return text;
    }
    return chars <= 3 ? text.substr(0, static_cast<size_t>(chars)) : text.substr(0, static_cast<size_t>(chars - 3)) + "...";
}

namespace
{
void Box(Ps2Cpu* c, const Rect& r, uint32_t rgba) { NativeSettings::DrawBox(c, r.x0, r.y0, r.x1, r.y1, rgba); }
void Text(Ps2Cpu* c, int x, int y, uint32_t rgba, const std::string& text, int size = 0x14) { NativeSettings::DrawText(c, x, y, rgba, text, size); }
}

void Solid(Ps2Cpu* c, const Rect& r, uint32_t rgba)
{
    for (int layer = 0; layer < 4; layer++)
    {
        Box(c, r, rgba);
    }
}

float Glide(float now, float target)
{
    const float gap = target - now;
    return std::fabs(gap) < 0.6f ? target : now + gap * 0.35f;
}

void Backdrop(Ps2Cpu* c)
{
    // a vertical fade in a few bands, darker toward the bottom
    constexpr int bands = 8;
    for (int i = 0; i < bands; i++)
    {
        const int y0 = i * 448 / bands, y1 = (i + 1) * 448 / bands;
        const int t = i * 255 / (bands - 1);
        const auto mix = [&](int a, int b) { return a + (b - a) * t / 255; };
        Solid(c, {0, y0, 640, y1}, Rgb(mix(22, 6), mix(30, 8), mix(52, 14)));
    }
}

void Panel(Ps2Cpu* c, const Rect& r, uint32_t edge)
{
    Box(c, r, edge);
    Solid(c, {r.x0 + 1, r.y0 + 1, r.x1 - 1, r.y1 - 1}, Colour::Panel);
}

void Header(Ps2Cpu* c, const std::string& title, const std::string& right)
{
    Solid(c, {0, 0, 640, 40}, Rgb(12, 16, 28));
    Box(c, {0, 40, 640, 42}, Colour::Accent);
    Text(c, 24, 11, Colour::Text, title, 0x18);
    Text(c, 616 - TextWidth(right, 0x14), 12, Colour::Dim, right, 0x14);
}

void Highlight(Ps2Cpu* c, const Rect& r)
{
    Box(c, r, Colour::AccentSoft);
    Box(c, {r.x0, r.y0, r.x0 + 3, r.y1}, Colour::Accent);
}

void Row(Ps2Cpu* c, const Rect& r, bool selected, bool hover, const std::string& label, const std::string& note, uint32_t noteColour)
{
    if (hover && !selected)
    {
        Box(c, r, Colour::Hover);
    }
    const int noteWidth = TextWidth(note) + (note.empty() ? 0 : 8);
    Text(c, r.x0 + 12, r.y0 + 6, selected ? Colour::Text : Rgb(200, 208, 226), Fit(label, r.x1 - r.x0 - 24 - noteWidth));
    if (!note.empty())
    {
        Text(c, r.x1 - 10 - TextWidth(note), r.y0 + 6, noteColour, note);
    }
}

int Hint(Ps2Cpu* c, int x, int y, const std::string& key, const std::string& what)
{
    const int keyW = TextWidth(key, 0x10) + 12;
    Box(c, {x, y, x + keyW, y + 20}, Colour::PanelEdge);
    Box(c, {x + 1, y + 1, x + keyW - 1, y + 19}, Rgb(30, 38, 60));
    Text(c, x + 6, y + 3, Colour::Text, key, 0x10);
    Text(c, x + keyW + 6, y + 2, Colour::Dim, what, 0x14);
    return x + keyW + 6 + TextWidth(what) + 22;
}

void Footer(Ps2Cpu* c, const std::string& left)
{
    Solid(c, {0, 414, 640, 448}, Rgb(10, 13, 22));
    Box(c, {0, 413, 640, 414}, Colour::PanelEdge);
    Text(c, 24, 420, Colour::Dim, Fit(left, 592), 0x14);
}

Input Pad::Read()
{
    Input in;
    const uint32_t now = static_cast<uint32_t>(ps2_read_pad());
    uint32_t fresh = now & ~held;
    // held directions repeat after a short wait
    if ((now & 0xF0u) != 0 && (now & 0xF0u) == (held & 0xF0u))
    {
        repeat++;
        if (repeat >= 14 && (repeat - 14) % 4 == 0)
        {
            fresh |= now & 0xF0u;
        }
    }
    else
    {
        repeat = 0;
    }
    held = now;
    in.up = (fresh & (1u << 4)) != 0;
    in.right = (fresh & (1u << 5)) != 0;
    in.down = (fresh & (1u << 6)) != 0;
    in.left = (fresh & (1u << 7)) != 0;
    in.confirm = (fresh & (1u << 13)) != 0;         // circle
    in.back = (fresh & (1u << 14)) != 0;            // cross
    in.pageUp = (fresh & (1u << 10)) != 0;          // L1
    in.pageDown = (fresh & (1u << 11)) != 0;        // R1
    float fx, fy;
    if (ps2_mouse_moved(&fx, &fy))
    {
        in.mouseX = static_cast<int>(fx * 640);
        in.mouseY = static_cast<int>(fy * 448);
        in.moved = true;
    }
    while (ps2_take_click(&fx, &fy))
    {
        in.clicked = true;
        in.clickX = static_cast<int>(fx * 640);
        in.clickY = static_cast<int>(fy * 448);
    }
    int kind;
    while (ps2_take_mouse_event(&kind, &fx, &fy))
    {
        if (kind == PS2_MOUSE_WHEEL_UP)
        {
            in.wheel--;
        }
        else if (kind == PS2_MOUSE_WHEEL_DOWN)
        {
            in.wheel++;
        }
    }
    return in;
}
}
