// Resident Evil 4's windows in Outbreak (re4_objects.h): jumped over by the player as RE4's broken ones are by Leon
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

// A window's area (tools/bh_studio.py's WINDOW_MARKS, one a body, and the fields after it): 13 the object, 14 the player's motion
// (Leon's or Ada's), 15 its last frame,
// 16 the frames between the travel's samples, 17 their count, 18 how far out from the window the motion base is set (mm), 19 the
// frames he's eased onto it, 20 the frame from which he may move again, from 22 the travel (x and z mm, 16 bits each), 39 and 40
// his feet's sounds (sound words), 41 the window's walls (4 triangles). The area's quad is RE4's scenario field round the window (cEmWindow::init)
constexpr int MaxSamples = 19;

// The player's windowCheck (pl_class.cpp): the window's field has to hold the point 1000 mm ahead of him (p1), and he and that
// point have to be on either side of the window (ChkWindow, Front_check within a quarter turn of its facing); the field takes him
// facing within 1.3962635 of its own facing either way (SceAtCreateFieldAt's range; its facing across the window from his side)
constexpr float Ahead = 100.0f;            // 1000 mm
constexpr float FacingRange = 1.3962635f;

struct Window
{
    uint32_t area = 0;        // its area this frame (for the enemies' view: RoomWindows())
    bool going = false;       // the player is jumping over it (pl_R1_Fance)
    int frame = 0;
    int easing = 0;           // the motion base's frames left (cMotBase's cnt; 0: he's moved by the travel himself)
    int freeFrom = 0;         // the frame from which he may move again
    float baseX = 0, baseZ = 0, baseFacing = 0;
    float travelX = 0, travelZ = 0;   // the travel at the frame before (mm)
    PlayerMotion played;
};

std::array<Window, MaxObjects> g_windows;

// A window's wall is parked out of the way while the player goes over it or an enemy climbs through it (re4_objects.h's
// EnemyThrough: claimed each frame of the climb, let go a frame after the last claim)
struct Wall
{
    bool parked = false;
    uint32_t enemyUntil = 0;  // the frame counter's value up to which an enemy's claim holds (0: none)
};
std::array<Wall, MaxObjects> g_walls;

void SyncWall(int object, const Window& window, int32_t walls)
{
    Wall& wall = g_walls[static_cast<size_t>(object)];
    bool wanted = window.going || (wall.enemyUntil != 0 && rd32(Game().frameCounter) <= wall.enemyUntil);
    if (wanted != wall.parked)
    {
        MoveWalls(walls, 0, wanted ? Parked : -Parked);
        wall.parked = wanted;
    }
}

// The travel (mm) at `frame`: its x or z (`axis` 0 or 1)
float Travel(uint32_t area, int frame, int axis)
{
    return Sampled(frame, Field(area, 15), Field(area, 16), Field(area, 17), [&](int i) { return static_cast<float>(Half(area, 22, 2 * i + axis)); });
}

// The window's z axis in the room (its matrix's row, made unit length: a window can be scaled) and its place
struct Axes
{
    float zx, zz, x, z, y;
};

Axes WindowAxes(uint32_t object)
{
    float m[16];
    ReadMatrix(object, m);
    float length = std::sqrt(m[8] * m[8] + m[10] * m[10]);
    return length < 1e-6f ? Axes{0, 1, m[12], m[14], m[13]} : Axes{m[8] / length, m[10] / length, m[12], m[14], m[13]};
}

// The side of the window the player may jump over it from now (+1 its +z side, -1 its -z side), or 0 (pl_class.cpp windowCheck,
// emwindow.cpp ChkWindow)
float Side(uint32_t area, const Axes& w, const Input& input)
{
    float facing = Facing(input.player);
    float aheadX = input.x + Ahead * std::sin(facing), aheadZ = input.z + Ahead * std::cos(facing);
    float here = (input.x - w.x) * w.zx + (input.z - w.z) * w.zz, there = (aheadX - w.x) * w.zx + (aheadZ - w.z) * w.zz;
    if ((here >= 0) == (there >= 0) || !Inside(area, aheadX, aheadZ))
    {
        return 0;
    }
    float side = here >= 0 ? 1.0f : -1.0f;
    float across = std::atan2(-side * w.zx, -side * w.zz);
    return std::fabs(std::remainder(facing - across, TwoPi)) <= FacingRange ? side : 0;
}

void End(Ps2Cpu* c, Window& window, int object, uint32_t player, int32_t walls)
{
    window.played.Finish(c, player);
    window.going = false;
    SyncWall(object, window, walls);
}
}

void Reset()
{
    g_windows.fill(Window{});
    g_walls.fill(Wall{});
}

void EnemyThrough(int object)
{
    if (object >= 0 && object < MaxObjects)
    {
        g_walls[static_cast<size_t>(object)].enemyUntil = rd32(Game().frameCounter) + 1;
    }
}

int RoomWindows(WindowView* out, int most)
{
    int n = 0;
    for (int object = 0; object < MaxObjects && n < most; object++)
    {
        uint32_t area = g_windows[static_cast<size_t>(object)].area;
        if (area == 0)
        {
            continue;
        }
        Axes w = WindowAxes(static_cast<uint32_t>(object));
        float out400 = static_cast<float>(Field(area, 18)) / 10.0f;
        WindowView& v = out[n++];
        v = {.object = object, .x = w.x, .z = w.z, .y = w.y, .facing = std::atan2(w.zx, w.zz),
             .halfWidth = static_cast<float>(Field(area, 21)) / 10.0f, .passable = true};
        for (int side = 0; side < 2; side++)
        {
            float k = side == 0 ? -out400 : out400;
            v.sideX[side] = w.x + k * w.zx;
            v.sideZ[side] = w.z + k * w.zz;
        }
    }
    return n;
}

bool Holding()
{
    return std::any_of(g_windows.begin(), g_windows.end(), [](const Window& window) { return window.going && window.frame < window.freeFrom; });
}

void Area(Ps2Cpu* c, uint32_t area, const Input& input)
{
    int object = Field(area, 13), count = Field(area, 17);
    if (object < 0 || object >= MaxObjects || count < 2 || count > MaxSamples || Field(area, 16) < 1)
    {
        return;
    }
    Window& window = g_windows[static_cast<size_t>(object)];
    window.area = area;
    SyncWall(object, window, Field(area, 41));
    if (!ForPlayersBody(area, WomanMark, input.player))
    {
        return;     // (the other body's area: the same window, its view for the enemies all the same)
    }
    const Layout& game = Game();
    uint32_t player = input.player;
    int32_t walls = Field(area, 41);
    if (!window.going && input.action && !AnyHolding())
    {
        Axes w = WindowAxes(static_cast<uint32_t>(object));
        float side = Side(area, w, input);
        if (side == 0)
        {
            return;
        }
        // fanceOn, pl_R1_Fance: the motion base set at PlFancePos (Field 18 mm out from the window on his side), facing across it
        float out = static_cast<float>(Field(area, 18)) / 10.0f;
        window = Window{.area = area,
                        .going = true,
                        .frame = 0,
                        .easing = Field(area, 19),
                        .freeFrom = Field(area, 20),
                        .baseX = w.x + side * out * w.zx,
                        .baseZ = w.z + side * out * w.zz,
                        .baseFacing = std::atan2(-side * w.zx, -side * w.zz),
                        .travelX = Travel(area, 0, 0),
                        .travelZ = Travel(area, 0, 1)};
        SyncWall(object, window, walls);  // the window's wall out of his way while he's over it
        if (HasMotions(Character(player)))
        {
            window.played.Start(c, player, static_cast<uint16_t>(Field(area, 14)));
        }
        if (Logging())
        {
            fprintf(stderr, "re4 windows: object %d, the player jumping over it from its %s side%s\n", object, side > 0 ? "+z" : "-z",
                    window.played.playing ? ", playing the jump" : "");
        }
        return;
    }
    if (!window.going)
    {
        return;
    }
    // Once he may move again, moving ends it (the game starts the player's own motion: it's no longer the jump's)
    if (window.played.playing && !window.played.Still(player))
    {
        window.played.playing = false;
        End(c, window, object, player, walls);
        return;
    }
    window.frame++;
    for (int field : {39, 40})
    {
        if (window.frame == SoundFrame(Field(area, field)))
        {
            float place[2] = {ReadFloat(player + game.playerX), ReadFloat(player + game.playerZ)};
            PlaySound(Field(area, field), place);      // his feet (pl_R1_Fance, frames 27.7 and 29.7)
        }
    }
    float tx = Travel(area, window.frame, 0), tz = Travel(area, window.frame, 1);
    float dx = (tx - window.travelX) / 10.0f, dz = (tz - window.travelZ) / 10.0f;
    window.travelX = tx;
    window.travelZ = tz;
    // the travel since the frame before, turned by his facing (MotionGetSpeed then the model's matrix: x cos + z sin, -x sin + z cos)
    float facing = Facing(player), s = std::sin(facing), co = std::cos(facing);
    float mx = dx * co + dz * s, mz = -dx * s + dz * co;
    float x = ReadFloat(player + game.playerX), z = ReadFloat(player + game.playerZ);
    if (window.easing > 0)
    {
        // cMotBase::move: the base moved by the travel, he a 1/n of the way to it and turned toward its facing by up to pi/n
        window.baseX += mx;
        window.baseZ += mz;
        float n = static_cast<float>(window.easing);
        x += (window.baseX - x) / n;
        z += (window.baseZ - z) / n;
        float d = std::remainder(window.baseFacing - facing, TwoPi), most = TwoPi / 2.0f / n;
        SetFacing(player, facing + std::clamp(d, -most, most));
        window.easing--;
    }
    else
    {
        x += mx;          // MotionAddSpeed
        z += mz;
    }
    WriteFloat(player + game.playerX, x);
    WriteFloat(player + game.playerZ, z);
    if (window.frame >= Field(area, 15))
    {
        End(c, window, object, player, walls);
        if (Logging())
        {
            fprintf(stderr, "re4 windows: object %d, over\n", object);
        }
    }
}
}
