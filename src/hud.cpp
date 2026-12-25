// The things drawn on the picture every frame (hud.h)
#include "hud.h"

#include "hud_layout.h"
#include "mod_settings.h"
#include "native_settings.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <iterator>
#include <vector>

namespace Hud
{
namespace
{
const Layout* g_layout = nullptr;
struct Entry
{
    Draw draw;
    Place place;
};
std::array<Entry, 16> g_draws = {};
int g_count = 0;
std::array<Draw, 8> g_lobbyDraws = {};
int g_lobbyCount = 0;
std::atomic<bool> g_hidden{false};

const char* const SizeLabels[] = {"100% (as it was)", "125%", "150%", "175%", "200%", nullptr};
constexpr int Sizes[] = {100, 125, 150, 175, 200};
const char* const ContrastLabels[] = {"Off", "On", nullptr};
int g_sizeRow = -1, g_contrastRow = -1;

// A box or a line of text asked for by a Screen function: kept while it draws, then drawn at the size and colours the rows ask for
struct Primitive
{
    bool text;
    int x0, y0, x1, y1; // a box's corners; a line's place and the place its last letter ends and its height ends
    uint32_t rgba;
    int size;
    std::string line;
};
std::vector<Primitive>* g_recording = nullptr;

// The game's font moves on half its size for each letter
constexpr int LetterPitch(int size) { return size / 2; }

void Replay(Ps2Cpu* c, const std::vector<Primitive>& drawing)
{
    if (drawing.empty())
    {
        return;
    }
    HudLayout::Bounds bounds = {{HudLayout::PictureWidth, HudLayout::PictureHeight}, {0, 0}};
    for (const Primitive& p : drawing)
    {
        bounds.low[0] = std::min(bounds.low[0], p.x0);
        bounds.low[1] = std::min(bounds.low[1], p.y0);
        bounds.high[0] = std::max(bounds.high[0], p.x1);
        bounds.high[1] = std::max(bounds.high[1], p.y1);
    }
    const HudLayout::Placement place = HudLayout::Place(bounds, Scale());
    const bool contrast = HighContrast();
    for (const Primitive& p : drawing)
    {
        const int x = HudLayout::Scaled(p.x0, place.anchor[0], place.scale), y = HudLayout::Scaled(p.y0, place.anchor[1], place.scale);
        if (p.text)
        {
            // (a size is even: the pitch is half of it)
            const int size = std::max(2, static_cast<int>(std::lround(static_cast<float>(p.size) * place.scale / 2.0f)) * 2);
            NativeSettings::DrawText(c, x, y, contrast ? HudLayout::ContrastText(p.rgba) : p.rgba, p.line, size);
        }
        else
        {
            NativeSettings::DrawBox(c, x, y, HudLayout::Scaled(p.x1, place.anchor[0], place.scale),
                                    HudLayout::Scaled(p.y1, place.anchor[1], place.scale),
                                    contrast ? HudLayout::ContrastBox(p.rgba) : p.rgba);
        }
    }
}
}

void SetHidden(bool hidden) { g_hidden = hidden; }

bool Hidden() { return g_hidden; }

void Use(const Layout& layout) { g_layout = &layout; }

void Add(Draw draw, Place place)
{
    if (g_count < static_cast<int>(g_draws.size()))
    {
        g_draws[static_cast<size_t>(g_count++)] = {draw, place};
    }
}

void AddLobby(Draw draw)
{
    if (g_lobbyCount < static_cast<int>(g_lobbyDraws.size()))
    {
        g_lobbyDraws[static_cast<size_t>(g_lobbyCount++)] = draw;
    }
}

void LobbyDraw(Ps2Cpu* c, Ps2Function original)
{
    original(c);
    if (g_hidden)
    {
        return;
    }
    for (int i = 0; i < g_lobbyCount; i++)
    {
        g_lobbyDraws[static_cast<size_t>(i)](c);
    }
}

void AddSettings()
{
    g_sizeRow = ModSettings::Add({"Comfort", "Seeing things", "Interface size",
                                  "The extras this port adds (the timer, counters, notices, hints, subtitles) drawn larger, as large as fits", SizeLabels, 0});
    g_contrastRow = ModSettings::Add({"Comfort", "Seeing things", "High contrast text",
                                      "A solid black box behind the extras' and the subtitles' text, and brighter letters", ContrastLabels, 0});
}

int Scale()
{
    const int row = g_sizeRow >= 0 ? ModSettings::Choice(g_sizeRow) : 0;
    return Sizes[std::clamp(row, 0, static_cast<int>(std::size(Sizes)) - 1)];
}

bool HighContrast() { return g_contrastRow >= 0 && ModSettings::Choice(g_contrastRow) != 0; }

void Frame(Ps2Cpu* c)
{
    if (NativeSettings::Open() || g_hidden)
    {
        return; // one of our own screens is up, or the pieces are hidden
    }
    const bool changed = Scale() != 100 || HighContrast();
    for (int i = 0; i < g_count; i++)
    {
        const Entry& entry = g_draws[static_cast<size_t>(i)];
        if (entry.place == Place::World || !changed)
        {
            entry.draw(c);
            continue;
        }
        std::vector<Primitive> drawing;
        g_recording = &drawing;
        entry.draw(c);
        g_recording = nullptr;
        Replay(c, drawing);
    }
}

uint32_t GameFrames() { return g_layout != nullptr ? rd32(g_layout->gameFrame) : 0; }

void Box(Ps2Cpu* c, int x0, int y0, int x1, int y1, uint32_t rgba)
{
    if (g_recording != nullptr)
    {
        g_recording->push_back({false, x0, y0, x1, y1, rgba, 0, std::string()});
        return;
    }
    NativeSettings::DrawBox(c, x0, y0, x1, y1, rgba);
}

void Text(Ps2Cpu* c, int x, int y, uint32_t rgba, const std::string& text, int size)
{
    if (g_recording != nullptr)
    {
        g_recording->push_back({true, x, y, x + static_cast<int>(text.size()) * LetterPitch(size), y + size, rgba, size, text});
        return;
    }
    NativeSettings::DrawText(c, x, y, rgba, text, size);
}
}
