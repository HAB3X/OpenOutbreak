// Resident Evil 4's lever switches in Outbreak (re4_objects.h): pulled down and pushed up again by the player as RE4's cEmSwitch
// is (emswitch.cpp), its handle turning on its own and a flag of the Studio's rules set while it's down
#include "re4_objects_parts.h"

#include "ps2/recomp.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace Re4Objects::Levers
{
namespace
{
using namespace Parts;

// A lever's area (tools/bh_studio.py's LEVER_MARK and the fields after it): 13 the lever's object (its base), 14 its handle's
// object, 15 the flag set while it's down (0 none), 16 its mode (SpringsBack: it swings back open once down), 17 the handle's
// turn down and 18 its step a frame (radians, floats), 19 the reach and 20 the height test (mm), 21 and 22 the facing and front
// ranges (radians, floats), 40 its sound (a sound word)
constexpr int SpringsBack = 3;           // emswitch.cpp's Mode 3 (setAutoOpen)

// cEmSwitch's Status: 0 moving, 1 open (up), 2 closed (down)
enum class Status
{
    Moving,
    Open,
    Closed
};

struct Lever
{
    bool known = false;         // its handle's matrix read from the game's table
    bool moved = false;         // turned from it (then written every frame: the game writes it again now and then)
    float m[16] = {};           // the handle's matrix as placed (up)
    Status status = Status::Open;   // SetEmSwitch: Status 1
    bool closing = false;       // which way it's moving (emSwitch_R1_Close, else emSwitch_R1_Open)
    float turn = 0;             // the handle's turn about its x (parts 1's ang.x)
};

std::array<Lever, MaxObjects> g_levers;

float FloatField(uint32_t area, int number)
{
    uint32_t w = static_cast<uint32_t>(Field(area, number));
    float f;
    std::memcpy(&f, &w, 4);
    return f;
}

// The handle's matrix turned about its own x by `turn`: RotMatrix about x takes y to (0, cos, sin), so the y row becomes
// y cos + z sin and the z row -y sin + z cos
void Pose(uint32_t handle, const Lever& lever)
{
    float c = std::cos(lever.turn), s = std::sin(lever.turn);
    float out[16];
    std::memcpy(out, lever.m, sizeof(out));
    for (int k = 0; k < 3; k++)
    {
        out[4 + k] = c * lever.m[4 + k] + s * lever.m[8 + k];
        out[8 + k] = -s * lever.m[4 + k] + c * lever.m[8 + k];
    }
    WriteMatrix(handle, out);
}

// The turn from facing `facing` to the direction from (ax, az) to (bx, bz), the short way round (sub2.cpp's Muku unclamped)
float TurnToward(float ax, float az, float bx, float bz, float facing) { return std::remainder(std::atan2(bx - ax, bz - az) - facing, TwoPi); }

// emSwitchOperationActEvtCk: the player within the reach across, his feet's height + 1000 mm within 1000 mm of the lever's, facing
// it within the facing range and in front of it within the front range of its facing
bool CanUse(uint32_t area, const Lever& lever, const Input& input)
{
    float x = lever.m[12], y = lever.m[13], z = lever.m[14];
    float reach = static_cast<float>(Field(area, 19)) / 10.0f, height = static_cast<float>(Field(area, 20)) / 10.0f;
    float dx = x - input.x, dz = z - input.z;
    if (dx * dx + dz * dz > reach * reach)
    {
        return false;
    }
    if (std::fabs(y - (ReadFloat(input.player + Game().playerY) + height)) > height)
    {
        return false;
    }
    if (std::fabs(TurnToward(input.x, input.z, x, z, Facing(input.player))) > FloatField(area, 21))
    {
        return false;
    }
    float facing = std::atan2(lever.m[8], lever.m[10]);
    return std::fabs(TurnToward(x, z, input.x, input.z, facing)) <= FloatField(area, 22);
}

// setClose and setOpen: moving, its sound as it starts (the routines' r_no_2 0)
void Start(uint32_t area, Lever& lever, bool closing)
{
    lever.status = Status::Moving;
    lever.closing = closing;
    float place[2] = {lever.m[12], lever.m[14]};
    PlaySound(Field(area, 40), place);
}
}

void Reset() { g_levers.fill(Lever{}); }

void Area(Ps2Cpu*, uint32_t area, const Input& input)
{
    int object = Field(area, 13), handle = Field(area, 14);
    if (object < 0 || object >= MaxObjects || handle < 0 || handle >= MaxObjects)
    {
        return;
    }
    Lever& lever = g_levers[static_cast<size_t>(object)];
    if (!lever.known)
    {
        ReadMatrix(static_cast<uint32_t>(handle), lever.m);
        lever.known = true;
    }
    int flag = Field(area, 15);
    if (lever.status != Status::Moving)
    {
        // emSwitch_R1_Set: at rest, the action key pulls it down (Status 2 opens it again)
        if (input.action && !AnyHolding() && CanUse(area, lever, input))
        {
            Start(area, lever, lever.status == Status::Open);
            if (Logging())
            {
                fprintf(stderr, "re4 levers: object %d %s\n", object, lever.closing ? "pulled down" : "pushed up");
            }
        }
    }
    else if (lever.closing)
    {
        // emSwitch_R1_Close: down a step a frame to its turn down, then Status 2 (Mode 3: open again at once)
        lever.turn += FloatField(area, 18);
        if (lever.turn > FloatField(area, 17))
        {
            lever.turn = FloatField(area, 17);
            lever.status = Status::Closed;
            if (flag > 0)
            {
                SetFlag(flag);
            }
            if (Field(area, 16) == SpringsBack)
            {
                Start(area, lever, false);
            }
            if (Logging())
            {
                fprintf(stderr, "re4 levers: object %d down, flag %d set\n", object, flag);
            }
        }
    }
    else
    {
        // emSwitch_R1_Open: up a step a frame to 0, then Status 1; the flag is cleared unless it springs back (pulled once is
        // enough then)
        lever.turn -= FloatField(area, 18);
        if (lever.turn < 0.0f)
        {
            lever.turn = 0.0f;
            lever.status = Status::Open;
            if (flag > 0 && Field(area, 16) != SpringsBack)
            {
                ClearFlag(flag);
            }
            if (Logging())
            {
                fprintf(stderr, "re4 levers: object %d up\n", object);
            }
        }
    }
    if (lever.status == Status::Moving)
    {
        lever.moved = true;
    }
    if (lever.moved)
    {
        Pose(static_cast<uint32_t>(handle), lever);
    }
}
}
