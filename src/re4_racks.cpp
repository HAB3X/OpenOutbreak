// Resident Evil 4's racks in Outbreak (re4_objects.h): shelves, boxes, the armour and statues the player pushes as Leon does
#include "re4_objects_parts.h"

#include "ps2/recomp.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace Re4Objects::Racks
{
namespace
{
using namespace Parts;

// A rack's area (tools/bh_studio.py's RACK_MARKS, one a body, and the fields after it): 13 the object, 14 the player's first push
// motion (Leon's or Ada's, then the others in Motion's order), 15 and 16 its half width and depth (mm), 17 the frames between
// travel samples (its low byte) and the count of the rack's own samples (the next), 18 the four motions' last frames (a byte
// each), 19 the reach and the enemy check's length (mm, 16 bits each), from 20 the four motions' travel samples one after
// another (x and z mm, 16 bits each), then the rack's own z while it's pushed (mm, 16 bits each; none: the push's z), 40 the push's sound (a sound word), 41 its 8 wall triangles (its box's sides, in every cell of the grid)
enum Motion
{
    Hold,
    Push,
    Release,
    Stuck,
    Motions
};
constexpr int WallCount = 8;
constexpr int MaxSamples = 20;       // fields 20 to 39 (the sound in 40)

// How near a character comes to a wall in Outbreak, which RE4's catchCheck has as Leon's own collision box against the rack's
// (At_em_rect_rect_ck): measured in the bar, Kevin walking into a shelf's side at z 13270 stopped at 13220
// (docs/research/interactions.md)
constexpr float BodyRadius = 50.0f;
// pl_push.cpp's walls test is at 100 mm over the rack's foot (scrHitCheckSub's v0.y); its enemy test 400 mm past its front
// (emSandCheck's len = h + 400)
constexpr float WallTestHeight = 10.0f;
constexpr float SandAhead = 40.0f;
// plAdjust: the player turned toward the pushed side by up to pi/12 a frame
constexpr float AdjustStep = TwoPi / 24.0f;

enum class Phase
{
    Idle,
    Hold,
    Push,
    Stuck,
    Release
};

struct Rack
{
    bool known = false;        // its matrix read from the game's table (it's written every frame once it has moved)
    bool moved = false;
    float m[16] = {};
    Phase phase = Phase::Idle;
    int frame = 0;
    float pushFacing = 0;      // the facing the rack is pushed toward (and the player turned to)
    float travelX = 0, travelZ = 0;   // the player's motion's travel at the frame before (mm)
    PlayerMotion played;
};

std::array<Rack, MaxObjects> g_racks;

int Last(uint32_t area, int motion) { return (static_cast<uint32_t>(Field(area, 18)) >> (8 * motion)) & 0xFF; }

int Step(uint32_t area) { return Field(area, 17) & 0xFF; }
int RackCount(uint32_t area) { return (Field(area, 17) >> 8) & 0xFF; }

int Count(uint32_t area, int motion)
{
    int step = Step(area);
    return (Last(area, motion) + step - 1) / step + 1;    // frames 0, step, ... below the last, and the last
}

// The motion's travel (mm) at `frame`: its x or z (`axis` 0 or 1)
float Travel(uint32_t area, int motion, int frame, int axis)
{
    int first = 0;
    for (int k = 0; k < motion; k++)
    {
        first += Count(area, k);
    }
    return Sampled(frame, Last(area, motion), Step(area), Count(area, motion),
                   [&](int i) { return static_cast<float>(Half(area, 20, 2 * (first + i) + axis)); });
}

// The rack's own travel ahead (mm) at `frame` of the push: pl_R1_ObjPush plays the rack's motion with the player's, each moved
// by its own; Leon's push goes with the rack's frame by frame (its z is the rack's), Ada's sways back and forth on the way
float RackTravel(uint32_t area, int frame)
{
    int count = RackCount(area);
    if (count == 0)
    {
        return Travel(area, Push, frame, 1);
    }
    int players = 0;
    for (int k = 0; k < Motions; k++)
    {
        players += Count(area, k);
    }
    return Sampled(frame, Last(area, Push), Step(area), count, [&](int i) { return static_cast<float>(Half(area, 20, 2 * players + i)); });
}

// The rack's facing (radians, of its z axis) and its place
float RackFacing(const Rack& rack) { return std::atan2(rack.m[8], rack.m[10]); }

// (x, z) of the room point in the rack's own frame (its rows made unit length: a rack can be scaled)
void Local(const Rack& rack, float x, float z, float& lx, float& lz)
{
    float ax = std::sqrt(rack.m[0] * rack.m[0] + rack.m[2] * rack.m[2]), az = std::sqrt(rack.m[8] * rack.m[8] + rack.m[10] * rack.m[10]);
    float dx = x - rack.m[12], dz = z - rack.m[14];
    lx = (dx * rack.m[0] + dz * rack.m[2]) / std::max(ax, 1e-6f);
    lz = (dx * rack.m[8] + dz * rack.m[10]) / std::max(az, 1e-6f);
}

// catchCheck: the player, moved by the reach toward where he faces, touching the rack's box, and the side he stands on (0 its +z,
// 1 its -x, 2 its -z, 3 its +x; -1 none: by a corner)
int CatchSide(uint32_t area, const Rack& rack, const Input& input)
{
    float hx = static_cast<float>(Field(area, 15)) / 10.0f, hz = static_cast<float>(Field(area, 16)) / 10.0f;
    float reach = static_cast<float>(Half(area, 19, 0)) / 10.0f;
    float facing = Facing(input.player);
    float lx, lz;
    Local(rack, input.x + reach * std::sin(facing), input.z + reach * std::cos(facing), lx, lz);
    if (std::fabs(lx) > hx + BodyRadius || std::fabs(lz) > hz + BodyRadius)
    {
        return -1;
    }
    Local(rack, input.x, input.z, lx, lz);
    if (std::fabs(lz) < hz && lx > hx)
    {
        return 3;
    }
    if (std::fabs(lz) < hz && lx < -hx)
    {
        return 1;
    }
    if (std::fabs(lx) < hx && lz > hz)
    {
        return 0;
    }
    if (std::fabs(lx) < hx && lz < -hz)
    {
        return 2;
    }
    return -1;
}

// The player moved by his motion's travel since the frame before, turned by his facing (MotionAddSpeed)
void MovePlayer(uint32_t area, Rack& rack, int motion, uint32_t player)
{
    const Layout& game = Game();
    float tx = Travel(area, motion, rack.frame, 0), tz = Travel(area, motion, rack.frame, 1);
    float dx = (tx - rack.travelX) / 10.0f, dz = (tz - rack.travelZ) / 10.0f;
    rack.travelX = tx;
    rack.travelZ = tz;
    float facing = Facing(player), s = std::sin(facing), c = std::cos(facing);
    WriteFloat(player + game.playerX, ReadFloat(player + game.playerX) + dx * c + dz * s);
    WriteFloat(player + game.playerZ, ReadFloat(player + game.playerZ) - dx * s + dz * c);
}

// The rack's half width and depth across and along the push (getWHY: its sides as seen from the pushed one)
void PushSize(uint32_t area, const Rack& rack, float& w, float& h)
{
    float hx = static_cast<float>(Field(area, 15)) / 10.0f, hz = static_cast<float>(Field(area, 16)) / 10.0f;
    float across = std::fabs(std::remainder(rack.pushFacing - RackFacing(rack), TwoPi / 2.0f));
    bool sideways = std::fabs(across - TwoPi / 4.0f) < TwoPi / 8.0f;
    w = sideways ? hz : hx;
    h = sideways ? hx : hz;
}

// Whether the rack moved by (dx, dz) would be blocked (scrHitCheck): its front or a side crossing a wall of the room, or an enemy
// caught between it and a wall ahead (emSandCheck: a wall within its half depth and the enemy check's length of its sides' lines,
// and an enemy 400 mm past its front)
bool Blocked(uint32_t area, const Rack& rack, float dx, float dz, int32_t walls)
{
    float w, h;
    PushSize(area, rack, w, h);
    float s = std::sin(rack.pushFacing), c = std::cos(rack.pushFacing);
    auto at = [&](float across, float ahead, float& x, float& z) {      // a point in the push's frame, the rack moved
        x = rack.m[12] + dx + across * c + ahead * s;
        z = rack.m[14] + dz - across * s + ahead * c;
    };
    float y = rack.m[13] + WallTestHeight;
    float lx, lz, rx, rz, blx, blz, brx, brz;
    at(-w, h, lx, lz);
    at(w, h, rx, rz);
    at(-w, -h, blx, blz);
    at(w, -h, brx, brz);
    if (WallBetween(lx, lz, rx, rz, y, walls, WallCount) || WallBetween(blx, blz, lx, lz, y, walls, WallCount) ||
        WallBetween(brx, brz, rx, rz, y, walls, WallCount))
    {
        return true;
    }
    float sand = static_cast<float>(Half(area, 19, 1)) / 10.0f;
    float lfx, lfz, rfx, rfz;
    at(-w, h + sand, lfx, lfz);
    at(w, h + sand, rfx, rfz);
    if (!WallBetween(lx, lz, lfx, lfz, y, walls, WallCount) && !WallBetween(rx, rz, rfx, rfz, y, walls, WallCount))
    {
        return false;
    }
    const Layout& game = Game();
    bool caught = false;
    EachBody([&](uint32_t record, bool character) {
        if (character)
        {
            return;
        }
        float ex = ReadFloat(record + game.playerX) - rack.m[12] - dx, ez = ReadFloat(record + game.playerZ) - rack.m[14] - dz;
        float across = ex * c - ez * s, ahead = ex * s + ez * c;
        caught = caught || (std::fabs(across) <= w + BodyRadius && std::fabs(ahead - (h + SandAhead)) <= BodyRadius);
    });
    return caught;
}

void Play(Ps2Cpu* c, uint32_t area, Rack& rack, uint32_t player, int motion, Phase phase)
{
    if (motion == Push)
    {
        float place[2] = {rack.m[12], rack.m[14]};
        PlaySound(Field(area, 40), place);      // the push's sound each time it starts (pl_R1_ObjPush's SE 0x55)
    }
    rack.phase = phase;
    rack.frame = 0;
    rack.travelX = Travel(area, motion, 0, 0);
    rack.travelZ = Travel(area, motion, 0, 1);
    if (HasMotions(Character(player)))
    {
        uint16_t saved[2] = {rack.played.saved[0], rack.played.saved[1]};
        bool playing = rack.played.playing;
        rack.played.Start(c, player, static_cast<uint16_t>(Field(area, 14) + motion));
        if (playing)
        {
            rack.played.saved[0] = saved[0];     // his own motions, from before the first of the push's
            rack.played.saved[1] = saved[1];
        }
    }
}

void Done(Ps2Cpu* c, Rack& rack, uint32_t player)
{
    rack.played.Finish(c, player);
    rack.phase = Phase::Idle;
}
}

void Reset() { g_racks.fill(Rack{}); }

void EachRack(void (*visit)(int object, float x, float y, float z, void* context), void* context)
{
    for (int object = 0; object < MaxObjects; object++)
    {
        const Rack& rack = g_racks[static_cast<size_t>(object)];
        if (rack.known)
        {
            visit(object, rack.m[12], rack.m[13], rack.m[14], context);
        }
    }
}

void Sink(int object, float by)
{
    if (object < 0 || object >= MaxObjects || !g_racks[static_cast<size_t>(object)].known)
    {
        return;
    }
    Rack& rack = g_racks[static_cast<size_t>(object)];
    rack.m[13] -= by;
    rack.moved = true;        // (written every frame from here on, as a pushed one is)
}

bool Holding()
{
    return std::any_of(g_racks.begin(), g_racks.end(), [](const Rack& rack) { return rack.phase != Phase::Idle; });
}

void Area(Ps2Cpu* c, uint32_t area, const Input& input)
{
    int object = Field(area, 13);
    if (object < 0 || object >= MaxObjects || Step(area) < 1 || !ForPlayersBody(area, WomanMark, input.player))
    {
        return;
    }
    int samples = (RackCount(area) + 1) / 2;
    for (int k = 0; k < Motions; k++)
    {
        samples += Last(area, k) > 0 ? Count(area, k) : MaxSamples + 1;
    }
    if (samples > MaxSamples)
    {
        return;
    }
    Rack& rack = g_racks[static_cast<size_t>(object)];
    if (!rack.known)
    {
        ReadMatrix(static_cast<uint32_t>(object), rack.m);
        rack.known = true;
    }
    uint32_t player = input.player;
    int32_t walls = Field(area, 41);
    switch (rack.phase)
    {
    case Phase::Idle:
    {
        int side = input.actionHeld && !AnyHolding() ? CatchSide(area, rack, input) : -1;
        if (side < 0)
        {
            break;
        }
        // plAdjust's facing for each side: the rack's turned by pi, pi/2, 0 or 3 pi/2
        static const float turns[4] = {TwoPi / 2.0f, TwoPi / 4.0f, 0.0f, TwoPi * 0.75f};
        rack.pushFacing = RackFacing(rack) + turns[side];
        Play(c, area, rack, player, Hold, Phase::Hold);
        if (Logging())
        {
            fprintf(stderr, "re4 racks: object %d, the player taking hold on its side %d%s\n", object, side,
                    rack.played.playing ? ", playing the push" : "");
        }
        break;
    }
    case Phase::Hold:
        if (!input.actionHeld)
        {
            Done(c, rack, player);      // let go before taking hold: stood again at once (r_no_2 0x32)
            break;
        }
        rack.frame++;
        MovePlayer(area, rack, Hold, player);
        {
            float facing = Facing(player), d = std::remainder(rack.pushFacing - facing, TwoPi);
            SetFacing(player, facing + std::clamp(d, -AdjustStep, AdjustStep));
        }
        if (rack.frame >= Last(area, Hold))
        {
            Play(c, area, rack, player, Push, Phase::Push);
        }
        break;
    case Phase::Push:
    {
        if (!input.actionHeld)
        {
            Play(c, area, rack, player, Release, Phase::Release);
            break;
        }
        // the rack's motion: its travel straight ahead (it has none across)
        float ahead = (RackTravel(area, rack.frame + 1) - RackTravel(area, rack.frame)) / 10.0f;
        float dx = ahead * std::sin(rack.pushFacing), dz = ahead * std::cos(rack.pushFacing);
        if (Blocked(area, rack, dx, dz, walls))
        {
            Play(c, area, rack, player, Stuck, Phase::Stuck);
            if (Logging())
            {
                fprintf(stderr, "re4 racks: object %d blocked at (%.1f, %.1f)\n", object, rack.m[12], rack.m[14]);
            }
            break;
        }
        rack.m[12] += dx;
        rack.m[14] += dz;
        rack.moved = true;
        ShiftWalls(walls, WallCount, dx, dz);
        rack.frame++;
        MovePlayer(area, rack, Push, player);
        if (rack.frame >= Last(area, Push))
        {
            Play(c, area, rack, player, Push, Phase::Push);      // pushed again (the SE each time round)
        }
        break;
    }
    case Phase::Stuck:
        if (!input.actionHeld)
        {
            Play(c, area, rack, player, Release, Phase::Release);
            break;
        }
        rack.frame++;
        MovePlayer(area, rack, Stuck, player);
        if (rack.frame >= Last(area, Stuck))
        {
            Play(c, area, rack, player, Stuck, Phase::Stuck);
        }
        break;
    case Phase::Release:
        rack.frame++;
        MovePlayer(area, rack, Release, player);
        if (rack.frame >= Last(area, Release))
        {
            Done(c, rack, player);
        }
        break;
    }
    // the game writes the object's matrix again now and then (re4_doors.cpp), so a moved rack's is written every frame
    if (rack.moved)
    {
        WriteMatrix(static_cast<uint32_t>(object), rack.m);
    }
}
}
