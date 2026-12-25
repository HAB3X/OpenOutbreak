// Things drawn on the game's picture every frame, in the game's own look: its solid boxes and its font, through the drawing functions the
// settings screens use (src/native_settings.h). Features register a drawing function here (the performance counter, markers, hints,
// results); the frame hook runs them before the game closes its frame, and not while one of our own screens is up.
#pragma once

#include "ps2/recomp.h"

#include <cstdint>
#include <string>

namespace Hud
{
// A colour as the game's boxes and font take it: 0x80 is a channel's full value, r, g, b of 0 to 255
constexpr uint32_t Rgb(int r, int g, int b, int a = 0x80)
{
    return (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(b / 2) << 16) | (static_cast<uint32_t>(g / 2) << 8) | static_cast<uint32_t>(r / 2);
}

// Where the game counts its own frames (a word of its memory: the frames it has run its game logic, 30 a second as it was)
struct Layout
{
    uint32_t gameFrame;
};
void Use(const Layout& layout);

// Where a function's drawing is on the picture, for Interface size and High contrast. Screen: its boxes and text sit at a place on the
// picture (a corner readout, a notice, a panel), so both apply to it: it is drawn larger about the corner or edge of the picture it is
// nearest to, as large as fits on the picture. World: it follows things in the picture (bars over enemies, the aim dot), so it is drawn as it is
enum class Place { World, Screen };

// A function drawn each frame (at most 16)
using Draw = void (*)(Ps2Cpu* c);
void Add(Draw draw, Place place = Place::World);

// A function drawn on the game's own lobby screens (at most 8), inside the lobby's own 2D pass, after its last piece: the game's solid boxes drawn at any other time of its
// frame are lost on these screens (the lobby draws its pieces in a pass of its own and flushes it when the pass ends: a box asked for later is never drawn; the font's text is
// queued and unaffected, so the older panels, which are text only, still show)
void AddLobby(Draw draw);
// The lobby's last piece (the game's own function, which `original` is) run in its place, the lobby's draws after it
void LobbyDraw(Ps2Cpu* c, Ps2Function original);

// The Comfort tab's two rows: Interface size (what the extras and subtitles are scaled by) and High contrast (solid backing, bright text).
// Added once, before the game starts. With both on their first choices nothing here changes a pixel
void AddSettings();
// Interface size in percent (100: as drawn) and whether High contrast is on, as the rows say now
int Scale();
bool HighContrast();
// Everything drawn here left out while hidden (a screenshot without the extras, a recording)
void SetHidden(bool hidden);
bool Hidden();

// Run by the frame hook (src/mods.cpp)
void Frame(Ps2Cpu* c);

// The game's frame counter now
uint32_t GameFrames();

// Drawing in the picture's 640 x 448: a solid box, and text at size 0x14 by default (10 pixels a letter)
void Box(Ps2Cpu* c, int x0, int y0, int x1, int y1, uint32_t rgba);
void Text(Ps2Cpu* c, int x, int y, uint32_t rgba, const std::string& text, int size = 0x14);
}
