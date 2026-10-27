// Resident Evil 4's windows in Outbreak (re4_objects.h): gone through by the player as RE4's are by Leon
#include "re4_objects_parts.h"

#include "ps2/recomp.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace Re4Objects::Windows
{
namespace
{
using namespace Parts;

// A window's area, one on each side (tools/bh_studio.py's WINDOW_MARK and the fields after it): 13 the object, 14 Kevin's motion
// for that side, 15 its last frame, 16 the frames between the travel's samples, 17 their count, 18 and 19 where the player is put
// (window-local x and z, mm), 20 his turn against the window's (1/65536ths of a turn), from 22 the travel (x and z mm, 16 bits
// each), 41 the window's walls (4 triangles). The area's quad is RE4's scenario field round the window (cEmWindow::init)
constexpr int MaxSamples = 19;

// The player's windowCheck (pl_class.cpp): the window's field has to hold the point 1000 mm ahead of him (p1), and he and that
// point have to be on either side of the window (ChkWindow, Front_check within a quarter turn of its facing); the field takes him
// facing within 1.3962635 of its own facing either way (SceAtCreateFieldAt's range; its facing 0 or -pi from the window's)
constexpr float Ahead = 100.0f;            // 1000 mm
constexpr float FacingRange = 1.3962635f;

struct Window
{
    bool going = false;       // the player is going through it (ExeWindowEvent)
    uint32_t area = 0;        // the side's area he went from
    int frame = 0;
    float facing = 0;         // his facing, which the motion's travel is turned by (MotionAddSpeed)
    float travelX = 0, travelZ = 0;   // the travel at the frame before (mm)
    LeonMotion kevin;
};

std::array<Window, MaxObjects> g_windows;

// The side's travel (mm) at `frame`: its x or z (`axis` 0 or 1)
float Travel(uint32_t area, int frame, int axis)
{
    return Sampled(frame, Field(area, 15), Field(area, 16), Field(area, 17), [&](int i) { return static_cast<float>(Half(area, 22, 2 * i + axis)); });
}

// The window's x and z axes in the room (its matrix's rows, made unit length: a window can be scaled) and its place
struct Axes
{
    float xx, xz, zx, zz, x, z;
};

Axes WindowAxes(uint32_t object)
{
    float m[16];
    ReadMatrix(object, m);
    float lx = std::sqrt(m[0] * m[0] + m[2] * m[2]), lz = std::sqrt(m[8] * m[8] + m[10] * m[10]);
    if (lx < 1e-6f || lz < 1e-6f)
    {
        return {1, 0, 0, 1, m[12], m[14]};
    }
    return {m[0] / lx, m[2] / lx, m[8] / lz, m[10] / lz, m[12], m[14]};
}

// Whether the player may go through the window from this side now (pl_class.cpp windowCheck, emwindow.cpp ChkWindow)
bool CanGo(uint32_t area, const Axes& w, const Input& input, float wanted)
{
    float facing = Facing(input.player);
    float aheadX = input.x + Ahead * std::sin(facing), aheadZ = input.z + Ahead * std::cos(facing);
    float here = (input.x - w.x) * w.zx + (input.z - w.z) * w.zz, there = (aheadX - w.x) * w.zx + (aheadZ - w.z) * w.zz;
    bool fromBehind = Field(area, 20) == 0;     // the side facing the window's +z: he stands behind it
    bool across = fromBehind ? (here < 0 && there >= 0) : (here >= 0 && there < 0);
    return across && Inside(area, aheadX, aheadZ) && std::fabs(std::remainder(facing - wanted, TwoPi)) <= FacingRange;
}
}

void Reset() { g_windows.fill(Window{}); }

bool Holding()
{
    return std::any_of(g_windows.begin(), g_windows.end(), [](const Window& window) { return window.going; });
}

void Area(Ps2Cpu* c, uint32_t area, const Input& input)
{
    int object = Field(area, 13), count = Field(area, 17);
    if (object < 0 || object >= MaxObjects || count < 2 || count > MaxSamples || Field(area, 16) < 1)
    {
        return;
    }
    Window& window = g_windows[static_cast<size_t>(object)];
    const Layout& game = Game();
    uint32_t player = input.player;
    int32_t walls = Field(area, 41);
    if (!window.going && input.action && !Holding() && !Doors::Holding())
    {
        Axes w = WindowAxes(static_cast<uint32_t>(object));
        float wanted = std::atan2(w.zx, w.zz) + static_cast<float>(static_cast<uint16_t>(Field(area, 20))) * (TwoPi / 65536.0f);
        if (!CanGo(area, w, input, wanted))
        {
            return;
        }
        // ExeWindowEvent: the player put at the side's place of the window, turned to its turn, then moved by the motion's travel
        float px = static_cast<float>(Field(area, 18)) / 10.0f, pz = static_cast<float>(Field(area, 19)) / 10.0f;
        WriteFloat(player + game.playerX, w.x + px * w.xx + pz * w.zx);
        WriteFloat(player + game.playerZ, w.z + px * w.xz + pz * w.zz);
        SetFacing(player, wanted);
        window = Window{.going = true, .area = area, .frame = 0, .facing = wanted, .travelX = Travel(area, 0, 0), .travelZ = Travel(area, 0, 1)};
        // the window's wall out of his way while he goes through it
        MoveWalls(walls, 0, Parked);
        if (rd8(player + game.id) == Kevin)
        {
            window.kevin.Start(c, player, static_cast<uint16_t>(Field(area, 14)));
        }
        if (Logging())
        {
            fprintf(stderr, "re4 windows: object %d, the player going through from %s%s\n", object, Field(area, 20) == 0 ? "behind" : "in front",
                    window.kevin.playing ? ", Kevin playing the window motion" : "");
        }
    }
    if (!window.going || window.area != area)
    {
        return;
    }
    // MotionAddSpeed: the travel since the frame before, turned by his facing (x cos + z sin, -x sin + z cos)
    window.frame++;
    float tx = Travel(area, window.frame, 0), tz = Travel(area, window.frame, 1);
    float dx = (tx - window.travelX) / 10.0f, dz = (tz - window.travelZ) / 10.0f;
    window.travelX = tx;
    window.travelZ = tz;
    float s = std::sin(window.facing), co = std::cos(window.facing);
    WriteFloat(player + game.playerX, ReadFloat(player + game.playerX) + dx * co + dz * s);
    WriteFloat(player + game.playerZ, ReadFloat(player + game.playerZ) - dx * s + dz * co);
    SetFacing(player, window.facing);
    window.kevin.playing = window.kevin.Still(player);
    if (window.frame >= Field(area, 15))
    {
        window.kevin.Finish(c, player);
        MoveWalls(walls, 0, -Parked);
        window.going = false;
        if (Logging())
        {
            fprintf(stderr, "re4 windows: object %d, through\n", object);
        }
    }
}
}
