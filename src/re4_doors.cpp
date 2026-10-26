// Resident Evil 4's doors in Outbreak (re4_doors.h)
#include "re4_doors.h"

#include "ps2/recomp.h"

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
// (src/guest_weapons.cpp, src/partner_ai_pad.h: bit 5 the action)
const Layout File1 = {.playMode = 0x3065C2,
                      .areaList = 0x23BD90,
                      .objectMatrices = 0x470BB0,
                      .player = 0x476DD0,
                      .playerX = 0x38,
                      .playerZ = 0x40,
                      .pressed = 0xF78,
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
constexpr int MaxObjects = 256;

const Layout* g_layout = nullptr;

struct Door
{
    bool opening = false;
    bool open = false;
    int frame = 0;
    float sign = 1.0f;
    float closed[16] = {};    // the matrix as the game had it before the door moved
};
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
}

void Use(const Layout& layout) { g_layout = &layout; }

void Frame()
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
        if (!door.opening && !door.open && action && Inside(area, x, z))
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
            door.opening = true;
            door.frame = 0;
            if (Logging())
            {
                fprintf(stderr, "re4 doors: object %d opening, the player on its %s side\n", object, side >= 0 ? "+z" : "-z");
            }
        }
        if (door.opening)
        {
            Pose(static_cast<uint32_t>(object), door, door.sign * Turn(area, door.frame));
            if (door.frame >= Field(area, 14))
            {
                door.opening = false;
                door.open = true;
            }
            door.frame++;
        }
        else if (door.open)
        {
            // held open: the game writes the object's matrix again now and then (measured: an opened door stood closed again
            // a second later), so the open pose is written every frame
            Pose(static_cast<uint32_t>(object), door, door.sign * Turn(area, Field(area, 14)));
        }
    }
}
}
