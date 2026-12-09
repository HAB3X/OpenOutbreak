// The things drawn on the picture every frame (hud.h)
#include "hud.h"

#include "native_settings.h"

#include <array>
#include <atomic>

namespace Hud
{
namespace
{
const Layout* g_layout = nullptr;
std::array<Draw, 16> g_draws = {};
int g_count = 0;
std::array<Draw, 8> g_lobbyDraws = {};
int g_lobbyCount = 0;
std::atomic<bool> g_hidden{false};
}

void SetHidden(bool hidden) { g_hidden = hidden; }

bool Hidden() { return g_hidden; }

void Use(const Layout& layout) { g_layout = &layout; }

void Add(Draw draw)
{
    if (g_count < static_cast<int>(g_draws.size()))
    {
        g_draws[static_cast<size_t>(g_count++)] = draw;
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

void Frame(Ps2Cpu* c)
{
    if (NativeSettings::Open() || g_hidden)
    {
        return; // one of our own screens is up, or the pieces are hidden
    }
    for (int i = 0; i < g_count; i++)
    {
        g_draws[static_cast<size_t>(i)](c);
    }
}

uint32_t GameFrames() { return g_layout != nullptr ? rd32(g_layout->gameFrame) : 0; }

void Box(Ps2Cpu* c, int x0, int y0, int x1, int y1, uint32_t rgba) { NativeSettings::DrawBox(c, x0, y0, x1, y1, rgba); }

void Text(Ps2Cpu* c, int x, int y, uint32_t rgba, const std::string& text, int size) { NativeSettings::DrawText(c, x, y, rgba, text, size); }
}
