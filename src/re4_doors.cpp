// Resident Evil 4's doors in Outbreak (re4_objects.h): swung open by the player as RE4's are by Leon, and shut again
#include "re4_objects_parts.h"

#include "ps2/recomp.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace Re4Objects::Doors
{
namespace
{
using namespace Parts;

// A door's area (tools/bh_studio.py's DOOR_MARK and the fields after it): 13 the object, 14 the motion's last frame, 15 the frames
// between its samples, 16 their count, from 17 its turns (1/65536ths of a turn, two to a field), 41 its walls (closed, open one
// way, open the other: 4 triangles each, the open ones parked below the room)
constexpr int MaxSamples = 50;

// A door's states, as RE4's (emdoor.cpp): closed (Set), opening by hand (Open2), open (Set with the open flag), swinging shut (Close)
enum class State
{
    Closed,
    Opening,
    Open,
    Closing
};

struct Door
{
    State state = State::Closed;
    LeonMotion kevin;         // Kevin opened it: he plays Leon's motion, stepped to the door while it opens
    float standX = 0, standZ = 0, standFacing = 0;
    int frame = 0;
    float sign = 1.0f;
    float turn = 0.0f;        // the turn it stands at
    float closed[16] = {};    // the matrix as the game had it before the door moved
};

// RE4's auto-close (emdoor.cpp emDoorDoorAutoCloseCk, NEAR_CK; emDoor_R1_Close): an open door swings shut when no character
// and no enemy stands within its half width + 150 mm across and 1500 mm in front or behind of its middle (the closed leaf's);
// it closes by 0.3 of what is left of the turn a frame for 20 frames, then stands closed
constexpr float NearAcross = 15.0f, NearFront = 150.0f;    // 150 and 1500 mm, in Outbreak's centimetres
constexpr float CloseRate = 0.3f;
constexpr int CloseFrames = 20;

// Leon opening a door by hand (emdoor.cpp plemDoorOpen): his motion 0x1E, he's moved a tenth of the way a frame to
// (-638.54, 0, +-440.4) mm of the door's closed matrix (the middle of RE4's 1277 mm door, in front on his side) and turned
// toward facing it by up to a sixteenth of a half turn a frame. Kevin's banks have it as motion 120 (tools/guest/
// re4_player_motion.py's KEVIN_DOOR_MOTION)
constexpr uint16_t DoorMotion = 120;
constexpr float StandFront = 44.04f;       // 440.4 mm
constexpr float StepRate = 0.1f;
constexpr float TurnStep = TwoPi / 32.0f;

std::array<Door, MaxObjects> g_doors;

// The door's turn (radians) at `frame` of its motion
float Turn(uint32_t area, int frame)
{
    return Sampled(frame, Field(area, 14), Field(area, 15), Field(area, 16),
                   [&](int i) { return Half(area, 17, i) * (TwoPi / 65536.0f); });
}

// The leaf's width: the area's second corner is the free end's front, its third the hinge's front (tools/bh_studio.py)
float LeafWidth(uint32_t area)
{
    float ax = static_cast<float>(static_cast<int32_t>(rd32(area + 8))), az = static_cast<float>(static_cast<int32_t>(rd32(area + 12)));
    float bx = static_cast<float>(static_cast<int32_t>(rd32(area + 16))), bz = static_cast<float>(static_cast<int32_t>(rd32(area + 20)));
    return std::sqrt((bx - ax) * (bx - ax) + (bz - az) * (bz - az));
}

// Whether a character or an enemy in this room stands near the open door's swing (RE4's NEAR_CK, across and in front or behind the
// closed leaf's middle; the height isn't checked: Outbreak's record y isn't read here)
bool AnyoneNear(uint32_t area, const Door& door)
{
    const Layout& game = Game();
    float width = LeafWidth(area);
    const float* m = door.closed;
    float middleX = m[12] - 0.5f * width * m[0], middleZ = m[14] - 0.5f * width * m[2];
    auto near = [&](uint32_t record) {
        if (rd8(record + game.active) == 0 || static_cast<int16_t>(rd16(record + game.room)) != static_cast<int16_t>(rd16(game.currentRoom)))
        {
            return false;
        }
        float dx = ReadFloat(record + game.playerX) - middleX, dz = ReadFloat(record + game.playerZ) - middleZ;
        float across = dx * m[0] + dz * m[2], front = dx * m[8] + dz * m[10];
        return std::fabs(across) <= 0.5f * width + NearAcross && std::fabs(front) <= NearFront;
    };
    for (uint32_t n = 0; n < game.characterCount; n++)
    {
        if (near(game.characters + game.characterSize * n))
        {
            return true;
        }
    }
    for (uint32_t n = 0; n < game.enemyCount; n++)
    {
        if (near(game.enemies + game.enemySize * n))
        {
            return true;
        }
    }
    return false;
}

// The object's matrix: the closed one turned by `turn` about its own y (its hinge: the door model's origin)
void Pose(uint32_t object, const Door& door, float turn)
{
    float c = std::cos(turn), s = std::sin(turn);
    const float* m = door.closed;
    float out[16];
    std::memcpy(out, m, sizeof(out));
    for (int k = 0; k < 3; k++)
    {
        out[k] = c * m[k] - s * m[8 + k];      // the x row: x cos - z sin
        out[8 + k] = s * m[k] + c * m[8 + k];  // the z row: x sin + z cos
    }
    WriteMatrix(object, out);
}

// The player stepped and turned toward where Leon stands to open the door (plemDoorOpen's r_no_2 1)
void StepToDoor(uint32_t player, const Door& door)
{
    const Layout& game = Game();
    float x = ReadFloat(player + game.playerX), z = ReadFloat(player + game.playerZ);
    WriteFloat(player + game.playerX, x + (door.standX - x) * StepRate);
    WriteFloat(player + game.playerZ, z + (door.standZ - z) * StepRate);
    float facing = Facing(player);
    float d = std::remainder(door.standFacing - facing, TwoPi);
    SetFacing(player, facing + (std::fabs(d) < TurnStep ? d : (d > 0 ? TurnStep : -TurnStep)));
}
}

void Reset() { g_doors.fill(Door{}); }

bool Holding()
{
    return std::any_of(g_doors.begin(), g_doors.end(), [](const Door& door) { return door.state == State::Opening; });
}

void Area(Ps2Cpu* c, uint32_t area, const Input& input)
{
    int object = Field(area, 13), count = Field(area, 16);
    if (object < 0 || object >= MaxObjects || count < 2 || count > MaxSamples || Field(area, 15) < 1)
    {
        return;
    }
    Door& door = g_doors[static_cast<size_t>(object)];
    int32_t walls = Field(area, 41);
    uint32_t player = input.player;
    if (door.state == State::Closed && input.action && !Holding() && !Windows::Holding() && Inside(area, input.x, input.z))
    {
        ReadMatrix(static_cast<uint32_t>(object), door.closed);
        // away from the player: the motion's turn as it is when the player stands on the door's +z side, mirrored on the
        // other (RE4 mirrors the same motion by the side the door is opened from: emdoor.cpp's setOpen2)
        float side = (input.x - door.closed[12]) * door.closed[8] + (input.z - door.closed[14]) * door.closed[10];
        door.sign = side >= 0 ? 1.0f : -1.0f;
        door.state = State::Opening;
        door.frame = 0;
        // the closed leaf's wall parked, the open leaf's (on the side it swings to) stood at the door's foot
        float foot = door.closed[13];
        MoveWalls(walls, 0, Parked - foot);
        MoveWalls(walls, door.sign > 0 ? 1 : 2, foot - Parked);
        // Kevin plays Leon's motion, standing where Leon would: the middle of the leaf, StandFront on his side, facing it
        if (rd8(player + Game().id) == Kevin)
        {
            float width = LeafWidth(area);
            float front = door.sign * StandFront;
            door.standX = door.closed[12] - 0.5f * width * door.closed[0] + front * door.closed[8];
            door.standZ = door.closed[14] - 0.5f * width * door.closed[2] + front * door.closed[10];
            // facing (sin, cos) of it over x and z: toward the door, against the side's z axis
            door.standFacing = std::atan2(-door.sign * door.closed[8], -door.sign * door.closed[10]);
            door.kevin.Start(c, player, DoorMotion);
        }
        if (Logging())
        {
            fprintf(stderr, "re4 doors: object %d opening, the player on its %s side%s\n", object, side >= 0 ? "+z" : "-z",
                    door.kevin.playing ? ", Kevin playing the door motion" : "");
        }
    }
    switch (door.state)
    {
    case State::Closed:
        break;
    case State::Opening:
        // Kevin is let go when his motion is no longer the door's (he was hit)
        door.kevin.playing = door.kevin.Still(player);
        if (door.kevin.playing)
        {
            StepToDoor(player, door);
        }
        door.turn = door.sign * Turn(area, door.frame);
        if (door.frame >= Field(area, 14))
        {
            door.state = State::Open;
            door.kevin.Finish(c, player);
        }
        door.frame++;
        break;
    case State::Open:
        if (!AnyoneNear(area, door))
        {
            door.state = State::Closing;
            door.frame = 0;
            float foot = door.closed[13];
            MoveWalls(walls, door.sign > 0 ? 1 : 2, Parked - foot);
            MoveWalls(walls, 0, foot - Parked);
            if (Logging())
            {
                fprintf(stderr, "re4 doors: object %d closing\n", object);
            }
        }
        break;
    case State::Closing:
        door.turn += (0.0f - door.turn) * CloseRate;
        if (++door.frame >= CloseFrames)
        {
            door.turn = 0.0f;
            door.state = State::Closed;
        }
        break;
    }
    // the game writes the object's matrix again now and then (measured: an opened door stood closed again a second later), so
    // a door that isn't closed has its pose written every frame, and a door that has just closed its closed matrix once more
    if (door.state != State::Closed || door.frame == CloseFrames)
    {
        Pose(static_cast<uint32_t>(object), door, door.turn);
        if (door.state == State::Closed)
        {
            door.frame = 0;
        }
    }
}
}
