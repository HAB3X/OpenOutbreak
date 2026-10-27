// Resident Evil 4's doors in Outbreak (re4_doors.h)
#include "re4_doors.h"

#include "ps2/recomp.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace Re4Doors
{
// File 1 (SLPM-65428), each found in the running game (docs/research/interactions.md): the area list's head (0x23BD90 held the
// first area of File 1's bar in every RAM dump taken; the runtime areas as File 2's are, script-ops.md), the object matrices
// (game_005d3f50 draws an object's matrix from 0x470090 + 2848 + 64 * its number; the bar's objects' and an added RE4 crate's
// matrices are there, and a matrix written there turned the object on screen), the player's record and its new presses
// (src/guest_weapons.cpp, src/partner_ai_pad.h: bit 5 the action), the characters' and enemies' records and the room being
// played (src/partner_ai.cpp, src/partner_ai_world.cpp), a character's motion ids, banks and the motion start (game_00578250
// sets an action so: the action table's entry gives the bank and the ids, then game_0055b6d0 with the record, the record's
// +0x514 + 4 x bank, the id and the half, and the id written to +498 + 32 x half; game_00678e60, the characters' set-action,
// calls it with f12 0 and f13 10 x the byte at gp - 23796), the walls file (0x23BD50 held the address of the bar's
// w0010100.bin as loaded, 9400 bytes from its 'HITS', in every RAM dump taken)
const Layout File1 = {.playMode = 0x3065C2,
                      .areaList = 0x23BD90,
                      .objectMatrices = 0x470BB0,
                      .walls = 0x23BD50,
                      .player = 0x476DD0,
                      .playerX = 0x38,
                      .playerZ = 0x40,
                      .characters = 0x476DD0,
                      .characterSize = 0x10E0,
                      .characterCount = 4,
                      .enemies = 0x3FFCA0,
                      .enemySize = 0xD90,
                      .enemyCount = 50,
                      .active = 0x0,
                      .room = 0x1E2,
                      .currentRoom = 0x3065AC,
                      .facing = 0x92,
                      .id = 0x3,
                      .motionIds = 498,
                      .motionBanks = 0x514,
                      .startMotion = 0x55B6D0,
                      .blendScale = static_cast<uint32_t>(-23796),
                      .pressed = 0xF78,
                      .held = 0xF80,
                      .sticks = 0xF98,
                      .actionButton = 0x20};

namespace
{
// The runtime trigger area (script-ops.md: the loader copies the record's quad and heights to +0, its tag to +48, its fields to
// +64; +40 the next; the active byte at +60)
constexpr uint32_t AreaNext = 40, AreaTag = 48, AreaActive = 60, AreaFields = 64;
constexpr uint8_t ScriptZone = 12;
// tools/bh_studio.py's DOOR_MARK and the fields after it
constexpr uint32_t Mark = 0x52453444;
constexpr int MaxSamples = 50;
// the walls file (tools/bh_collision.py): its size at +4, where the triangles' -1, -1 begin at +36; 56 byte triangles, each a flag
// word and three corners (x, y, z floats) from +4
constexpr uint32_t WallsMagic = 0x53544948, Triangle = 56;
constexpr float Parked = -10000.0f;    // tools/bh_studio.py's DOOR_PARKED: where a wall that isn't there yet stands
constexpr int MaxObjects = 256;

const Layout* g_layout = nullptr;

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
    bool kevin = false;       // Kevin opened it: he's being stepped to it while it opens
    uint16_t kevinMotions[2] = {};  // his lower and upper body motions before the door's, played again when it's open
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
// re4_player_motion.py's KEVIN_DOOR_MOTION, in bank 2: the bank of every motion his action table names)
constexpr uint8_t Kevin = 0;
constexpr uint32_t DoorMotion = 120, DoorMotionBank = 2;
constexpr float StandFront = 44.04f;       // 440.4 mm
constexpr float StepRate = 0.1f;
constexpr float TurnStep = 3.14159265f / 16.0f;
std::array<Door, MaxObjects> g_doors;
uint32_t g_room = 0;          // the area list's head the doors are of (a new room: all closed again)

bool Logging()
{
    static const bool on = std::getenv("BH_RE4_DOORS_LOG") != nullptr;
    return on;
}

float ReadFloat(uint32_t at)
{
    uint32_t w = rd32(at);
    float f;
    std::memcpy(&f, &w, 4);
    return f;
}

void WriteFloat(uint32_t at, float f)
{
    uint32_t w;
    std::memcpy(&w, &f, 4);
    wr32(at, w);
}

int32_t Field(uint32_t area, int number) { return static_cast<int32_t>(rd32(area + AreaFields + 4 * (number - 12))); }

// Whether (x, z) is inside the area's quad (its corners in order, either way round)
bool Inside(uint32_t area, float x, float z)
{
    float px[4], pz[4];
    for (int i = 0; i < 4; i++)
    {
        px[i] = static_cast<float>(static_cast<int32_t>(rd32(area + 8 * i)));
        pz[i] = static_cast<float>(static_cast<int32_t>(rd32(area + 8 * i + 4)));
    }
    int positive = 0, negative = 0;
    for (int i = 0; i < 4; i++)
    {
        int j = (i + 1) % 4;
        float cross = (px[j] - px[i]) * (z - pz[i]) - (pz[j] - pz[i]) * (x - px[i]);
        positive += cross > 0;
        negative += cross < 0;
    }
    return positive == 0 || negative == 0;
}

// The door's turn (radians) at `frame` of its motion: the area's samples, every `step` frames and the last at `last`, two
// 16-bit turns (1/65536ths of a turn) to a field from field 17, straight lines between them
float Turn(uint32_t area, int frame)
{
    int last = Field(area, 14), step = Field(area, 15), count = Field(area, 16);
    auto sample = [&](int i) {
        uint32_t word = static_cast<uint32_t>(Field(area, 17 + i / 2));
        int16_t half = static_cast<int16_t>(i % 2 ? word >> 16 : word & 0xFFFF);
        return half * (2.0f * 3.14159265f / 65536.0f);
    };
    if (frame >= last)
    {
        return sample(count - 1);
    }
    int i = frame / step;
    int next = i + 1 < count - 1 ? (i + 1) * step : last;
    float t = static_cast<float>(frame - i * step) / static_cast<float>(next - i * step);
    return sample(i) + (sample(i + 1) - sample(i)) * t;
}

// The door's wall triangles, `first` counted from the end of the walls file (field 41), set `set` (0 closed, 1 and 2 open) of 4,
// moved up or down by `by` (to stand at the door's foot or to park below the room)
void MoveWalls(int32_t first, int set, float by)
{
    uint32_t walls = rd32(g_layout->walls);
    if (walls == 0 || rd32(walls) != WallsMagic)
    {
        return;
    }
    uint32_t size = rd32(walls + 4), data = rd32(walls + 36);
    int32_t count = static_cast<int32_t>((size - data - 8) / Triangle);
    int32_t at = count - first + 4 * set;
    if (first < 12 || at < 0 || at + 4 > count)
    {
        return;
    }
    for (int t = 0; t < 4; t++)
    {
        uint32_t tri = walls + data + 8 + Triangle * static_cast<uint32_t>(at + t);
        for (int v = 0; v < 3; v++)
        {
            WriteFloat(tri + 4 + 12 * v + 4, ReadFloat(tri + 4 + 12 * v + 4) + by);
        }
    }
}

// Whether a character or an enemy in this room stands near the open door's swing (RE4's NEAR_CK, across and in front or behind the
// closed leaf's middle; the height isn't checked: Outbreak's record y isn't read here)
// The leaf's width: the area's second corner is the free end's front, its third the hinge's front (tools/bh_studio.py)
float LeafWidth(uint32_t area)
{
    float ax = static_cast<float>(static_cast<int32_t>(rd32(area + 8))), az = static_cast<float>(static_cast<int32_t>(rd32(area + 12)));
    float bx = static_cast<float>(static_cast<int32_t>(rd32(area + 16))), bz = static_cast<float>(static_cast<int32_t>(rd32(area + 20)));
    return std::sqrt((bx - ax) * (bx - ax) + (bz - az) * (bz - az));
}

bool AnyoneNear(uint32_t area, const Door& door)
{
    float width = LeafWidth(area);
    const float* m = door.closed;
    float middleX = m[12] - 0.5f * width * m[0], middleZ = m[14] - 0.5f * width * m[2];
    auto near = [&](uint32_t record) {
        if (rd8(record + g_layout->active) == 0 || static_cast<int16_t>(rd16(record + g_layout->room)) != static_cast<int16_t>(rd16(g_layout->currentRoom)))
        {
            return false;
        }
        float dx = ReadFloat(record + g_layout->playerX) - middleX, dz = ReadFloat(record + g_layout->playerZ) - middleZ;
        float across = dx * m[0] + dz * m[2], front = dx * m[8] + dz * m[10];
        return std::fabs(across) <= 0.5f * width + NearAcross && std::fabs(front) <= NearFront;
    };
    for (uint32_t n = 0; n < g_layout->characterCount; n++)
    {
        if (near(g_layout->characters + g_layout->characterSize * n))
        {
            return true;
        }
    }
    for (uint32_t n = 0; n < g_layout->enemyCount; n++)
    {
        if (near(g_layout->enemies + g_layout->enemySize * n))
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
    uint32_t at = g_layout->objectMatrices + 64 * object;
    for (int k = 0; k < 16; k++)
    {
        WriteFloat(at + 4 * k, out[k]);
    }
}

// The game's motion start for both halves of the character's body (game_00578250's call, game_00678e60's floats)
void StartMotion(Ps2Cpu* c, uint32_t record, uint32_t bank, const uint16_t (&motions)[2])
{
    float blend = 10.0f * static_cast<float>(rd8(c->r[28].uw[0] + g_layout->blendScale));
    for (uint32_t half = 0; half < 2; half++)
    {
        uint16_t motion = motions[half];
        c->r[4].sd[0] = static_cast<int32_t>(record);
        c->r[5].sd[0] = static_cast<int32_t>(rd32(record + g_layout->motionBanks + 4 * bank));
        c->r[6].sd[0] = static_cast<int32_t>(motion);
        c->r[7].sd[0] = static_cast<int32_t>(half);
        c->f[12].f = 0.0f;
        c->f[13].f = blend;
        ps2_call(c, g_layout->startMotion);
        wr16(record + g_layout->motionIds + 32 * half, motion);
    }
}

// The player stepped and turned toward where Leon stands to open the door (plemDoorOpen's r_no_2 1)
void StepToDoor(uint32_t player, const Door& door)
{
    float x = ReadFloat(player + g_layout->playerX), z = ReadFloat(player + g_layout->playerZ);
    WriteFloat(player + g_layout->playerX, x + (door.standX - x) * StepRate);
    WriteFloat(player + g_layout->playerZ, z + (door.standZ - z) * StepRate);
    float facing = static_cast<float>(rd16(player + g_layout->facing)) * (2.0f * 3.14159265f / 65536.0f);
    float d = std::remainder(door.standFacing - facing, 2.0f * 3.14159265f);
    facing += std::fabs(d) < TurnStep ? d : (d > 0 ? TurnStep : -TurnStep);
    wr16(player + g_layout->facing, static_cast<uint16_t>(static_cast<int32_t>(std::lround(facing * 65536.0f / (2.0f * 3.14159265f))) & 0xFFFF));
}
}

void Use(const Layout& layout) { g_layout = &layout; }

void ControlStep(Ps2Cpu* c, Ps2Function original)
{
    uint32_t record = c->r[4].uw[0];
    bool opening = g_layout != nullptr && record == g_layout->player && rd8(g_layout->playMode) == 0 &&
                   std::any_of(g_doors.begin(), g_doors.end(), [](const Door& door) { return door.state == State::Opening; });
    if (opening)
    {
        // a stick centred as the game has it with none pushed (measured: 0xC0000000 then 0; the keyboard's walk pushes the left)
        wr32(record + g_layout->pressed, 0);
        wr32(record + g_layout->held, 0);
        for (uint32_t stick = 0; stick < 2; stick++)
        {
            wr32(record + g_layout->sticks + 8 * stick, 0xC0000000u);
            wr32(record + g_layout->sticks + 8 * stick + 4, 0);
        }
    }
    original(c);
}

void Frame(Ps2Cpu* c)
{
    if (g_layout == nullptr || rd8(g_layout->playMode) != 0)
    {
        return;
    }
    uint32_t head = rd32(g_layout->areaList);
    if (head != g_room)
    {
        g_doors.fill(Door{});
        g_room = head;
    }
    uint32_t player = g_layout->player;
    float x = ReadFloat(player + g_layout->playerX), z = ReadFloat(player + g_layout->playerZ);
    bool action = (rd32(player + g_layout->pressed) & g_layout->actionButton) != 0;
    int guard = 0;
    for (uint32_t area = head; area != 0 && guard < 512; area = rd32(area + AreaNext), guard++)
    {
        if ((rd8(area + AreaTag) & 0x7F) != ScriptZone || static_cast<uint32_t>(Field(area, 12)) != Mark)
        {
            continue;
        }
        int object = Field(area, 13), count = Field(area, 16);
        if (object < 0 || object >= MaxObjects || count < 2 || count > MaxSamples || Field(area, 15) < 1)
        {
            continue;
        }
        Door& door = g_doors[static_cast<size_t>(object)];
        int32_t walls = Field(area, 41);
        if (door.state == State::Closed && action && Inside(area, x, z))
        {
            uint32_t at = g_layout->objectMatrices + 64 * static_cast<uint32_t>(object);
            for (int k = 0; k < 16; k++)
            {
                door.closed[k] = ReadFloat(at + 4 * k);
            }
            // away from the player: the motion's turn as it is when the player stands on the door's +z side, mirrored on the
            // other (RE4 mirrors the same motion by the side the door is opened from: emdoor.cpp's setOpen2)
            float side = (x - door.closed[12]) * door.closed[8] + (z - door.closed[14]) * door.closed[10];
            door.sign = side >= 0 ? 1.0f : -1.0f;
            door.state = State::Opening;
            door.frame = 0;
            // the closed leaf's wall parked, the open leaf's (on the side it swings to) stood at the door's foot
            float foot = door.closed[13];
            MoveWalls(walls, 0, Parked - foot);
            MoveWalls(walls, door.sign > 0 ? 1 : 2, foot - Parked);
            // Kevin plays Leon's motion, standing where Leon would: the middle of the leaf, StandFront on his side, facing it
            door.kevin = rd8(player + g_layout->id) == Kevin;
            if (door.kevin)
            {
                float width = LeafWidth(area);
                float front = door.sign * StandFront;
                door.standX = door.closed[12] - 0.5f * width * door.closed[0] + front * door.closed[8];
                door.standZ = door.closed[14] - 0.5f * width * door.closed[2] + front * door.closed[10];
                // facing (sin, cos) of it over x and z: toward the door, against the side's z axis
                door.standFacing = std::atan2(-door.sign * door.closed[8], -door.sign * door.closed[10]);
                for (uint32_t half = 0; half < 2; half++)
                {
                    door.kevinMotions[half] = rd16(player + g_layout->motionIds + 32 * half);
                }
                StartMotion(c, player, DoorMotionBank, {DoorMotion, DoorMotion});
            }
            if (Logging())
            {
                fprintf(stderr, "re4 doors: object %d opening, the player on its %s side%s\n", object, side >= 0 ? "+z" : "-z",
                        door.kevin ? ", Kevin playing the door motion" : "");
            }
        }
        switch (door.state)
        {
        case State::Closed:
            break;
        case State::Opening:
            // Kevin is let go when his motion is no longer the door's (he was made to move, or was hit)
            door.kevin = door.kevin && rd16(player + g_layout->motionIds) == DoorMotion;
            if (door.kevin)
            {
                StepToDoor(player, door);
            }
            door.turn = door.sign * Turn(area, door.frame);
            if (door.frame >= Field(area, 14))
            {
                door.state = State::Open;
                if (door.kevin)
                {
                    StartMotion(c, player, DoorMotionBank, door.kevinMotions);   // the game doesn't start his own again
                    door.kevin = false;
                }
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
}
