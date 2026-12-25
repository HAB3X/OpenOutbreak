// The arithmetic behind Interface size and High contrast text (hud_layout.h)
#include "hud_layout.h"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace HudLayout
{
namespace
{
int AnchorOf(int middle, int length) { return middle < length / 3 ? 0 : middle > length * 2 / 3 ? length : length / 2; }

// The most a drawing over [low, high] can be scaled by from `anchor` and still lie inside [0, length]
float FitOf(int anchor, int low, int high, int length)
{
    float fit = 1000.0f;
    if (high > anchor)
    {
        fit = std::min(fit, static_cast<float>(length - anchor) / static_cast<float>(high - anchor));
    }
    if (low < anchor)
    {
        fit = std::min(fit, static_cast<float>(anchor) / static_cast<float>(anchor - low));
    }
    return fit;
}
}

Placement Place(const Bounds& bounds, int percent)
{
    const int length[2] = {PictureWidth, PictureHeight};
    Placement placement{{0, 0}, static_cast<float>(percent) / 100.0f};
    for (int axis = 0; axis < 2; axis++)
    {
        placement.anchor[axis] = AnchorOf((bounds.low[axis] + bounds.high[axis]) / 2, length[axis]);
        placement.scale = std::min(placement.scale, FitOf(placement.anchor[axis], bounds.low[axis], bounds.high[axis], length[axis]));
    }
    placement.scale = std::max(1.0f, placement.scale);
    return placement;
}

int Scaled(int value, int anchor, float scale)
{
    return anchor + static_cast<int>(std::lround(static_cast<float>(value - anchor) * scale));
}

uint32_t ContrastBox(uint32_t rgba)
{
    // A see-through backing becomes solid black; a coloured bar (a full alpha) stays as it is
    constexpr uint32_t Solid = 0x80;
    return (rgba >> 24) < 0x70 ? (Solid << 24) : rgba;
}

uint32_t ContrastText(uint32_t rgba)
{
    // Each channel is 0 to 0x80: a near-white line goes pure white, any other colour keeps its hue at full brightness
    uint32_t channel[3] = {rgba & 0xFF, (rgba >> 8) & 0xFF, (rgba >> 16) & 0xFF};
    const uint32_t most = std::max({channel[0], channel[1], channel[2], 1u});
    const bool nearWhite = *std::min_element(channel, channel + 3) * 10 >= most * 8 && most >= 0x70;
    for (uint32_t& value : channel)
    {
        value = nearWhite ? 0x80 : std::min<uint32_t>(0x80, value * 0x80 / most);
    }
    return (rgba & 0xFF000000u) | (channel[2] << 16) | (channel[1] << 8) | channel[0];
}

std::vector<std::string> WrapLines(const std::string& text, int chars, int lines)
{
    std::vector<std::string> out;
    std::istringstream words(text);
    std::string word, line;
    bool cut = false;
    while (words >> word)
    {
        if (!line.empty() && static_cast<int>(line.size() + 1 + word.size()) > chars)
        {
            out.push_back(line);
            line.clear();
        }
        if (static_cast<int>(out.size()) >= lines)
        {
            cut = true;
            break;
        }
        line += (line.empty() ? "" : " ") + word;
    }
    if (!line.empty() && static_cast<int>(out.size()) < lines)
    {
        out.push_back(line);
    }
    if (cut && !out.empty())
    {
        std::string& last = out.back();
        last = last.substr(0, static_cast<size_t>(std::max(0, chars - 3))) + "...";
    }
    return out;
}
}
