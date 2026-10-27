// J's Bar's restroom mirrors (restroom_mirrors.h).
#include "restroom_mirrors.h"

#include "ps2/iop.h"
#include "ps2/recomp.h"
#include "ps2/runtime.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>

namespace RestroomMirrors
{
namespace
{
// ---- The game's data and code (File 1, SLPM_654.28). The mods' US addresses matched in this disc's code: the room's draw loop
// is SUBMAIN 0x3421D0 (the US 0x372284 mark's loop: the same offsets of its a0, 0x470090, US 0x49EEF0 - 0x2EE60 as docs/mods.md
// has it), and each address below is the one it uses
constexpr uint32_t RoomDraw = 0x470090;     // the room's draw data, the loop's a0
constexpr uint32_t RoomGroups = 0x003;      // u8: its object groups
constexpr uint32_t RoomGroupCount = 0x004;  // u8 per group: its objects
constexpr uint32_t RoomMaterial = 0x068;    // u16 per material index: the number of its material record
constexpr uint32_t RoomModels = 0x868;      // u32: the model table, an entry per object
constexpr uint32_t RoomObjectCount = 0x872; // u16: the room's objects
constexpr uint32_t RoomOffset = 0x880;      // f32 x3: added to every object's origin (the loop's call of 0x18FA70)
constexpr uint32_t RoomFlags = 0x8A0;       // u8 per object: bit 0 drawn, bit 7 hidden by an event
constexpr uint32_t RoomRenderStates = 0x920; // u32 per object: what the loop hands FnRenderStates
constexpr uint32_t RoomMatrix = 0xB20;      // f32 4x4 per object (rows, the origin at +0x30)
constexpr uint32_t RoomGroupFirst = 0x2B20; // u8 per group: its first object
constexpr uint32_t RoomGroupTable = 0x2B50; // 12 bytes per group: what the loop hands GroupCall before its objects
constexpr uint32_t RoomMatrixSelect = 0x2C70; // 4 words: bit i set, object i's matrix is the one RoomMatrixPointer + 4 i names
constexpr uint32_t RoomMatrixPointer = 0x2C80;
constexpr uint32_t ModelStride = 0x98;      // an entry: +0 the model handle (0 or -1 none), +4 its material count, +8 their
constexpr uint32_t ModelCount = 0x04;       // indices (u32 each), +0x88 nonzero: it has render states (FnRenderStates hands the
constexpr uint32_t ModelIndex = 0x08;       // slots its bytes up to +0x8F; +0x8F the depth write, 1 on)
constexpr uint32_t ModelHasStates = 0x88;
constexpr uint32_t ModelDepthWrite = 0x8F;
// The model records: FnDraw's lw -0x6244(gp) (gp 0x241C70, crt0), 0x180 bytes each at (handle - 1) * 0x180: +0x20 its packet
// (a DMA "ret" chain per material: VIF codes, UNPACK V4-32 blocks with a GIF tag of ST, RGBAQ, XYZF2 and its vertices, 4 qwords
// each, the place first), +0x2C the chains' size, +0x40 its vertices
constexpr uint32_t ModelRecordsAt = 0x23BA2C, ModelRecordSize = 0x180;
constexpr uint32_t RecordPacket = 0x20, RecordChainsEnd = 0x2C, RecordVertices = 0x40;
constexpr uint32_t Materials = 0x4BEEF0, MaterialSize = 0x4C; // the loop's lui 0x4C, addiu -0x1110
constexpr uint32_t FnSetSlot = 0x1AE9C0;      // (slot, data): slot 0x1A the world matrix, 0x3A + k material k (US 0x1AF780)
constexpr uint32_t FnRenderStates = 0x344960; // (model entry, render states) (US 0x374B20)
constexpr uint32_t FnDraw = 0x18BC50;         // (handle, 0): the model drawn with the slots set (US 0x18C170)
constexpr uint32_t FnScissor = 0x196C20;      // (x, y, width, height, t0 0): GS SCISSOR_1 from here on (US 0x197490)
constexpr uint32_t ScissorNow = 0x2821F8;     // u32 x0, y0, x1, y1: SCISSOR_1 as FnScissor set it last (its stores with t0 0)
constexpr uint32_t ScreenWidth = 0x23BAA0, ScreenHeight = 0x23BA9C; // FnScissor's limits: gp - 0x61D0, gp - 0x61D4
constexpr uint32_t ViewMatrix = 0x3062E0;     // f32 4x4 (rows): the frame's view; x right, y up, looking along -z
constexpr uint32_t Projection = 0x70003F00;   // the frame's projection (scratchpad slot 32): x scale at +0, y scale at +0x14
constexpr uint32_t CameraEye = 0x306338;
// The loop's call before a group's objects: GroupCall(RoomDraw + RoomGroupTable + 12 group, ...), returning to GroupReturn
constexpr uint32_t GroupReturn = 0x342244;

// ---- The restroom (the mods' measures: the same room data on this disc)
constexpr uint32_t Objects = 98, Copy = 14, Posters = 15, Counter = 38, Glass = 46;
constexpr float Plane = 13025.0f;       // the glass's plane: z (its normal +z, the room on the +z side)
constexpr float WallDepth = 12.0f;      // objects whose origin is nearer the plane are on the mirror wall (not mirrored)
constexpr float PaneY0 = 180.2f, PaneY1 = 241.8f; // the two panes (the glass model's corners, world units)
constexpr float PaneX[4] = {9684.7f, 9734.4f, 9850.0f, 9899.7f};
constexpr float Margin = 2.0f;          // GS pixels around the panes' outline on the screen (the frames meet the glass there)
constexpr float CullMargin = 2.0f;      // world units around a pane's part on the screen: a reflection seen there is drawn
constexpr float Near = 1.0f;            // the projection's near plane
constexpr uint32_t MaxCalls = 3000;     // calls of the game's code in one group
constexpr uint32_t BoundsStepVertices = 1500; // model vertices read for the bounds in one frame
// Each bulb of the two light bars has a glow card: a glowing fin across the wall next to its bulb, drawn after its bulb and before
// the next, writing depth. The fixed camera sees every card from its right; from its left the bulbs drawn after a card lie behind
// its fin, which hid them. A card seen from its left is drawn without writing depth (its model entry's depth-write byte)
constexpr uint32_t GlowCards = 8;
constexpr uint8_t GlowCard[GlowCards] = {63, 66, 69, 72, 75, 78, 81, 84};

struct V3
{
    float x = 0, y = 0, z = 0;
};
V3 Sub(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V3 Add(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V3 Lerp(V3 a, V3 b, float t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t}; }
float Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
bool Sane(float v) { return std::isfinite(v) && v > -1e6f && v < 1e6f; }
bool Sane3(V3 a) { return Sane(a.x) && Sane(a.y) && Sane(a.z); }
float Rdf(uint32_t a) { return std::bit_cast<float>(rd32(a)); }
V3 Rdv(uint32_t a) { return {Rdf(a), Rdf(a + 4), Rdf(a + 8)}; }
bool InRam(uint32_t a, uint32_t n) { return a >= 0x00100000u && a < 0x02000000u && n <= 0x02000000u - a; }
uint32_t Bit(uint32_t i) { return 1u << (i & 31); }

struct State
{
    bool seenDraw = false;      // the room's draw loop has called the override (the copy is dropped only then)
    bool driving = false;       // a camera of ours drives with the artwork kept (Frame since the last Stop)
    bool logged = false;
    uint32_t calls = 0;
    float px0[2] = {}, py0[2] = {}, px1[2] = {}, py1[2] = {}; // per pane: its part on the screen, on the plane (world x, y)
    bool seen[2] = {};
    uint8_t planPanes[Objects] = {}; // per object: the panes (bit k) whose part on the screen its reflection meets; 0 not drawn
    uint32_t slotMaterial[32] = {};  // the material slots as this group set them last
};
State g_mirror;

// The objects' bounds: per object its model's vertices' box (model space), read once per room, and that box in the world (for the
// origin it was made with)
struct Bounds
{
    uint32_t table = 0, next = 0;
    uint32_t ok[MaskWords] = {}, inWorld[MaskWords] = {};
    float box[Objects][6] = {}, world[Objects][6] = {}, at[Objects][3] = {};
};
Bounds g_box;

struct Glow
{
    bool on = false;
    uint32_t table = 0;
    uint8_t original[GlowCards] = {}, mine[GlowCards] = {};
};
Glow g_glow;

bool NearAt(uint32_t object, V3 at)
{
    V3 d = Sub(Rdv(RoomDraw + RoomMatrix + 0x40 * object + 0x30), at);
    return Sane3(d) && Dot(d, d) < 0.25f;
}

// J's Bar's restroom: 98 objects, the glass and the copy at their places
bool InRestroom()
{
    return rd16(RoomDraw + RoomObjectCount) == Objects && NearAt(Glass, {9792.24f, 211.01f, Plane}) &&
           NearAt(Copy, {9490.0f, 250.0f, 12687.5f});
}

void GlowRestore()
{
    if (!g_glow.on)
    {
        return;
    }
    if (InRestroom() && rd32(RoomDraw + RoomModels) == g_glow.table)
    {
        for (uint32_t k = 0; k < GlowCards; k++)
        {
            uint32_t a = g_glow.table + ModelStride * GlowCard[k] + ModelDepthWrite;
            if (rd8(a) == g_glow.mine[k] && g_glow.mine[k] != g_glow.original[k])
            {
                wr8(a, g_glow.original[k]);
            }
        }
    }
    g_glow.on = false;
}

void GlowUpdate()
{
    uint32_t table = rd32(RoomDraw + RoomModels);
    V3 eye = Rdv(CameraEye);
    if (g_glow.on && (table != g_glow.table || !InRestroom()))
    {
        GlowRestore();
    }
    if (!InRestroom() || !InRam(table, ModelStride * Objects) || !Sane3(eye))
    {
        return;
    }
    if (!g_glow.on)
    {
        for (uint32_t k = 0; k < GlowCards; k++)
        {
            V3 p = Rdv(RoomDraw + RoomMatrix + 0x40 * GlowCard[k] + 0x30);
            if (!Sane3(p) || p.y < 274.5f || p.y > 275.5f || p.z < 13033.0f || p.z > 13034.0f)
            {
                return; // (not the cards where the game puts them)
            }
        }
        for (uint32_t k = 0; k < GlowCards; k++)
        {
            g_glow.original[k] = g_glow.mine[k] = rd8(table + ModelStride * GlowCard[k] + ModelDepthWrite);
        }
        g_glow.table = table;
        g_glow.on = true;
    }
    for (uint32_t k = 0; k < GlowCards; k++)
    {
        uint32_t a = table + ModelStride * GlowCard[k] + ModelDepthWrite;
        V3 p = Rdv(RoomDraw + RoomMatrix + 0x40 * GlowCard[k] + 0x30);
        uint8_t want = (Sane(p.x) && eye.x < p.x + Rdf(RoomDraw + RoomOffset)) ? 0 : g_glow.original[k];
        if (rd8(a) != want)
        {
            wr8(a, want);
        }
        g_glow.mine[k] = want;
    }
}

// A model's box from its packet's vertices (model space); false when the packet isn't as expected or its vertices aren't all
// found (the object is then always drawn)
bool ModelBox(uint32_t handle, float* box)
{
    uint32_t rec = rd32(ModelRecordsAt) + ModelRecordSize * (handle - 1);
    if (!InRam(rec, ModelRecordSize))
    {
        return false;
    }
    uint32_t d = rd32(rec + RecordPacket), end = rd32(rec + RecordChainsEnd), want = rd32(rec + RecordVertices), n = 0;
    if ((d & 15u) || end == 0 || end > 0x100000u || !InRam(d, end))
    {
        return false;
    }
    end += d;
    for (int k = 0; k < 3; k++)
    {
        box[k] = 1e9f;
        box[3 + k] = -1e9f;
    }
    for (uint32_t a = d; a < end;)
    {
        uint32_t tag = rd32(a), b = a + 8, stop = a + 16 + 16 * (tag & 0xFFFFu);
        if (((tag >> 28) & 7u) != 6u || stop > end)
        {
            return false;
        }
        while (b < stop)
        {
            uint32_t w = rd32(b), cmd = (w >> 24) & 0x7Fu;
            b += 4;
            if (cmd >= 0x60u)
            {
                uint32_t vn = (cmd >> 2) & 3u, vl = cmd & 3u, num = (w >> 16) & 0xFFu;
                num = num ? num : 256u;
                uint32_t qend = b + ((32u >> vl) * (vn + 1u) * num + 31u) / 32u * 4u;
                if ((cmd & 0x6Fu) == 0x6Cu) // V4-32: a GIF tag of the three registers, then its vertices
                {
                    for (uint32_t q = b; q + 16u <= qend && q + 16u <= stop;)
                    {
                        if ((rd32(q + 4) >> 28) == 3u && rd32(q + 8) == 0x412u)
                        {
                            uint32_t loop = rd32(q) & 0x7FFFu, v = 0;
                            q += 16;
                            for (; v < loop && q + 64u <= qend; v++, q += 64)
                            {
                                float p[3] = {Rdf(q), Rdf(q + 4), Rdf(q + 8)};
                                for (int k = 0; k < 3; k++)
                                {
                                    box[k] = std::min(box[k], p[k]);
                                    box[3 + k] = std::max(box[3 + k], p[k]);
                                }
                            }
                            n += v;
                        }
                        else
                        {
                            q += 16;
                        }
                    }
                }
                b = qend;
            }
            else if (cmd == 0x20u)
            {
                b += 4; // (STMASK)
            }
            else if (cmd == 0x30u || cmd == 0x31u)
            {
                b += 16; // (STROW, STCOL)
            }
            else if (cmd > 0x17u || (cmd > 0x07u && cmd < 0x10u) || cmd == 0x12u || cmd == 0x16u)
            {
                return false; // (DIRECT, MPG and the unknown: not in these models)
            }
        }
        a = stop;
    }
    // (a NaN or a far vertex makes the box unusable: the object is then always drawn)
    return n != 0 && n == want && std::all_of(box, box + 6, Sane);
}

// The next objects' boxes (at most BoundsStepVertices vertices a frame), once per room
void BoundsStep()
{
    uint32_t table = rd32(RoomDraw + RoomModels), used = 0;
    if (table != g_box.table)
    {
        g_box.table = table;
        g_box.next = 0;
        std::fill(std::begin(g_box.ok), std::end(g_box.ok), 0u);
        std::fill(std::begin(g_box.inWorld), std::end(g_box.inWorld), 0u);
    }
    if (!InRam(table, ModelStride * Objects))
    {
        g_box.next = Objects;
        return;
    }
    while (g_box.next < Objects && used < BoundsStepVertices)
    {
        uint32_t i = g_box.next++, handle = rd32(table + ModelStride * i);
        if (handle == 0 || handle == 0xFFFFFFFFu || handle > 0x10000u)
        {
            continue;
        }
        if (ModelBox(handle, g_box.box[i]))
        {
            g_box.ok[i >> 5] |= Bit(i);
        }
        used += rd32(rd32(ModelRecordsAt) + ModelRecordSize * (handle - 1) + RecordVertices);
    }
}

void Call(Ps2Cpu* c, uint32_t function, uint32_t a0, uint32_t a1 = 0, uint32_t a2 = 0, uint32_t a3 = 0, uint32_t t0 = 0)
{
    c->r[4].sd[0] = static_cast<int32_t>(a0);
    c->r[5].sd[0] = static_cast<int32_t>(a1);
    c->r[6].sd[0] = static_cast<int32_t>(a2);
    c->r[7].sd[0] = static_cast<int32_t>(a3);
    c->r[8].sd[0] = static_cast<int32_t>(t0);
    g_mirror.calls++;
    ps2_call(c, function);
}

// The frame's camera: its view (rows) and the projection's scales
struct View
{
    float m[16];
    float kx, ky;
};

// The part of a pane on the screen: its corners in the view (v' = p V, rows), the part in front of the near plane onto the frame,
// that outline cut to the frame. True when some of the pane is on the screen (its outline's box on the frame in o: x0 y0 x1 y1)
bool PaneOnScreen(const View& v, float x0, float x1, float w, float h, float* o)
{
    const float* m = v.m;
    float pa[2][20];
    V3 corner[4];
    uint32_t n = 0;
    for (uint32_t i = 0; i < 4; i++)
    {
        float x = (i == 1 || i == 2) ? x1 : x0, y = i >= 2 ? PaneY1 : PaneY0, z = Plane;
        corner[i] = {x * m[0] + y * m[4] + z * m[8] + m[12], x * m[1] + y * m[5] + z * m[9] + m[13],
                     x * m[2] + y * m[6] + z * m[10] + m[14]};
    }
    // In front of the near plane, onto the frame (a convex outline of at most 5 corners; each cut adds at most one)
    for (uint32_t i = 0; i < 4; i++)
    {
        V3 a = corner[i], b = corner[(i + 1) & 3u];
        for (uint32_t k = 0; k < 2; k++)
        {
            V3 q;
            if (k == 0)
            {
                if (!(a.z <= -Near))
                {
                    continue;
                }
                q = a;
            }
            else
            {
                if ((a.z <= -Near) == (b.z <= -Near))
                {
                    continue;
                }
                q = Lerp(a, b, (-Near - a.z) / (b.z - a.z));
            }
            pa[0][2 * n] = w * 0.5f * (1.0f + v.kx * q.x / -q.z);
            pa[0][2 * n + 1] = h * 0.5f * (1.0f - v.ky * q.y / -q.z);
            if (!Sane(pa[0][2 * n]) || !Sane(pa[0][2 * n + 1]))
            {
                return false;
            }
            n++;
        }
    }
    // Cut to the frame: x >= 0, y >= 0, x <= w, y <= h
    uint32_t src = 0;
    for (uint32_t e = 0; e < 4 && n >= 3; e++)
    {
        float* in = pa[src];
        float* out = pa[src ^ 1u];
        uint32_t axis = e & 1u, cnt = 0;
        float lim = e < 2 ? 0.0f : (axis ? h : w), sgn = e < 2 ? 1.0f : -1.0f;
        for (uint32_t i = 0; i < n; i++)
        {
            float* p0 = in + 2 * i;
            float* p1 = in + 2 * ((i + 1) % n);
            float d0 = sgn * (p0[axis] - lim), d1 = sgn * (p1[axis] - lim);
            if (d0 >= 0.0f && cnt < 10)
            {
                out[2 * cnt] = p0[0];
                out[2 * cnt + 1] = p0[1];
                cnt++;
            }
            if ((d0 >= 0.0f) != (d1 >= 0.0f) && cnt < 10)
            {
                float t = d0 / (d0 - d1);
                out[2 * cnt] = p0[0] + (p1[0] - p0[0]) * t;
                out[2 * cnt + 1] = p0[1] + (p1[1] - p0[1]) * t;
                cnt++;
            }
        }
        n = cnt;
        src ^= 1u;
    }
    if (n < 3)
    {
        return false;
    }
    o[0] = o[2] = pa[src][0];
    o[1] = o[3] = pa[src][1];
    for (uint32_t i = 1; i < n; i++)
    {
        o[0] = std::min(o[0], pa[src][2 * i]);
        o[1] = std::min(o[1], pa[src][2 * i + 1]);
        o[2] = std::max(o[2], pa[src][2 * i]);
        o[3] = std::max(o[3], pa[src][2 * i + 1]);
    }
    return true;
}

// The part of pane k on the screen, on the plane: the rays from the eye through the corners of its outline on the frame (with the
// margin) met with the plane, cut to the pane. The whole pane when a ray doesn't meet the plane
void PanePart(uint32_t k, const View& v, V3 eye, const float* o, float w, float h)
{
    const float* m = v.m;
    float x0 = PaneX[2 * k], x1 = PaneX[2 * k + 1], y0 = PaneY0, y1 = PaneY1;
    float lx = 1e9f, ly = 1e9f, hx = -1e9f, hy = -1e9f;
    for (uint32_t i = 0; i < 4; i++)
    {
        float sx = (i & 1u) ? o[2] + Margin : o[0] - Margin;
        float sy = (i & 2u) ? o[3] + Margin : o[1] - Margin;
        float vx = (2.0f * sx / w - 1.0f) / v.kx, vy = (1.0f - 2.0f * sy / h) / v.ky;
        V3 d = {vx * m[0] + vy * m[1] - m[2], vx * m[4] + vy * m[5] - m[6], vx * m[8] + vy * m[9] - m[10]};
        if (!(d.z < -1e-4f))
        {
            lx = x0, ly = y0, hx = x1, hy = y1;
            break;
        }
        float t = (Plane - eye.z) / d.z, px = eye.x + d.x * t, py = eye.y + d.y * t;
        lx = std::min(lx, px), hx = std::max(hx, px);
        ly = std::min(ly, py), hy = std::max(hy, py);
    }
    g_mirror.px0[k] = std::max(lx, x0);
    g_mirror.px1[k] = std::min(hx, x1);
    g_mirror.py0[k] = std::max(ly, y0);
    g_mirror.py1[k] = std::min(hy, y1);
    g_mirror.seen[k] = g_mirror.px0[k] <= g_mirror.px1[k] && g_mirror.py0[k] <= g_mirror.py1[k];
}

// Where object i's world matrix is (the room's own, or the one its pointer names)
uint32_t ObjectMatrix(uint32_t i)
{
    uint32_t src = RoomDraw + RoomMatrix + 0x40 * i;
    if ((rd32(RoomDraw + RoomMatrixSelect + 4 * (i >> 5)) >> (i & 31)) & 1u)
    {
        uint32_t at = rd32(RoomDraw + RoomMatrixPointer + 4 * i);
        src = at ? at : src;
    }
    return src;
}

// Object i's box in the world: its centre and half extents through the matrix's rows (at src), its origin o
bool WorldBox(uint32_t i, uint32_t src, V3 o)
{
    const float* b = g_box.box[i];
    float* w = g_box.world[i];
    float c[3] = {o.x, o.y, o.z}, e[3] = {};
    for (uint32_t k = 0; k < 3; k++)
    {
        float bc = 0.5f * (b[k] + b[3 + k]), be = 0.5f * (b[3 + k] - b[k]);
        for (uint32_t j = 0; j < 3; j++)
        {
            float a = Rdf(src + 16 * k + 4 * j);
            c[j] += bc * a;
            e[j] += be * std::fabs(a);
        }
    }
    for (uint32_t j = 0; j < 3; j++)
    {
        w[j] = c[j] - e[j];
        w[3 + j] = c[j] + e[j];
        if (!Sane(w[j]) || !Sane(w[3 + j]))
        {
            return false;
        }
    }
    g_box.at[i][0] = o.x, g_box.at[i][1] = o.y, g_box.at[i][2] = o.z;
    g_box.inWorld[i >> 5] |= Bit(i);
    return true;
}

// The frame's plan for the group's objects: the ones the frame draws in front of the mirror wall (not the counter top), each with
// the panes whose part on the screen the place of its reflection on the plane meets: the part of its world box in front of the
// plane, mirrored, seen from the eye (the rays of its corners met with the plane)
void Plan(uint32_t first, uint32_t count, V3 eye)
{
    V3 offset = Rdv(RoomDraw + RoomOffset);
    uint32_t table = rd32(RoomDraw + RoomModels);
    for (uint32_t i = first; i < first + count && i < Objects; i++)
    {
        g_mirror.planPanes[i] = 0;
        uint8_t f = rd8(RoomDraw + RoomFlags + i);
        if (!(f & 1u) || (f & 0x80u) || i == Counter)
        {
            continue;
        }
        uint32_t src = ObjectMatrix(i);
        V3 o = Add(Rdv(src + 0x30), offset);
        if (!(o.z >= Plane + WallDepth) || !Sane3(o))
        {
            continue; // (behind the glass - the copy - or on the mirror wall)
        }
        g_mirror.planPanes[i] = 3;
        if (table != g_box.table || !(g_box.ok[i >> 5] & Bit(i)))
        {
            continue; // (no box yet: drawn)
        }
        if ((!(g_box.inWorld[i >> 5] & Bit(i)) || o.x != g_box.at[i][0] || o.y != g_box.at[i][1] || o.z != g_box.at[i][2]) &&
            !WorldBox(i, src, o))
        {
            continue;
        }
        g_mirror.planPanes[i] = 0;
        const float* w = g_box.world[i];
        if (w[5] <= Plane)
        {
            continue; // (all of it behind the plane)
        }
        // Mirrored: its far side at 2 plane - z1, its near side at 2 plane - max(z0, plane); t of the eye's ray there
        float zn = std::max(w[2], Plane);
        float tf = (Plane - eye.z) / (2.0f * Plane - w[5] - eye.z), tn = (Plane - eye.z) / (2.0f * Plane - zn - eye.z);
        float r[4] = {std::min(eye.x + tf * (w[0] - eye.x), eye.x + tn * (w[0] - eye.x)),
                      std::min(eye.y + tf * (w[1] - eye.y), eye.y + tn * (w[1] - eye.y)),
                      std::max(eye.x + tf * (w[3] - eye.x), eye.x + tn * (w[3] - eye.x)),
                      std::max(eye.y + tf * (w[4] - eye.y), eye.y + tn * (w[4] - eye.y))};
        for (uint32_t k = 0; k < 2; k++)
        {
            if (g_mirror.seen[k] && r[2] >= g_mirror.px0[k] - CullMargin && r[0] <= g_mirror.px1[k] + CullMargin &&
                r[3] >= g_mirror.py0[k] - CullMargin && r[1] <= g_mirror.py1[k] + CullMargin)
            {
                g_mirror.planPanes[i] |= static_cast<uint8_t>(1u << k);
            }
        }
    }
}

// Object i drawn mirrored about the glass's plane, as the room loop draws it; the matrix on the game's stack (`matrix`)
void DrawObject(Ps2Cpu* c, uint32_t i, uint32_t matrix)
{
    uint32_t entry = rd32(RoomDraw + RoomModels) + ModelStride * i, handle = rd32(entry);
    if (handle == 0 || handle == 0xFFFFFFFFu)
    {
        return;
    }
    uint32_t src = ObjectMatrix(i);
    for (uint32_t k = 0; k < 16; k++)
    {
        wr32(matrix + 4 * k, rd32(src + 4 * k));
    }
    // Its origin + the room's offset, then z mirrored: the axes' z negated, the origin's z to 2 plane - z
    V3 o = Add(Rdv(src + 0x30), Rdv(RoomDraw + RoomOffset));
    wr32(matrix + 0x30, std::bit_cast<uint32_t>(o.x));
    wr32(matrix + 0x34, std::bit_cast<uint32_t>(o.y));
    wr32(matrix + 0x38, std::bit_cast<uint32_t>(2.0f * Plane - o.z));
    for (uint32_t row = 0; row < 3; row++)
    {
        wr32(matrix + 16 * row + 8, rd32(matrix + 16 * row + 8) ^ 0x80000000u);
    }
    Call(c, FnSetSlot, 0x1A, matrix);
    if (rd8(entry + ModelHasStates))
    {
        Call(c, FnRenderStates, entry, RoomDraw + RoomRenderStates + 4 * i);
    }
    uint32_t n = std::min<uint32_t>(rd32(entry + ModelCount), 32);
    for (uint32_t k = 0; k < n; k++)
    {
        uint32_t material = Materials + MaterialSize * rd16(RoomDraw + RoomMaterial + 2 * rd32(entry + ModelIndex + 4 * k));
        if (g_mirror.slotMaterial[k] != material)
        {
            Call(c, FnSetSlot, 0x3A + k, material);
            g_mirror.slotMaterial[k] = material;
        }
    }
    Call(c, FnDraw, handle, 0);
}

// A box on the frame (x0 y0 x1 y1) with the margin, cut to the frame: the scissor rectangle r (x0 y0 x1 y1); its area (0 none)
uint32_t Rect(const float* o, uint32_t w, uint32_t h, uint32_t* r)
{
    r[0] = o[0] - Margin <= 0.0f ? 0 : static_cast<uint32_t>(o[0] - Margin);
    r[1] = o[1] - Margin <= 0.0f ? 0 : static_cast<uint32_t>(o[1] - Margin);
    r[2] = o[2] + Margin >= static_cast<float>(w - 1) ? w - 1 : static_cast<uint32_t>(o[2] + Margin);
    r[3] = o[3] + Margin >= static_cast<float>(h - 1) ? h - 1 : static_cast<uint32_t>(o[3] + Margin);
    return r[2] < r[0] || r[3] < r[1] ? 0 : (r[2] - r[0] + 1) * (r[3] - r[1] + 1);
}

// One pass of the reflection: the scissor rectangle r, the objects the panes of `panes` can show
void Pass(Ps2Cpu* c, uint32_t first, uint32_t count, const uint32_t* r, uint32_t panes, uint32_t matrix)
{
    Call(c, FnScissor, r[0], r[1], r[2] - r[0] + 1, r[3] - r[1] + 1, 0);
    for (uint32_t i = first; i < first + count && i < Objects && g_mirror.calls < MaxCalls; i++)
    {
        if (g_mirror.planPanes[i] & panes)
        {
            DrawObject(c, i, matrix);
        }
    }
}

// The reflection of the group's objects, before them. The GS fills a primitive's box within the scissor rectangle: each pane on
// the screen has a pass with its own rectangle, unless one rectangle round both is smaller or the two meet
void Draw(Ps2Cpu* c, uint32_t group)
{
    View v;
    for (uint32_t k = 0; k < 16; k++)
    {
        v.m[k] = Rdf(ViewMatrix + 4 * k);
        if (!Sane(v.m[k]))
        {
            return;
        }
    }
    const float* m = v.m;
    // The frame's eye (v' = p V: p = -t R^T)
    V3 eye = {-(m[12] * m[0] + m[13] * m[1] + m[14] * m[2]), -(m[12] * m[4] + m[13] * m[5] + m[14] * m[6]),
              -(m[12] * m[8] + m[13] * m[9] + m[14] * m[10])};
    if (!Sane3(eye) || !(eye.z > Plane + 1.0f))
    {
        return;
    }
    // The projection as the frame has it (the mods worked it out from the field of view and the aspect; here the frame's own
    // scales, so the widescreen projection is the one used)
    v.kx = Rdf(Projection);
    v.ky = Rdf(Projection + 0x14);
    uint32_t w = rd32(ScreenWidth), h = rd32(ScreenHeight);
    if (!Sane(v.kx) || !Sane(v.ky) || v.kx < 0.1f || v.ky < 0.1f || w < 64 || w > 2048 || h < 64 || h > 2048)
    {
        return;
    }
    if (!g_mirror.logged)
    {
        g_mirror.logged = true;
        Ps2::Log("restroom mirrors: drawn (frame %ux%u, projection %.3f %.3f, eye %.0f %.0f %.0f)", w, h, v.kx, v.ky, eye.x, eye.y,
                 eye.z);
    }
    float o[3][4];
    uint32_t area[2] = {}, r[3][4] = {};
    for (uint32_t k = 0; k < 2; k++)
    {
        g_mirror.seen[k] = PaneOnScreen(v, PaneX[2 * k], PaneX[2 * k + 1], static_cast<float>(w), static_cast<float>(h), o[k]);
        area[k] = g_mirror.seen[k] ? Rect(o[k], w, h, r[k]) : 0;
        if (area[k])
        {
            PanePart(k, v, eye, o[k], static_cast<float>(w), static_cast<float>(h));
        }
        g_mirror.seen[k] = area[k] && g_mirror.seen[k];
    }
    if (!g_mirror.seen[0] && !g_mirror.seen[1])
    {
        return; // (the glass isn't on the screen)
    }
    bool both = false;
    if (g_mirror.seen[0] && g_mirror.seen[1])
    {
        o[2][0] = std::min(o[0][0], o[1][0]);
        o[2][1] = std::min(o[0][1], o[1][1]);
        o[2][2] = std::max(o[0][2], o[1][2]);
        o[2][3] = std::max(o[0][3], o[1][3]);
        // (two rectangles that meet would draw what both panes show twice there: one pass then)
        both = Rect(o[2], w, h, r[2]) <= area[0] + area[1] ||
               (r[0][0] <= r[1][2] && r[1][0] <= r[0][2] && r[0][1] <= r[1][3] && r[1][1] <= r[0][3]);
    }
    uint32_t old[4];
    for (uint32_t k = 0; k < 4; k++)
    {
        old[k] = rd32(ScissorNow + 4 * k);
    }
    if (old[2] < old[0] || old[3] < old[1] || old[2] >= 2048 || old[3] >= 2048)
    {
        return;
    }
    // The copy is never drawn with the reflection (the Modern camera's Show Hidden Objects sets every object's flag each frame)
    for (uint32_t object : {Copy, Posters})
    {
        uint8_t f = rd8(RoomDraw + RoomFlags + object);
        if (f & 1)
        {
            wr8(RoomDraw + RoomFlags + object, f & ~1u);
        }
    }
    uint32_t first = rd8(RoomDraw + RoomGroupFirst + group), count = rd8(RoomDraw + RoomGroupCount + group);
    Plan(first, count, eye);
    g_mirror.calls = 0;
    std::fill(std::begin(g_mirror.slotMaterial), std::end(g_mirror.slotMaterial), 0u); // (the loop sets its own after)
    // The mirrored matrix on the game's stack, as the loop keeps its own (the game's code may read it until the model is drawn)
    uint32_t sp = c->r[29].uw[0], matrix = (sp - 0x40) & ~15u;
    c->r[29].sd[0] = static_cast<int32_t>(matrix - 0x10);
    if (both)
    {
        Pass(c, first, count, r[2], 3u, matrix);
    }
    else
    {
        for (uint32_t k = 0; k < 2; k++)
        {
            if (g_mirror.seen[k])
            {
                Pass(c, first, count, r[k], 1u << k, matrix);
            }
        }
    }
    Call(c, FnScissor, old[0], old[1], old[2] - old[0] + 1, old[3] - old[1] + 1, 0);
    c->r[29].sd[0] = static_cast<int32_t>(sp);
}
}

void Drop(uint32_t drop[MaskWords])
{
    std::fill(drop, drop + MaskWords, 0u);
    if (g_mirror.seenDraw && InRestroom())
    {
        drop[Copy >> 5] |= Bit(Copy);
        drop[Posters >> 5] |= Bit(Posters);
    }
}

void Frame()
{
    g_mirror.driving = true;
    GlowUpdate();
    if (g_mirror.seenDraw && InRestroom())
    {
        BoundsStep();
    }
}

void Stop()
{
    g_mirror.driving = false;
    GlowRestore();
}

void RoomGroup(Ps2Cpu* c, Ps2Function original)
{
    uint32_t a0 = c->r[4].uw[0], ra = c->r[31].uw[0];
    uint32_t group = (a0 - (RoomDraw + RoomGroupTable)) / 12;
    bool ours = ra == GroupReturn && a0 >= RoomDraw + RoomGroupTable && (a0 - (RoomDraw + RoomGroupTable)) % 12 == 0;
    original(c);
    if (!ours)
    {
        return;
    }
    g_mirror.seenDraw = true;
    if (!g_mirror.driving || !InRestroom() || group >= rd8(RoomDraw + RoomGroups))
    {
        return;
    }
    // (the registers as the call left them: the loop's own saved ones are kept by the game's code Draw calls)
    R128 saved[32];
    std::copy(std::begin(c->r), std::end(c->r), saved);
    Draw(c, group);
    std::copy(std::begin(saved), std::end(saved), c->r);
}
}
