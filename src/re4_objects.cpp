// Resident Evil 4's room objects in Outbreak (re4_objects.h): the frame, the player's hold and what the kinds share
#include "re4_objects.h"

#include "original.h"
#include "re4_objects_parts.h"
#include "re4_sound.h"

#include "ps2/recomp.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace Re4Objects
{
// File 1 (SLPM-65428), each found in the running game (docs/research/interactions.md): the area list's head (0x23BD90 held the
// first area of File 1's bar in every RAM dump taken; the runtime areas as File 2's are, script-ops.md), the object matrices
// (game_005d3f50 draws an object's matrix from 0x470090 + 2848 + 64 * its number; the bar's objects' and an added RE4 crate's
// matrices are there, and a matrix written there turned the object on screen), the player's record and its pad (src/
// guest_weapons.cpp, src/partner_ai_pad.h: bit 5 the action; the sticks measured), the characters' and enemies' records and
// the room being played (src/partner_ai.cpp, src/partner_ai_world.cpp), a character's motion ids, banks and the motion start
// (game_00578250 sets an action so: the action table's entry gives the bank and the ids, then game_0055b6d0 with the record,
// the record's +0x514 + 4 x bank, the id and the half, and the id written to +498 + 32 x half; game_00678e60, the characters'
// set-action, calls it with f12 0 and f13 10 x the byte at gp - 23796) and its frame (+484, a float: Kevin's standing motion went
// 16 to 40 in 12 game frames), the walls file (0x3938C0 and +4 point at the bar's w0010100.bin's +40 and first triangle, as the
// ground's pair at 0x3938E0 does: each pair after the file's cell sizes, counts and corner. 0x23BD50, taken first, held the file's
// address only until more was loaded: with an RE4 enemy in the bar it held another file, and the doors' walls stood), the frame counter (src/guest_weapons.cpp's), the cancel key (src/partner_ai_pad.h: cross, run and cancel) and the flag bank (measured: a
// rule FlagOp 0 200 1 set bit 8 of 0x48ADA8, FlagOp 0 203 1 bit 11; with flag 201 poked there, a rule IfFlagAB 201 set 202)
const Layout File1 = {.playMode = 0x3065C2,
                      .areaList = 0x23BD90,
                      .objectMatrices = 0x470BB0,
                      .walls = 0x3938C0,
                      .ground = 0x3938E0,       // (found in the bar's memory: it and +4 point at g0010100.bin's +40 and first triangle)
                      .player = 0x476DD0,
                      .playerX = 0x38,
                      .playerY = 0x3C,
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
                      .character = 0xB98,       // (docs/research/partner-ai.md; measured as the player: George 3, Yoko 6)
                      .motionIds = 498,
                      .motionFrame = 484,
                      .motionBanks = 0x514,
                      .startMotion = 0x55B6D0,
                      .blendScale = static_cast<uint32_t>(-23796),
                      .pressed = 0xF78,
                      .held = 0xF80,
                      .sticks = 0xF98,
                      .actionButton = 0x20,
                      .cancelButton = 0x10,
                      .flags = 0x48AD90,
                      .frameCounter = 0x23BA98};

namespace
{
// The runtime trigger area (script-ops.md: the loader copies the record's quad and heights to +0, its tag to +48, its fields to
// +64; +40 the next)
constexpr uint32_t AreaNext = 40, AreaTag = 48, AreaFields = 64;
constexpr uint8_t ScriptZone = 12;
// the walls file (tools/bh_collision.py): its magic, its size at +4, where the triangles' -1, -1 begin at +36; 56 byte
// triangles, each a flag word and three corners (x, y, z floats) from +4
constexpr uint32_t WallsMagic = 0x53544948, Triangle = 56;

const Layout* g_layout = nullptr;
uint32_t g_room = 0;          // the area list's head the objects are of (a new room: all as they were made)
uint32_t g_held = 0;          // the player's held and new buttons as his pad had them this frame, before ControlStep took them away
uint32_t g_pressed = 0;

// A collision file's triangles: (its triangles' first address, their count), or count 0 when there's no such file
std::pair<uint32_t, int32_t> FileTriangles(uint32_t file)
{
    if (file == 0 || rd32(file) != WallsMagic)
    {
        return {0, 0};
    }
    uint32_t size = rd32(file + 4), data = rd32(file + 36);
    return {file + data + 8, static_cast<int32_t>((size - data - 8) / Triangle)};
}

// A collision file's triangles from where the game keeps its cell table (40 bytes into the file)
constexpr uint32_t FileCells = 40;

std::pair<uint32_t, int32_t> CellTriangles(uint32_t at)
{
    uint32_t cells = rd32(at);
    return cells < FileCells ? std::pair<uint32_t, int32_t>{0, 0} : FileTriangles(cells - FileCells);
}

// The walls file's triangles and the ground file's
std::pair<uint32_t, int32_t> Triangles() { return CellTriangles(g_layout->walls); }
std::pair<uint32_t, int32_t> GroundTriangles() { return CellTriangles(g_layout->ground); }
}

namespace Parts
{
const Layout& Game() { return *g_layout; }

bool AnyHolding() { return Doors::Holding() || Windows::Holding() || Racks::Holding() || Cranks::Holding(); }

void PlaySound(int32_t word, const float* place)
{
    uint32_t w = static_cast<uint32_t>(word);
    uint32_t code = w & 0xFFFF, room = code & 0xFFF;
    if (code == 0)
    {
        return;
    }
    // a room's bank is heard by that room's sound table (its distance curves); Leon's own by none
    char file[16], table[16];
    if (room == 0xFFF)
    {
        std::snprintf(file, sizeof(file), "pl00.snd");
    }
    else
    {
        std::snprintf(file, sizeof(file), "r%03x.snd", room);
        std::snprintf(table, sizeof(table), "r%03x.stb", room);
    }
    float position[3] = {place ? place[0] : 0.0f, 0.0f, place ? place[1] : 0.0f};
    Re4Sound::Play({file, static_cast<int>(code >> 12), room == 0xFFF ? nullptr : table}, static_cast<uint16_t>((w >> 16) & 0xFF),
                   place ? position : nullptr);
}

void SetFlag(int flag)
{
    uint32_t word = g_layout->flags + 4 * static_cast<uint32_t>(flag >> 5);
    wr32(word, rd32(word) | (1u << (flag & 31)));
}

void ClearFlag(int flag)
{
    uint32_t word = g_layout->flags + 4 * static_cast<uint32_t>(flag >> 5);
    wr32(word, rd32(word) & ~(1u << (flag & 31)));
}

bool Logging()
{
    static const bool on = std::getenv("BH_RE4_OBJECTS_LOG") != nullptr;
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

int16_t Half(uint32_t area, int first, int i)
{
    uint32_t word = static_cast<uint32_t>(Field(area, first + i / 2));
    return static_cast<int16_t>(i % 2 ? word >> 16 : word & 0xFFFF);
}

bool Inside(uint32_t area, float x, float z)
{
    float px[4], pz[4];
    for (int i = 0; i < 4; i++)
    {
        px[i] = static_cast<float>(static_cast<int32_t>(rd32(area + 8 * i)));
        pz[i] = static_cast<float>(static_cast<int32_t>(rd32(area + 8 * i + 4)));
    }
    int positive = 0, negative = 0;     // the corners in order, either way round
    for (int i = 0; i < 4; i++)
    {
        int j = (i + 1) % 4;
        float cross = (px[j] - px[i]) * (z - pz[i]) - (pz[j] - pz[i]) * (x - px[i]);
        positive += cross > 0;
        negative += cross < 0;
    }
    return positive == 0 || negative == 0;
}

void ReadMatrix(uint32_t object, float (&m)[16])
{
    uint32_t at = g_layout->objectMatrices + 64 * object;
    for (int k = 0; k < 16; k++)
    {
        m[k] = ReadFloat(at + 4 * k);
    }
}

void WriteMatrix(uint32_t object, const float (&m)[16])
{
    uint32_t at = g_layout->objectMatrices + 64 * object;
    for (int k = 0; k < 16; k++)
    {
        WriteFloat(at + 4 * k, m[k]);
    }
}

void MoveWalls(int32_t first, int set, float by)
{
    auto [triangles, count] = Triangles();
    int32_t at = count - first + 4 * set;
    if (first < 4 || at < 0 || at + 4 > count)
    {
        return;
    }
    for (int t = 0; t < 4; t++)
    {
        uint32_t tri = triangles + Triangle * static_cast<uint32_t>(at + t);
        for (int v = 0; v < 3; v++)
        {
            WriteFloat(tri + 4 + 12 * v + 4, ReadFloat(tri + 4 + 12 * v + 4) + by);
        }
    }
}

// A triangle: its flag word, three corners (x, y, z) from +4, the plane's normal from +40 and its offset d at +52 (n . p + d = 0:
// every triangle of the bar's walls file)
constexpr uint32_t TriangleNormal = 40, TrianglePlane = 52;

void ShiftWalls(int32_t first, int count, float dx, float dz)
{
    auto [triangles, total] = Triangles();
    int32_t at = total - first;
    if (first < count || at < 0 || at + count > total)
    {
        return;
    }
    for (int t = 0; t < count; t++)
    {
        uint32_t tri = triangles + Triangle * static_cast<uint32_t>(at + t);
        for (int v = 0; v < 3; v++)
        {
            WriteFloat(tri + 4 + 12 * v, ReadFloat(tri + 4 + 12 * v) + dx);
            WriteFloat(tri + 4 + 12 * v + 8, ReadFloat(tri + 4 + 12 * v + 8) + dz);
        }
        float moved = ReadFloat(tri + TriangleNormal) * dx + ReadFloat(tri + TriangleNormal + 8) * dz;
        WriteFloat(tri + TrianglePlane, ReadFloat(tri + TrianglePlane) - moved);
    }
}

void MoveGroundTop(int32_t first, int count, float by)
{
    auto [triangles, total] = GroundTriangles();
    int32_t at = total - first;
    if (first < count || at < 0 || at + count > total)
    {
        return;
    }
    auto corner = [&](int t, int v) { return triangles + Triangle * static_cast<uint32_t>(at + t) + 4 + 12 * static_cast<uint32_t>(v); };
    float top = -1e30f;
    for (int t = 0; t < count; t++)
    {
        for (int v = 0; v < 3; v++)
        {
            top = std::max(top, ReadFloat(corner(t, v) + 4));
        }
    }
    constexpr float Same = 0.01f;
    for (int t = 0; t < count; t++)
    {
        float p[3][3];
        for (int v = 0; v < 3; v++)
        {
            if (std::fabs(ReadFloat(corner(t, v) + 4) - top) < Same)
            {
                WriteFloat(corner(t, v) + 4, top + by);
            }
            for (int k = 0; k < 3; k++)
            {
                p[v][k] = ReadFloat(corner(t, v) + 4 * static_cast<uint32_t>(k));
            }
        }
        // its plane again (n . p + d = 0), the normal kept pointing up as it was laid (tools/bh_collision.py's upward)
        float u[3] = {p[1][0] - p[0][0], p[1][1] - p[0][1], p[1][2] - p[0][2]};
        float w[3] = {p[2][0] - p[0][0], p[2][1] - p[0][1], p[2][2] - p[0][2]};
        float n[3] = {u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]};
        float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (length < 1e-6f)
        {
            continue;
        }
        float sign = n[1] < 0 ? -1.0f : 1.0f;
        uint32_t tri = triangles + Triangle * static_cast<uint32_t>(at + t);
        for (int k = 0; k < 3; k++)
        {
            WriteFloat(tri + TriangleNormal + 4 * static_cast<uint32_t>(k), sign * n[k] / length);
        }
        WriteFloat(tri + TrianglePlane, -sign * (n[0] * p[0][0] + n[1] * p[0][1] + n[2] * p[0][2]) / length);
    }
}

// A collision file's triangle `t` (the walls' or the ground's) as CollisionRay reads one
static bool WallTriangle(uint32_t triangles, int32_t t, CollisionRay::Triangle& out)
{
    uint32_t tri = triangles + Triangle * static_cast<uint32_t>(t);
    for (uint32_t v = 0; v < 3; v++)
    {
        for (uint32_t k = 0; k < 3; k++)
        {
            out.corner[v][k] = ReadFloat(tri + 4 + 12 * v + 4 * k);
        }
    }
    for (uint32_t k = 0; k < 3; k++)
    {
        out.normal[k] = ReadFloat(tri + TriangleNormal + 4 * k);
    }
    out.d = ReadFloat(tri + TrianglePlane);
    return true;
}

bool WallHit(const float (&a)[3], const float (&b)[3], CollisionRay::Hit& hit, int32_t skipFirst, int skipCount)
{
    auto [triangles, total] = Triangles();
    int32_t skipAt = total - skipFirst;
    return CollisionRay::Cast(a, b, total, [&](int t, CollisionRay::Triangle& out)
                              { return !(t >= skipAt && t < skipAt + skipCount) && WallTriangle(triangles, t, out); }, hit);
}

bool GroundHit(const float (&a)[3], const float (&b)[3], CollisionRay::Hit& hit)
{
    auto [triangles, total] = GroundTriangles();
    return CollisionRay::Cast(a, b, total, [&](int t, CollisionRay::Triangle& out) { return WallTriangle(triangles, t, out); }, hit);
}

uint32_t WallsFile()
{
    uint32_t cells = rd32(g_layout->walls);
    return cells < FileCells || rd32(cells - FileCells) != WallsMagic ? 0 : cells - FileCells;
}

float WallCrossing(const float (&a)[3], const float (&b)[3], int32_t skipFirst, int skipCount)
{
    CollisionRay::Hit hit;
    return WallHit(a, b, hit, skipFirst, skipCount) ? hit.along : 2.0f;
}

bool WallBetween(float ax, float az, float bx, float bz, float y, int32_t skipFirst, int skipCount)
{
    return WallCrossing({ax, y, az}, {bx, y, bz}, skipFirst, skipCount) <= 1.0f;
}

float Facing(uint32_t record) { return static_cast<float>(rd16(record + g_layout->facing)) * (TwoPi / 65536.0f); }

void SetFacing(uint32_t record, float radians)
{
    wr16(record + g_layout->facing, static_cast<uint16_t>(static_cast<int32_t>(std::lround(radians * 65536.0f / TwoPi)) & 0xFFFF));
}

// The game's motion start for both halves of the character's body (game_00578250's call, game_00678e60's floats)
static void StartMotions(Ps2Cpu* c, uint32_t record, const uint16_t (&motions)[2])
{
    float blend = 10.0f * static_cast<float>(rd8(c->r[28].uw[0] + g_layout->blendScale));
    for (uint32_t half = 0; half < 2; half++)
    {
        c->r[4].sd[0] = static_cast<int32_t>(record);
        c->r[5].sd[0] = static_cast<int32_t>(rd32(record + g_layout->motionBanks + 4 * MotionBank));
        c->r[6].sd[0] = static_cast<int32_t>(motions[half]);
        c->r[7].sd[0] = static_cast<int32_t>(half);
        c->f[12].f = 0.0f;
        c->f[13].f = blend;
        ps2_call(c, g_layout->startMotion);
        wr16(record + g_layout->motionIds + 32 * half, motions[half]);
    }
}

uint32_t Character(uint32_t record) { return rd8(record + g_layout->character); }

uint16_t HeldMotionId(uint32_t character, int which)
{
    constexpr uint16_t GrabMotions = 606;     // re4_player_motion.py's GRAB_MOTIONS
    constexpr int Grabs = 5;
    return HasMotions(character) && which >= 0 && which < Grabs ? static_cast<uint16_t>(GrabMotions + which) : 0;
}

uint16_t ChainsawMotionId(uint32_t character, int which)
{
    constexpr uint16_t ChainsawMotions = 612;     // re4_player_motion.py's CHAINSAW_MOTIONS
    constexpr int Kills = 4;
    return HasMotions(character) && which >= 0 && which < Kills ? static_cast<uint16_t>(ChainsawMotions + which) : 0;
}

uint16_t DogMotionId(uint32_t character, int which)
{
    constexpr uint16_t DogMotions = 616;     // re4_player_motion.py's DOG_MOTIONS
    constexpr int Attacks = 5;
    return HasMotions(character) && which >= 0 && which < Attacks ? static_cast<uint16_t>(DogMotions + which) : 0;
}

uint16_t NovistadorMotionId(uint32_t character, int which)
{
    constexpr uint16_t NovistadorMotions = 621;     // re4_player_motion.py's NOVISTADOR_MOTIONS
    constexpr int Attacks = 6;
    return HasMotions(character) && which >= 0 && which < Attacks ? static_cast<uint16_t>(NovistadorMotions + which) : 0;
}

uint16_t ArmaduraMotionId(uint32_t character)
{
    constexpr uint16_t ArmaduraMotion = 627;     // re4_player_motion.py's ARMADURA_MOTION
    return HasMotions(character) ? ArmaduraMotion : 0;
}

bool ForPlayersBody(uint32_t area, uint32_t womanMark, uint32_t player)
{
    return (static_cast<uint32_t>(Field(area, 12)) == womanMark) == IsWoman(Character(player));
}

void PlayerMotion::Start(Ps2Cpu* c, uint32_t record, uint16_t motion)
{
    for (uint32_t half = 0; half < 2; half++)
    {
        saved[half] = rd16(record + g_layout->motionIds + 32 * half);
    }
    id = motion;
    playing = true;
    StartMotions(c, record, {motion, motion});
}

bool PlayerMotion::Still(uint32_t record) const { return playing && rd16(record + g_layout->motionIds) == id; }

void PlayerMotion::SetFrame(uint32_t record, float frame) const
{
    for (uint32_t half = 0; half < 2; half++)
    {
        WriteFloat(record + g_layout->motionFrame + 32 * half, frame);
    }
}

void PlayerMotion::Finish(Ps2Cpu* c, uint32_t record)
{
    if (Still(record))
    {
        StartMotions(c, record, saved);
    }
    playing = false;
}
}

void Use(const Layout& layout) { g_layout = &layout; }

bool GroundHeight(float x, float y, float z, float above, float& height)
{
    if (g_layout == nullptr)
    {
        return false;
    }
    auto [triangles, count] = GroundTriangles();
    bool found = false;
    for (int32_t t = 0; t < count; t++)
    {
        uint32_t tri = triangles + Triangle * static_cast<uint32_t>(t);
        float p[3][3];
        for (int v = 0; v < 3; v++)
        {
            for (int k = 0; k < 3; k++)
            {
                p[v][k] = Parts::ReadFloat(tri + 4 + 12 * static_cast<uint32_t>(v) + 4 * static_cast<uint32_t>(k));
            }
        }
        // (x, z) inside the triangle's ground (the same side of its three edges)
        auto side = [&](int a, int b) { return (p[b][0] - p[a][0]) * (z - p[a][2]) - (p[b][2] - p[a][2]) * (x - p[a][0]); };
        float s0 = side(0, 1), s1 = side(1, 2), s2 = side(2, 0);
        if (!((s0 >= 0 && s1 >= 0 && s2 >= 0) || (s0 <= 0 && s1 <= 0 && s2 <= 0)))
        {
            continue;
        }
        float ny = Parts::ReadFloat(tri + Parts::TriangleNormal + 4);
        if (std::fabs(ny) < 1e-4f)
        {
            continue;
        }
        float h = -(Parts::ReadFloat(tri + Parts::TriangleNormal) * x + Parts::ReadFloat(tri + Parts::TriangleNormal + 8) * z + Parts::ReadFloat(tri + Parts::TrianglePlane)) / ny;
        if (h <= y + above && (!found || h > height))
        {
            height = h;
            found = true;
        }
    }
    return found;
}

// Whether RE4's room objects act: in single play, and not in a scenario played as the untouched game (src/original.h)
static bool Acting() { return g_layout != nullptr && rd8(g_layout->playMode) == 0 && !Mods::Original(); }

void ControlStep(Ps2Cpu* c, Ps2Function original)
{
    uint32_t record = c->r[4].uw[0];
    if (g_layout != nullptr && record == g_layout->player)
    {
        g_held = rd32(record + g_layout->held);
        g_pressed = rd32(record + g_layout->pressed);
    }
    if (g_layout != nullptr && record == g_layout->player && Acting() && Parts::AnyHolding())
    {
        // the pad taken away, its sticks centred as the game has them with none pushed (measured: 0xC0000000 then 0; the
        // keyboard's walk pushes the left one)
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

void ZombieFrame(Ps2Cpu* c, Ps2Function original)
{
    uint32_t record = c->r[4].uw[0];
    original(c);
    if (Acting())
    {
        Doors::EnemyAt(record);
    }
}

void Frame(Ps2Cpu* c)
{
    if (!Acting())
    {
        return;
    }
    uint32_t head = rd32(g_layout->areaList);
    if (head != g_room)
    {
        Doors::Reset();
        Windows::Reset();
        Racks::Reset();
        Cranks::Reset();
        Levers::Reset();
        FloorSwitches::Reset();
        g_room = head;
    }
    uint32_t player = g_layout->player;
    // the RE4 sounds' pan is from where the player stands and faces
    Re4Sound::Listener(Parts::ReadFloat(player + g_layout->playerX), 0.0f, Parts::ReadFloat(player + g_layout->playerZ), Parts::Facing(player));
    const Parts::Input input = {.player = player,
                                .x = Parts::ReadFloat(player + g_layout->playerX),
                                .z = Parts::ReadFloat(player + g_layout->playerZ),
                                .action = (g_pressed & g_layout->actionButton) != 0,
                                .actionHeld = (g_held & g_layout->actionButton) != 0,
                                .cancel = (g_pressed & g_layout->cancelButton) != 0};
    g_pressed = 0;      // (a new press is seen once)
    int guard = 0;
    for (uint32_t area = head; area != 0 && guard < 512; area = rd32(area + AreaNext), guard++)
    {
        if ((rd8(area + AreaTag) & 0x7F) != ScriptZone)
        {
            continue;
        }
        switch (static_cast<uint32_t>(Parts::Field(area, 12)))
        {
        case Doors::Mark:
            Doors::Area(c, area, input);
            break;
        case Windows::Mark:
        case Windows::WomanMark:
            Windows::Area(c, area, input);
            break;
        case Racks::Mark:
        case Racks::WomanMark:
            Racks::Area(c, area, input);
            break;
        case Cranks::Mark:
            Cranks::Area(c, area, input);
            break;
        case Cranks::CameraMark:
            Cranks::Camera(area);
            break;
        case Levers::Mark:
            Levers::Area(c, area, input);
            break;
        case FloorSwitches::Mark:
            FloorSwitches::Area(c, area, input);
            break;
        default:
            break;
        }
    }
}
}
