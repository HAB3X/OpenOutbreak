// Resident Evil 4's effects in Outbreak (re4_effects_game.h)
#include "re4_effects_game.h"

#include "mods.h"
#include "re4_effects.h"
#include "re4_enemies.h"
#include "re4_objects.h"
#include "re4_pack.h"
#include "sixty_fps.h"

#include "ps2/recomp.h"
#include "ps2/runtime.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace Re4Effects
{
namespace fx = re4::effects;

namespace
{
bool Logging()
{
    static const bool on = std::getenv("BH_RE4_EFFECTS_LOG") != nullptr;
    return on;
}

float ReadF(std::uint32_t at)
{
    std::uint32_t w = rd32(at);
    float f;
    std::memcpy(&f, &w, 4);
    return f;
}

void CallGame(Ps2Cpu* c, std::uint32_t function, std::uint32_t a0, std::uint32_t a1 = 0, std::uint32_t a2 = 0, std::uint32_t a3 = 0)
{
    c->r[4].sd[0] = static_cast<std::int32_t>(a0);
    c->r[5].sd[0] = static_cast<std::int32_t>(a1);
    c->r[6].sd[0] = static_cast<std::int32_t>(a2);
    c->r[7].sd[0] = static_cast<std::int32_t>(a3);
    ps2_call(c, function);
}

// ---- GS memory kept for RE4's textures
//
// The game's GS memory (File 1, measured from GS recordings decoded with every FRAME, ZBUF, TEX0 and upload: the bar at 20 s and
// at 90 s, and the bar's restroom): two 512 x 448 32-bit frame buffers (pages 0-111 and 112-223), a 32-bit Z buffer (224-335),
// and a texture pool in everything left, filled on demand (the bar used pool pages 393-507 and later up to 509, the restroom
// 336-507). No page is unused everywhere, so 16 are kept from the pool, and only while an effect plays: kept all the time, the game
// uploaded its textures again much more often (uploads a vblank over 30 vblanks, 25 s into play: the restroom 27.7 without, 38.0
// with; the bar 4.2 without, 9.8 with), its working set bigger than the pool left to it.
//
// The pool's allocator (read from the recompiled code): fixed regions in six 8-byte records at 0x27E2C0 (flag, start, size in GS
// blocks), handed out from the top at 0x281DF8 (f_0019bf60); above them the textures, a list of 28-byte nodes (512 at 0x27E2F0,
// the list's head at gp - 25092, its count at gp - 25096: +0 prev, +4 next, +8 the texture's record, +12 and +16 copies of its
// first two words (+16 the kind: only 1 and 4 are ever evicted, f_0019e730), +20 its place and +22 its size in blocks, +24 its
// alignment), placed first-fit up to block 0x4000 (f_0019e660), freed by f_0019e1a0 (which tells the texture's record it isn't in
// GS memory any more: its +53 cleared, its +0 set to 4, so the game uploads it again where there's room when it's next drawn).
//
// Kept: one node of the game's own, last in the list, over blocks 0x3E00-0x3FFF (pages 496-511), of kind 0 (never evicted) with no
// texture; the textures in its way freed first by the game's own free. Given back when no effect plays and when the room changes.
constexpr std::uint32_t Nodes = 0x27E2F0, NodeCount = 512;
constexpr int HeadOffset = -25092;
constexpr std::uint32_t FreeNode = 0x0019e1a0, FindFreeNode = 0x0019e140, LinkAfter = 0x0019e220;
constexpr std::uint16_t KeptFrom = 0x3E00, KeptSize = 0x200, PoolEnd = 0x4000;
static_assert(KeptFrom + KeptSize == PoolEnd);
constexpr std::uint32_t AreaList = 0x23BD90;      // the room's trigger areas (Re4Objects' room change test)

std::uint32_t g_kept = 0;          // our node (0: none)

std::uint32_t Head(Ps2Cpu* c) { return rd32(c->r[28].uw[0] + static_cast<std::uint32_t>(HeadOffset)); }

bool OurNode(std::uint32_t node)
{
    return node != 0 && rd16(node + 20) == KeptFrom && rd16(node + 22) == KeptSize && rd32(node + 8) == 0 && rd32(node + 16) == 0;
}

void Give(Ps2Cpu* c)
{
    if (g_kept != 0 && OurNode(g_kept))
    {
        CallGame(c, FreeNode, g_kept);
        if (Logging())
        {
            fprintf(stderr, "re4 effects: GS pages 496-511 given back\n");
        }
    }
    g_kept = 0;
}

bool Keep(Ps2Cpu* c)
{
    if (g_kept != 0 && OurNode(g_kept))
    {
        return true;
    }
    g_kept = 0;
    // the textures in the way given back to the game (it uploads them again elsewhere when it next draws them)
    int freed = 0;
    for (std::uint32_t node = Head(c), guard = 0; node != 0 && guard < NodeCount; guard++)
    {
        std::uint32_t next = rd32(node + 4);
        if (rd16(node + 20) + rd16(node + 22) > KeptFrom)
        {
            CallGame(c, FreeNode, node);
            freed++;
        }
        node = next;
    }
    std::uint32_t tail = 0;
    for (std::uint32_t node = Head(c), guard = 0; node != 0 && guard < NodeCount; guard++, node = rd32(node + 4))
    {
        tail = node;
    }
    CallGame(c, FindFreeNode, Nodes, NodeCount);
    std::uint32_t node = c->r[2].uw[0];
    if (node == 0)
    {
        return false;
    }
    CallGame(c, LinkAfter, tail, node);
    wr32(node + 8, 0);
    wr32(node + 12, 0);
    wr32(node + 16, 0);
    wr16(node + 20, KeptFrom);
    wr16(node + 22, KeptSize);
    wr16(node + 24, 0x20);
    g_kept = node;
    if (Logging())
    {
        fprintf(stderr, "re4 effects: GS pages 496-511 kept (%d of the game's textures given back)\n", freed);
    }
    return true;
}

// ---- the picture's camera
//
// As the game's own draw leaves it (sixty-fps.md): the view at 0x3062E0 and the projection in scratchpad slot 32 (0x70003F00), row
// vectors (a point times the view, times the projection, over w); the screen matrix the VU1 programs use is slot 34 (0x70003F80):
// GS x = 2048 + 256 x, y = 2048 - 224 y, Z = 8388500 (1 - z) (32-bit Z; the game tests GEQUAL, nearer is greater). The picture is
// 512 x 448 (FRAME fbw 8, XYOFFSET 1792, 1824). Measured: a quad put at the player's head drew there, in front of the walls behind.
constexpr std::uint32_t ViewMatrix = 0x3062E0, Projection = 0x70003F00, Screen = 0x70003F80;
constexpr std::uint32_t CameraEyeAt = 0x306338, CameraTargetAt = 0x306344;   // the camera block's eye and point looked at (cm)

struct Camera
{
    float view[4][4], proj[4][4], screen[4][4];

    void Read()
    {
        for (int r = 0; r < 4; r++)
        {
            for (int k = 0; k < 4; k++)
            {
                view[r][k] = ReadF(ViewMatrix + 16 * static_cast<std::uint32_t>(r) + 4 * static_cast<std::uint32_t>(k));
                proj[r][k] = ReadF(Projection + 16 * static_cast<std::uint32_t>(r) + 4 * static_cast<std::uint32_t>(k));
                screen[r][k] = ReadF(Screen + 16 * static_cast<std::uint32_t>(r) + 4 * static_cast<std::uint32_t>(k));
            }
        }
    }
    void ToView(const float p[3], float out[3]) const
    {
        for (int k = 0; k < 3; k++)
        {
            out[k] = p[0] * view[0][k] + p[1] * view[1][k] + p[2] * view[2][k] + view[3][k];
        }
    }
    // GS x, y (12.4's pixels, 2048 the middle) and Z of a view-space point; false behind the near plane
    bool ToScreen(const float v[3], float& x, float& y, std::uint32_t& z) const
    {
        float clip[4];
        for (int k = 0; k < 4; k++)
        {
            clip[k] = v[0] * proj[0][k] + v[1] * proj[1][k] + v[2] * proj[2][k] + proj[3][k];
        }
        if (clip[3] <= 1e-3f)
        {
            return false;
        }
        float nx = clip[0] / clip[3], ny = clip[1] / clip[3], nz = clip[2] / clip[3];
        x = nx * screen[0][0] + screen[3][0];
        y = ny * screen[1][1] + screen[3][1];
        float zf = nz * screen[2][2] + screen[3][2];
        z = zf <= 0.0f ? 0u : static_cast<std::uint32_t>(std::min(zf, 4294967040.0f));
        return true;
    }
};

// ---- GS packets into the game's picture
//
// The game's packet space and its picture's chain (as its drawing environment's packet, f_0019fee0): f_0018d850(bytes, alignment)
// takes space in the packet buffer, f_0018ca60(0, address, pointer, list) adds a packet to the picture's chain list (0x281AF0); a
// packet is its DMA tag (END, its quadwords) with VIF NOP and DIRECT (its quadwords), then GIF data
constexpr std::uint32_t TakePacket = 0x0018d850, AddPacket = 0x0018ca60, ChainList = 0x281AF0;

// GS registers
// HOST_3D (the runtime's, hw/gs/gs.h): our primitives come through the EE's packets (path 2), which widescreen otherwise takes for
// the game's 2D and squeezes into the middle 4:3 (gswide.cpp); written 1 before them and 0 after, they're drawn as the 3D
constexpr std::uint8_t HOST_3D = 0x7F;
constexpr std::uint8_t PRIM = 0x00, RGBAQ = 0x01, UV = 0x03, XYZ2 = 0x05, TEX0_1 = 0x06, CLAMP_1 = 0x08, TEX1_1 = 0x14, TEXFLUSH = 0x3F,
                       ALPHA_1 = 0x42, TEST_1 = 0x47, ZBUF_1 = 0x4E, BITBLTBUF = 0x50, TRXPOS = 0x51, TRXREG = 0x52, TRXDIR = 0x53;
// the game's Z buffer as its own packets set it (page 224, 32-bit), Z written or not
constexpr std::uint64_t ZbufWrite = 0x300000E0ull, ZbufNoWrite = 0x1300000E0ull;

class Packet
{
public:
    void AD(std::uint8_t reg, std::uint64_t value)
    {
        if (chunks_.empty() || chunks_.back().kind != Kind::Packed)
        {
            chunks_.push_back({Kind::Packed, 0, {}});
        }
        chunks_.back().qwords.push_back({value, reg});
    }
    // two registers in one quadword (GIF REGLIST): a vertex's UV and XYZ2, a third of the PACKED stream's size
    void Pair(std::uint8_t first, std::uint64_t a, std::uint8_t second, std::uint64_t b)
    {
        std::uint8_t regs = static_cast<std::uint8_t>(first | second << 4);
        if (chunks_.empty() || chunks_.back().kind != Kind::RegList || chunks_.back().regs != regs)
        {
            chunks_.push_back({Kind::RegList, regs, {}});
        }
        chunks_.back().qwords.push_back({a, b});
    }
    void Image(const std::uint8_t* data, std::size_t bytes)
    {
        Chunk chunk{Kind::Image, 0, {}};
        for (std::size_t at = 0; at < bytes; at += 16)
        {
            std::uint64_t lo = 0, hi = 0;
            std::uint8_t q[16] = {};
            std::memcpy(q, data + at, std::min<std::size_t>(16, bytes - at));
            std::memcpy(&lo, q, 8);
            std::memcpy(&hi, q + 8, 8);
            chunk.qwords.push_back({lo, hi});
        }
        chunks_.push_back(std::move(chunk));
    }
    bool Empty() const { return chunks_.empty(); }
    // copied into the game's packet space and added to the picture's chain: in packets of at most PacketMost quadwords, each its GIF
    // tags of at most that many (a tag's NLOOP holds 15 bits, a DMA tag's and VIF DIRECT's count 16: a bigger frame, as a posed
    // enemy's model of thousands of triangles, wrapped them and drew garbage), the last tag of each packet its EOP
    void Send(Ps2Cpu* c)
    {
        constexpr std::size_t PacketMost = 0x7000;
        struct Piece
        {
            Kind kind;
            std::uint8_t regs;
            const std::pair<std::uint64_t, std::uint64_t>* qwords;
            std::size_t count;
        };
        std::vector<Piece> pieces;
        for (const auto& chunk : chunks_)
        {
            for (std::size_t from = 0; from < chunk.qwords.size(); from += PacketMost - 1)
            {
                pieces.push_back({chunk.kind, chunk.regs, chunk.qwords.data() + from, std::min(PacketMost - 1, chunk.qwords.size() - from)});
            }
        }
        for (std::size_t first = 0; first < pieces.size();)
        {
            std::size_t last = first, qwc = 1 + pieces[first].count;
            while (last + 1 < pieces.size() && qwc + 1 + pieces[last + 1].count <= PacketMost)
            {
                qwc += 1 + pieces[++last].count;
            }
            CallGame(c, TakePacket, static_cast<std::uint32_t>((qwc + 1) * 16), 16);
            std::uint32_t at = c->r[2].uw[0];
            if (at == 0)
            {
                fprintf(stderr, "re4 effects: no packet space for %zu quadwords: the rest of this picture's effects not drawn\n", qwc);
                break;
            }
            wr32(at, 0xF0000000u | static_cast<std::uint32_t>(qwc));
            wr32(at + 4, 0);
            wr32(at + 8, 0);
            wr32(at + 12, 0x51000000u | static_cast<std::uint32_t>(qwc));
            std::uint32_t q = at + 16;
            auto put = [&](std::uint64_t lo, std::uint64_t hi) {
                wr32(q, static_cast<std::uint32_t>(lo));
                wr32(q + 4, static_cast<std::uint32_t>(lo >> 32));
                wr32(q + 8, static_cast<std::uint32_t>(hi));
                wr32(q + 12, static_cast<std::uint32_t>(hi >> 32));
                q += 16;
            };
            for (std::size_t i = first; i <= last; i++)
            {
                const Piece& piece = pieces[i];
                std::uint64_t eop = i == last ? 1ull << 15 : 0;
                std::uint64_t nloop = piece.count;
                if (piece.kind == Kind::Image)
                {
                    put(nloop | eop | (2ull << 58), 0);                       // IMAGE
                }
                else if (piece.kind == Kind::RegList)
                {
                    put(nloop | eop | (1ull << 58) | (2ull << 60), piece.regs);   // REGLIST, two registers
                }
                else
                {
                    put(nloop | eop | (1ull << 60), 0xE);                     // PACKED, one register: A+D
                }
                for (std::size_t k = 0; k < piece.count; k++)
                {
                    put(piece.qwords[k].first, piece.qwords[k].second);
                }
            }
            CallGame(c, AddPacket, 0, at & 0x0FFFFFFF, at, ChainList);
            first = last + 1;
        }
        chunks_.clear();
    }

private:
    enum class Kind
    {
        Packed,
        Image,
        RegList
    };
    struct Chunk
    {
        Kind kind;
        std::uint8_t regs;
        std::vector<std::pair<std::uint64_t, std::uint64_t>> qwords;
    };
    std::vector<Chunk> chunks_;
};

std::uint64_t Xyz(float x, float y, std::uint32_t z)
{
    auto fixed = [](float v) { return static_cast<std::uint64_t>(std::clamp(v * 16.0f, 0.0f, 65535.0f)); };
    return fixed(x) | (fixed(y) << 16) | (static_cast<std::uint64_t>(z) << 32);
}

std::uint64_t Uv(float u, float v)
{
    auto fixed = [](float t) { return static_cast<std::uint64_t>(std::clamp(t * 16.0f, 0.0f, 16383.0f)); };
    return fixed(u) | (fixed(v) << 16);
}

// GS ALPHA for RE4's blend types (esp_sub.cpp's bl table, GX's factors): 0 (Cs - Cd) As + Cd; 1 Cs As + Cd; 2 Cs + Cd. Types 3-5 are
// GX colour products the GS can't make (dst x src): drawn as type 0
std::uint64_t Alpha(int blend)
{
    switch (blend)
    {
    case 1:
        return 0 | (2 << 2) | (0 << 4) | (1 << 6);
    case 2:
        return 0 | (2 << 2) | (2 << 4) | (1 << 6) | (128ull << 32);
    default:
        return 0 | (1 << 2) | (0 << 4) | (1 << 6);
    }
}

int Log2Up(int v)
{
    int n = 0;
    while ((1 << n) < v)
    {
        n++;
    }
    return n;
}

// ---- RE4's textures in the kept pages, uploaded for each picture
//
// 8-bit with a 32-bit palette (PSMT8, CLUT PSMCT32 CSM1), as re4_effects.py writes them: the pages 496-509 for the pictures (a page
// a texture up to 128 x 64, more for bigger), 510-511 for their palettes (four blocks each: 16 of them); alpha halved (the GS's 0x80
// is 1)
constexpr std::uint32_t TextureBlocks = KeptFrom, PaletteBlocks = KeptFrom + 14 * 32, PaletteBlocksEnd = PoolEnd;

struct Placed
{
    std::uint32_t block = 0, width = 0;     // TBP0 and TBW
    std::uint32_t palette = 0;              // CBP
    int tw = 0, th = 0;
};

class Uploads
{
public:
    void Start()
    {
        placed_.clear();
        nextBlock_ = TextureBlocks;
        nextPalette_ = PaletteBlocks;
    }
    // the picture's place in GS memory, uploaded into `packet` the first time this picture; false when the pages are full
    bool Place(Packet& packet, const fx::Picture& pic, const void* key, Placed& out)
    {
        auto it = placed_.find(key);
        if (it != placed_.end())
        {
            out = it->second;
            return true;
        }
        if (pic.indices.empty() || pic.palette.size() != 1024)
        {
            return false;
        }
        std::uint32_t tbw = std::max<std::uint32_t>(2, ((static_cast<std::uint32_t>(pic.width) + 63) / 64 + 1) & ~1u);
        std::uint32_t pages = (tbw / 2) * ((static_cast<std::uint32_t>(pic.height) + 63) / 64);
        if (nextBlock_ + pages * 32 > PaletteBlocks || nextPalette_ + 4 > PaletteBlocksEnd)
        {
            return false;
        }
        Placed p;
        p.block = nextBlock_;
        p.width = tbw;
        p.palette = nextPalette_;
        p.tw = Log2Up(pic.width);
        p.th = Log2Up(pic.height);
        nextBlock_ += pages * 32;
        nextPalette_ += 4;
        // the indices
        packet.AD(BITBLTBUF, (static_cast<std::uint64_t>(p.block) << 32) | (static_cast<std::uint64_t>(tbw) << 48) | (0x13ull << 56));
        packet.AD(TRXPOS, 0);
        packet.AD(TRXREG, static_cast<std::uint64_t>(pic.width) | (static_cast<std::uint64_t>(pic.height) << 32));
        packet.AD(TRXDIR, 0);
        packet.Image(pic.indices.data(), pic.indices.size());
        // the palette: CSM1's order (entries 8-15 and 16-23 of each 32 swapped), alpha halved
        std::uint8_t clut[1024];
        for (int i = 0; i < 256; i++)
        {
            int from = (i & ~0x18) | ((i & 0x08) << 1) | ((i & 0x10) >> 1);
            std::memcpy(&clut[i * 4], &pic.palette[static_cast<std::size_t>(from) * 4], 4);
            clut[i * 4 + 3] = static_cast<std::uint8_t>((pic.palette[static_cast<std::size_t>(from) * 4 + 3] + 1) / 2);
        }
        packet.AD(BITBLTBUF, (static_cast<std::uint64_t>(p.palette) << 32) | (1ull << 48) | (0x00ull << 56));
        packet.AD(TRXPOS, 0);
        packet.AD(TRXREG, 16ull | (16ull << 32));
        packet.AD(TRXDIR, 0);
        packet.Image(clut, sizeof(clut));
        packet.AD(TEXFLUSH, 0);
        placed_[key] = p;
        out = p;
        return true;
    }

private:
    std::map<const void*, Placed> placed_;
    std::uint32_t nextBlock_ = TextureBlocks, nextPalette_ = PaletteBlocks;
};

std::uint64_t Tex0(const Placed& p)
{
    return p.block | (static_cast<std::uint64_t>(p.width) << 14) | (0x13ull << 20) | (static_cast<std::uint64_t>(p.tw) << 26) |
           (static_cast<std::uint64_t>(p.th) << 30) | (1ull << 34) | (0ull << 35) | (static_cast<std::uint64_t>(p.palette) << 37) | (1ull << 61);
}

// ---- the effects
//
// RE4's units are millimetres (Outbreak's centimetres x 10); an effect's owner is a character's or an enemy's record
constexpr float MillimetresPerUnit = 10.0f;
constexpr std::uint32_t PlayerRecord = 0x476DD0;
constexpr std::uint32_t PlaceX = 0x38, PlaceY = 0x3C, PlaceZ = 0x40, Facing = 0x92;
constexpr std::uint32_t Enemies = 0x3FFCA0, EnemySize = 0xD90, EnemyCount = 50;

// An enemy's hit spheres (docs/research/re4-weapons.md): a table of 20 byte entries at +0x1D8 (offset x, y, z, the radius at +12,
// the bone at +16), their count at +0x1E0, their places this frame at +0x1DC (12 bytes each, the room's centimetres)
constexpr std::uint32_t Spheres = 0x1D8, SpherePlaces = 0x1DC, SphereCount = 0x1E0, SphereSize = 20, SphereRadius = 12, SphereBone = 16;

bool IsEnemy(std::uint32_t record)
{
    return record >= Enemies && record < Enemies + EnemySize * EnemyCount && (record - Enemies) % EnemySize == 0;
}

float Turn(std::uint32_t record) { return static_cast<float>(rd16(record + Facing)) * (6.28318531f / 65536.0f); }

// The sphere's centre this frame and its radius (millimetres); false when the enemy has no such sphere
bool Sphere(std::uint32_t record, int sphere, fx::Vec3& centre, float& radius)
{
    std::uint32_t table = rd32(record + Spheres), places = rd32(record + SpherePlaces);
    if (table == 0 || places == 0 || sphere < 0 || sphere >= rd8(record + SphereCount))
    {
        return false;
    }
    std::uint32_t at = places + 12 * static_cast<std::uint32_t>(sphere);
    centre = {ReadF(at) * MillimetresPerUnit, ReadF(at + 4) * MillimetresPerUnit, ReadF(at + 8) * MillimetresPerUnit};
    radius = ReadF(table + SphereSize * static_cast<std::uint32_t>(sphere) + SphereRadius) * MillimetresPerUnit;
    return true;
}

// An enemy without RE4 bones (a plain zombie): RE4's hips (0), chest (3) and head (4) taken as its hit spheres on the same places
// (a zombie's three: bones 3, 10 and 0x15), turned by its facing; false for any other part
bool SpherePart(std::uint32_t record, int part, fx::Mtx& world)
{
    int bone = part == 0 ? 3 : part == 3 ? 10 : part == 4 ? 0x15 : -1;
    std::uint32_t table = rd32(record + Spheres);
    for (int k = 0; bone >= 0 && table != 0 && k < rd8(record + SphereCount); k++)
    {
        fx::Vec3 centre;
        float radius;
        if (rd8(table + SphereSize * static_cast<std::uint32_t>(k) + SphereBone) == bone && Sphere(record, k, centre, radius))
        {
            world = fx::RotMatrix({0, Turn(record), 0});
            for (int r = 0; r < 3; r++)
            {
                world[r][3] = centre[r];
            }
            return true;
        }
    }
    return false;
}

class OutbreakHost final : public fx::Host
{
public:
    // An RE4 enemy's part: its pack skeleton's bone as posed (Re4Enemies::PartWorld). For testing on the player (BH_RE4_EFFECTS_TEST),
    // who has no RE4 bones: a standing body's parts at his place by height (0 the hips 1000 mm up, 3 the chest 1450, 4 the neck 1600)
    bool Part(const void* owner, int part, fx::Mtx& world) const override
    {
        std::uint32_t record = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(owner));
        if (record == 0 || part < 0)
        {
            return false;
        }
        float w[3][4];
        if (Re4Enemies::PartWorld(record, part, w))
        {
            for (int r = 0; r < 3; r++)
            {
                for (int k = 0; k < 4; k++)
                {
                    world[r][k] = w[r][k];
                }
            }
            return true;
        }
        if (IsEnemy(record))
        {
            return SpherePart(record, part, world);
        }
        if (record != PlayerRecord || std::getenv("BH_RE4_EFFECTS_TEST") == nullptr)
        {
            return false;
        }
        static const float heights[] = {1000, 1100, 1300, 1450, 1600, 1700};
        world = fx::RotMatrix({0, OwnerTurn(owner)[1], 0});
        world[0][3] = ReadF(record + PlaceX) * MillimetresPerUnit;
        world[1][3] = ReadF(record + PlaceY) * MillimetresPerUnit + heights[std::min(part, 5)];
        world[2][3] = ReadF(record + PlaceZ) * MillimetresPerUnit;
        return true;
    }
    int PartCount(const void* owner) const override { return owner != nullptr ? 34 : 0; }
    fx::Vec3 OwnerTurn(const void* owner) const override
    {
        return {0.0f, Turn(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(owner))), 0.0f};
    }
    float Floor(const fx::Vec3& place) const override
    {
        float h;
        constexpr float Above = 60.0f;      // getFloor_attr's ray from 600 mm over the place
        if (!Re4Objects::GroundHeight(place[0] / MillimetresPerUnit, place[1] / MillimetresPerUnit, place[2] / MillimetresPerUnit, Above, h))
        {
            return -100000.0f;
        }
        return h * MillimetresPerUnit;
    }
    fx::Vec3 CameraEye() const override { return Scaled(CameraEyeAt); }
    fx::Vec3 CameraTarget() const override { return Scaled(CameraTargetAt); }
    fx::Vec3 CameraUp() const override { return {0, 1, 0}; }

private:
    static fx::Vec3 Scaled(std::uint32_t at)
    {
        return {ReadF(at) * MillimetresPerUnit, ReadF(at + 4) * MillimetresPerUnit, ReadF(at + 8) * MillimetresPerUnit};
    }
};

struct State
{
    fx::Library library;
    std::unique_ptr<fx::Player> player;
    OutbreakHost host;
    bool tried = false;
    std::uint32_t room = 0;
    int quietSteps = 0;
    // the room's CTRL12_ID_BIGEFF (ctrl12.cpp: one per room, counted down each frame): steps left in which a big burst plays the
    // smaller one instead
    int bigBurst = 0;
    // models shown by ShowModel: the ones placed during this step (drawn once it has stepped) and the last step's (drawn now)
    struct Shown
    {
        std::uint32_t key = 0;
        fx::ModelDraw draw;
    };
    std::vector<Shown> shown, shownNext;
};

State g_state;

// BH_RE4_EFFECTS_TIMING: each second, the wall time between game steps and the time our draw took (ms: the most and the mean),
// labelled by what the effects did in it (none, the second after GS pages were taken, playing)
struct Timing
{
    using clock = std::chrono::steady_clock;
    bool on = std::getenv("BH_RE4_EFFECTS_TIMING") != nullptr;
    clock::time_point lastStep{}, secondStart = clock::now(), keptAt{};
    double stepMax = 0, stepSum = 0, drawMax = 0, drawSum = 0;
    int steps = 0, draws = 0;
    bool busy = false;

    void Step()
    {
        if (!on)
        {
            return;
        }
        auto now = clock::now();
        if (lastStep != clock::time_point{})
        {
            double ms = std::chrono::duration<double, std::milli>(now - lastStep).count();
            stepMax = std::max(stepMax, ms);
            stepSum += ms;
            steps++;
        }
        lastStep = now;
        if (now - secondStart >= std::chrono::seconds(1))
        {
            const char* what = !busy ? "no effect" : (now - keptAt < std::chrono::milliseconds(1500) ? "burst" : "playing");
            fprintf(stderr, "re4 effects timing (%s): step ms max %.1f mean %.1f; draw ms max %.2f mean %.2f\n", what, stepMax,
                    steps ? stepSum / steps : 0.0, drawMax, draws ? drawSum / draws : 0.0);
            stepMax = stepSum = drawMax = drawSum = 0;
            steps = draws = 0;
            busy = false;
            secondStart = now;
        }
    }
    void Draw(double ms, bool effects)
    {
        if (!on)
        {
            return;
        }
        drawMax = std::max(drawMax, ms);
        drawSum += ms;
        draws++;
        busy = busy || effects;
    }
};

Timing g_timing;

fx::Player* Player()
{
    if (!g_state.tried)
    {
        g_state.tried = true;
        std::filesystem::path folder = Re4Pack::Folder() / "effects";
        std::string error;
        // the Ganado's effects (EFF_EM10) and the common ones (EFF_CORE, whose textures em10's sets use too)
        bool ok = !Re4Pack::Folder().empty() && g_state.library.Load(folder, "em10", 16, error) && g_state.library.Load(folder, "Core", 0, error);
        if (!ok)
        {
            fprintf(stderr, "re4 effects: none (%s)\n", error.empty() ? "no RE4 pack" : error.c_str());
            return nullptr;
        }
        g_state.player = std::make_unique<fx::Player>(g_state.library);
        // the Ganados' weapons out of the hand (ShowModel), written with the enemy pack (tools/guest/re4_as_enemy.py's
        // weapons_written), and the bodies the enemies draw themselves (ShowPosed: its DRAWN_MODELS, emNN/model.efm): none drawn
        // without them, the effects play on
        if (!g_state.library.LoadModels(Re4Pack::Folder() / "em10" / "weapons.efm", error))
        {
            fprintf(stderr, "re4 effects: no weapon models (%s)\n", error.c_str());
        }
        for (const char* module : {"em25"})
        {
            std::filesystem::path drawn = Re4Pack::Folder() / module / "model.efm";
            if (std::filesystem::exists(drawn) && !g_state.library.LoadModels(drawn, error))
            {
                fprintf(stderr, "re4 effects: %s\n", error.c_str());
            }
        }
        // the Plaga's and the Regenerador's own effects (EFF_EM25, EFF_EM36), when their packs' are written
        for (auto [module, owner] : {std::pair{"em25", 29}, std::pair{"em36", 45}})
        {
            if (!g_state.library.Load(folder, module, owner, error))
            {
                fprintf(stderr, "re4 effects: none of %s's (%s)\n", module, error.c_str());
            }
        }
    }
    return g_state.player.get();
}

bool Busy(const fx::Frame& f) { return !f.sprites.empty() || !f.strips.empty() || !f.models.empty(); }

float Lerp(float a, float b, float t) { return a + (b - a) * t; }

void DrawFrame(Ps2Cpu* c, const fx::Frame& frame, const fx::Library& lib)
{
    Camera cam;
    cam.Read();
    float t = SixtyFps::DrawingHalfway() ? 0.5f : 1.0f;
    Packet packet;
    Uploads uploads;
    uploads.Start();
    packet.AD(HOST_3D, 1);
    packet.AD(TEST_1, 1 | (6 << 1) | (1 << 4) | (1ull << 16) | (2ull << 17));     // alpha over 1 (RE4's alpha compare), Z GEQUAL
    packet.AD(TEX1_1, (1 << 5) | (1 << 6));                                       // bilinear
    packet.AD(CLAMP_1, 1 | (1 << 2));
    int skipped = 0;

    // the models first (their parts write Z), then the sprites and strips far to near, Z tested only (CommonStateSet)
    packet.AD(ZBUF_1, ZbufWrite);
    for (const auto& m : frame.models)
    {
        const fx::Model* model = lib.FindModel(m.model);
        if (model == nullptr || m.bones.size() != model->bones.size())
        {
            continue;
        }
        // each bone's matrix (the halfway picture's between the step before's and this step's), RE4's millimetres to Outbreak's
        std::vector<fx::Mtx> bones(m.bones.size());
        for (std::size_t b = 0; b < bones.size(); b++)
        {
            for (int r = 0; r < 3; r++)
            {
                for (int k = 0; k < 4; k++)
                {
                    bones[b][r][k] = Lerp(m.before[b][r][k], m.bones[b][r][k], t) / (k == 3 ? MillimetresPerUnit : 1.0f);
                }
            }
        }
        // the model's fade (obj05's invisible_factor) as the vertices' alpha, blended over the scene (its own colour not used: how
        // the model's draw uses it isn't established)
        std::uint64_t rgbaq = 0x80 | (0x80ull << 8) | (0x80ull << 16) | (static_cast<std::uint64_t>(std::clamp(m.fade * 128.0f, 0.0f, 128.0f)) << 24) |
                              (0x3F800000ull << 32);
        int texture = -1;
        for (const auto& tri : model->triangles)
        {
            if (static_cast<std::size_t>(tri.bone) >= bones.size() || static_cast<std::size_t>(tri.texture) >= model->textures.size())
            {
                continue;
            }
            const fx::Picture& pic = model->textures[static_cast<std::size_t>(tri.texture)];
            float x[3], y[3];
            std::uint32_t z[3];
            bool ok = true;
            for (int k = 0; k < 3 && ok; k++)
            {
                fx::Vec3 local = {tri.corners[k].place[0] / MillimetresPerUnit, tri.corners[k].place[1] / MillimetresPerUnit,
                                  tri.corners[k].place[2] / MillimetresPerUnit};
                fx::Vec3 world = fx::Apply(bones[static_cast<std::size_t>(tri.bone)], local);
                float w[3] = {world[0], world[1], world[2]}, v[3];
                cam.ToView(w, v);
                ok = cam.ToScreen(v, x[k], y[k], z[k]);
            }
            if (!ok)
            {
                continue;
            }
            if (tri.texture != texture)
            {
                Placed placed;
                if (!uploads.Place(packet, pic, &pic, placed))
                {
                    skipped++;
                    break;
                }
                packet.AD(TEX0_1, Tex0(placed));
                packet.AD(ALPHA_1, Alpha(0));
                texture = tri.texture;
                // a list of textured, blended triangles (UV in texels), one colour for the model: each three vertices one
                packet.AD(PRIM, 3 | (1 << 4) | (1 << 6) | (1 << 8));
                packet.AD(RGBAQ, rgbaq);
            }
            for (int k = 0; k < 3; k++)
            {
                packet.Pair(UV, Uv(tri.corners[k].u * static_cast<float>(pic.width), tri.corners[k].v * static_cast<float>(pic.height)),
                            XYZ2, Xyz(x[k], y[k], z[k]));
            }
        }
    }
    packet.AD(ZBUF_1, ZbufNoWrite);

    struct Item
    {
        float depth;
        const fx::SpriteDraw* sprite;
    };
    std::vector<Item> order;
    for (const auto& s : frame.sprites)
    {
        float p[3] = {Lerp(s.before[0], s.place[0], t) / MillimetresPerUnit, Lerp(s.before[1], s.place[1], t) / MillimetresPerUnit,
                      Lerp(s.before[2], s.place[2], t) / MillimetresPerUnit};
        float v[3];
        cam.ToView(p, v);
        order.push_back({v[2], &s});
    }
    std::sort(order.begin(), order.end(), [](const Item& a, const Item& b) { return a.depth < b.depth; });     // (view z: far first)
    for (const auto& item : order)
    {
        const fx::SpriteDraw& s = *item.sprite;
        const fx::Texture* tex = lib.FindTexture(s.texture);
        if (tex == nullptr || s.pattern >= static_cast<int>(tex->patterns.size()))
        {
            continue;
        }
        const fx::Picture& pic = tex->patterns[static_cast<std::size_t>(s.pattern)];
        Placed placed;
        if (!uploads.Place(packet, pic, &pic, placed))
        {
            skipped++;
            continue;
        }
        float centre[3] = {Lerp(s.before[0], s.place[0], t) / MillimetresPerUnit, Lerp(s.before[1], s.place[1], t) / MillimetresPerUnit,
                           Lerp(s.before[2], s.place[2], t) / MillimetresPerUnit};
        float view[3];
        cam.ToView(centre, view);
        const float corner[4][2] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}};       // (a strip: 0 1 2 3)
        float x[4], y[4];
        std::uint32_t z[4];
        bool ok = true;
        for (int i = 0; i < 4 && ok; i++)
        {
            float lx = (s.anchorX + corner[i][0]) * s.sizeX * (s.flipS ? -1.0f : 1.0f) / MillimetresPerUnit;
            float ly = (s.anchorY + corner[i][1]) * s.sizeY * (s.flipT ? -1.0f : 1.0f) / MillimetresPerUnit;
            float q[3];
            if (s.facing)
            {
                float cz = std::cos(s.turnZ), sz = std::sin(s.turnZ);
                q[0] = view[0] + lx * cz - ly * sz;
                q[1] = view[1] + lx * sz + ly * cz;
                q[2] = view[2];
            }
            else
            {
                fx::Vec3 o = fx::ApplySR(s.turn, {lx, ly, 0});
                float w[3] = {centre[0] + o[0], centre[1] + o[1], centre[2] + o[2]};
                cam.ToView(w, q);
            }
            ok = cam.ToScreen(q, x[i], y[i], z[i]);
        }
        if (!ok)
        {
            continue;
        }
        // the colour: the texture modulated (the GS's 0x80 is 1, so twice at most), alpha halved likewise
        auto channel = [](float m) { return static_cast<std::uint64_t>(std::clamp(m * 128.0f, 0.0f, 255.0f)); };
        std::uint64_t rgbaq = channel(s.modulate[0]) | (channel(s.modulate[1]) << 8) | (channel(s.modulate[2]) << 16) |
                              (channel(s.modulate[3]) << 24) | (0x3F800000ull << 32);
        packet.AD(TEX0_1, Tex0(placed));
        packet.AD(ALPHA_1, Alpha(s.blend));
        packet.AD(PRIM, 4 | (1 << 4) | (1 << 6) | (1 << 8));       // a textured, blended triangle strip, UV in texels
        for (int i = 0; i < 4; i++)
        {
            packet.AD(RGBAQ, rgbaq);
            packet.AD(UV, Uv(corner[i][0] * static_cast<float>(pic.width), (1.0f - corner[i][1]) * static_cast<float>(pic.height)));
            packet.AD(XYZ2, Xyz(x[i], y[i], z[i]));
        }
    }
    skipped += static_cast<int>(frame.strips.size());      // (the trail strips: none in the effects played so far)
    packet.AD(HOST_3D, 0);
    packet.Send(c);
    if (Logging() && skipped > 0)
    {
        static int n = 0;
        if (n++ % 60 == 0)
        {
            fprintf(stderr, "re4 effects: %d pieces not drawn (no room, or a kind not drawn yet)\n", skipped);
        }
    }
}
}

namespace
{
bool DrawEffects(Ps2Cpu* c);
}

bool Spawn(int owner, int set, std::uint32_t record, int part, const float* placeCm, const float* turn)
{
    fx::Player* p = Player();
    if (p == nullptr)
    {
        return false;
    }
    fx::Vec3 place{}, rot{};
    if (placeCm != nullptr)
    {
        place = {placeCm[0] * MillimetresPerUnit, placeCm[1] * MillimetresPerUnit, placeCm[2] * MillimetresPerUnit};
    }
    if (turn != nullptr)
    {
        rot = {turn[0], turn[1], turn[2]};
    }
    const void* model = record != 0 ? reinterpret_cast<const void*>(static_cast<std::uintptr_t>(record)) : nullptr;
    return p->Spawn(owner, set, model, part, placeCm != nullptr ? &place : nullptr, turn != nullptr ? &rot : nullptr);
}

namespace
{
constexpr int Em10 = 16;            // EFF_EM10
constexpr int BigBurstSteps = 0x2D;  // Ctrl12Set(.., CTRL12_ID_BIGEFF, 0x2D)

fx::Vec3 CameraPlace() { return {ReadF(CameraEyeAt) * MillimetresPerUnit, ReadF(CameraEyeAt + 4) * MillimetresPerUnit, ReadF(CameraEyeAt + 8) * MillimetresPerUnit}; }

float Distance2(const fx::Vec3& a, const fx::Vec3& b)
{
    float d = 0;
    for (int k = 0; k < 3; k++)
    {
        d += (a[k] - b[k]) * (a[k] - b[k]);
    }
    return d;
}

// GetXZAngle (sub2.cpp): the turn about y from one place toward another
float XZAngle(const fx::Vec3& from, const fx::Vec3& to) { return std::atan2(to[0] - from[0], to[2] - from[2]); }

// An owner's part 0 in the world (getPartsPtr(0)->world), or its place when it has none
fx::Vec3 Root(std::uint32_t record)
{
    fx::Mtx m;
    if (g_state.host.Part(reinterpret_cast<const void*>(static_cast<std::uintptr_t>(record)), 0, m))
    {
        return {m[0][3], m[1][3], m[2][3]};
    }
    return {ReadF(record + PlaceX) * MillimetresPerUnit, ReadF(record + PlaceY) * MillimetresPerUnit, ReadF(record + PlaceZ) * MillimetresPerUnit};
}

bool SpawnAt(int set, const fx::Vec3& placeMm, float turnY)
{
    float place[3] = {placeMm[0] / MillimetresPerUnit, placeMm[1] / MillimetresPerUnit, placeMm[2] / MillimetresPerUnit};
    float turn[3] = {0.0f, turnY, 0.0f};
    return Spawn(Em10, set, 0, -1, place, turn);
}

// em10BloodSet's set for an unarmoured Ganado (em10.cpp: its m_Wep switch), 0 for none. No room of Outbreak's is RE4's water
// (ChkWaterEffectEnable), so the dry sets
int BloodSetOf(int weapon, bool near, float cameraDistance2)
{
    switch (weapon)
    {
    case 1: case 2: case 3: case 4: case 0x11: case 0x19: case 0x1C: case 0x1F: case 0x20: case 0x26: case 0x2B:
        return 1;
    case 0x10: case 0x1A:
        return 0x29;
    case 0xB: case 0xC: case 0x1B: case 0x1D: case 0x27:
        return 0xC;
    case 7: case 8: case 0x21:
        if (!near)
        {
            return 1;
        }
        if (g_state.bigBurst > 0)
        {
            return cameraDistance2 < 16000000.0f ? 0x37 : 0x35;
        }
        g_state.bigBurst = BigBurstSteps;
        return cameraDistance2 < 16000000.0f ? 0x36 : 2;
    case 9: case 0xA: case 0x28:
        return 0x87;
    default:
        return 0;
    }
}
}

void EnemyHit(std::uint32_t record, int sphere, int weapon, const float fromMm[3], bool near, bool headLost)
{
    if (Mods::Original() || Player() == nullptr)
    {
        return;
    }
    if (headLost)
    {
        // em10LostHead(em, 0 or 1, 0) where the head can go (em10LostHeadCk: every country but Japan): the big burst, or the smaller
        // one within 45 steps of another, then the neck's
        bool big = g_state.bigBurst == 0;
        if (big)
        {
            g_state.bigBurst = BigBurstSteps;
        }
        Spawn(Em10, big ? 3 : 0x34, record, -1, nullptr, nullptr);
        Spawn(Em10, 6, record, -1, nullptr, nullptr);
        return;
    }
    // em10BloodSet -> EmDmBloodSet2(em, EFF_EM10, set): at the damage place, turned toward where the shot came from (EmGetDmPos with
    // the struck sphere as its part: an upright capsule of no height, so the place is on the sphere's side facing the shooter)
    fx::Vec3 centre;
    float radius;
    if (!Sphere(record, sphere, centre, radius))
    {
        return;
    }
    fx::Vec3 from = {fromMm[0], fromMm[1], fromMm[2]};
    int set = BloodSetOf(weapon, near, Distance2(CameraPlace(), Root(record)));
    if (set == 0)
    {
        return;
    }
    float dx = from[0] - centre[0], dz = from[2] - centre[2], length = std::sqrt(dx * dx + dz * dz);
    if (length == 0.0f)
    {
        dx = 1.0f, dz = 0.0f, length = 1.0f;
    }
    fx::Vec3 place = {centre[0] + radius * dx / length, centre[1], centre[2] + radius * dz / length};
    float turn = XZAngle(centre, from);
    SpawnAt(set, place, turn);
    static std::uint32_t seed = 0x2545F491u;    // RE4's Rnd() & 3: one rifle hit in four also throws the chunk
    seed = seed * 0x19660D + 0x3C6EF35F;
    if (set == 0xC && ((seed >> 16) & 3) == 0)
    {
        float place3[3] = {place[0] / MillimetresPerUnit, place[1] / MillimetresPerUnit, place[2] / MillimetresPerUnit};
        Spawn(Em10, 0xD, 0, -1, place3, nullptr);
    }
}

void HeadKept(std::uint32_t record)
{
    if (Mods::Original() || Player() == nullptr)
    {
        return;
    }
    // em10LostHead(em, 0 or 1, 0) where the head can't go (em10LostHeadCk false): set 0xA0 on the head, the head left on
    Spawn(Em10, 0xA0, record, -1, nullptr, nullptr);
}

void BlownApart(std::uint32_t record)
{
    if (Mods::Original() || Player() == nullptr)
    {
        return;
    }
    // em10_R1_Die_Bomb as its timer runs out (r_no_3 0): seen from within 2 m, the gibs (0x47) at its feet turned from its hips toward
    // the camera; else the far burst (0x30) on its body
    fx::Vec3 root = Root(record), camera = CameraPlace();
    if (Distance2(camera, root) < 4000000.0f)
    {
        fx::Vec3 feet = {ReadF(record + PlaceX) * MillimetresPerUnit, ReadF(record + PlaceY) * MillimetresPerUnit, ReadF(record + PlaceZ) * MillimetresPerUnit};
        SpawnAt(0x47, feet, XZAngle(root, camera));
    }
    else
    {
        Spawn(Em10, 0x30, record, -1, nullptr, nullptr);
    }
}

void Step(Ps2Cpu*)
{
    g_timing.Step();
    fx::Player* p = g_state.player.get();
    if (std::getenv("BH_RE4_EFFECTS_TEST"))
    {
        // test: the set "OWNER SET [STEPS [enemy|at|head|kept|blood|bomb]]" played every STEPS game steps (90: 3 seconds) on the
        // player, with "enemy" on the first enemy of the room that has RE4 bones, with "at" at the player's place and facing (as RE4
        // starts an enemy's death sets: EstSet(0, -1, &em->pos, &rot, ...)); "head", "kept", "blood" (SET the RE4 weapon, shot from
        // the player at the enemy's first sphere) and "bomb" call EnemyHit, HeadKept and BlownApart on the room's first enemy
        static int n = 0;
        int owner = 16, set = 0xA0, period = 90;
        char who[16] = "";
        std::sscanf(std::getenv("BH_RE4_EFFECTS_TEST"), "%i %i %i %15s", &owner, &set, &period, who);
        if (n++ % std::max(period, 1) == 0)
        {
            std::uint32_t on = PlayerRecord;
            std::string mode = who;
            if (mode == "head" || mode == "kept" || mode == "blood" || mode == "bomb")
            {
                // the enemy nearest the player whose first sphere is placed this frame
                std::uint32_t e = 0;
                float best = 1e30f;
                fx::Vec3 me = {ReadF(PlayerRecord + PlaceX), 0, ReadF(PlayerRecord + PlaceZ)};
                for (std::uint32_t k = 0; k < EnemyCount; k++)
                {
                    std::uint32_t r = Enemies + EnemySize * k;
                    fx::Vec3 c;
                    float radius;
                    if (rd8(r) == 0 || !Sphere(r, 0, c, radius) || (c[0] == 0 && c[1] == 0 && c[2] == 0))
                    {
                        continue;
                    }
                    if (Logging() && n == 1)
                    {
                        fprintf(stderr, "re4 effects test: enemy %#x at %.0f %.0f %.0f, its sphere 0 at %.0f %.0f %.0f mm\n", r, ReadF(r + PlaceX),
                                ReadF(r + PlaceY), ReadF(r + PlaceZ), c[0], c[1], c[2]);
                    }
                    float d = Distance2({ReadF(r + PlaceX), 0, ReadF(r + PlaceZ)}, me);
                    if (d < best)
                    {
                        best = d, e = r;
                    }
                }
                if (e != 0)
                {
                    float from[3] = {ReadF(PlayerRecord + PlaceX) * MillimetresPerUnit, ReadF(PlayerRecord + PlaceY) * MillimetresPerUnit + 1400.0f,
                                     ReadF(PlayerRecord + PlaceZ) * MillimetresPerUnit};
                    if (mode == "head")
                        EnemyHit(e, 0, 3, from, false, true);
                    else if (mode == "kept")
                        HeadKept(e);
                    else if (mode == "blood")
                        EnemyHit(e, 0, set, from, true, false);
                    else
                        BlownApart(e);
                    if (Logging())
                    {
                        fprintf(stderr, "re4 effects test: %s on %#x (feet y %.0f mm); its spheres (bone: centre mm, radius):", who, e,
                                ReadF(e + PlaceY) * MillimetresPerUnit);
                        std::uint32_t table = rd32(e + Spheres);
                        for (int n = 0; table != 0 && n < rd8(e + SphereCount); n++)
                        {
                            fx::Vec3 c;
                            float r;
                            if (Sphere(e, n, c, r))
                                fprintf(stderr, " %#x: %.0f %.0f %.0f r%.0f", rd8(table + SphereSize * n + SphereBone), c[0], c[1], c[2], r);
                        }
                        fprintf(stderr, "\n");
                    }
                }
                on = 0;
            }
            else if (std::strcmp(who, "enemy") == 0)
            {
                on = 0;
                for (std::uint32_t k = 0; k < EnemyCount && on == 0; k++)
                {
                    float w[3][4];
                    std::uint32_t record = Enemies + EnemySize * k;
                    if (rd8(record) != 0 && Re4Enemies::PartWorld(record, 0, w))
                    {
                        on = record;
                    }
                }
            }
            bool at = std::strcmp(who, "at") == 0;
            float place[3] = {ReadF(on + PlaceX), ReadF(on + PlaceY), ReadF(on + PlaceZ)};
            float turn[3] = {0.0f, Turn(on), 0.0f};
            if (on != 0 && Spawn(owner, set, at ? 0 : on, -1, at ? place : nullptr, at ? turn : nullptr) && Logging())
            {
                fprintf(stderr, "re4 effects test: set %#x started on %#x; its parts' heights over its feet (mm):", set, on);
                for (int part = 0; part < 12; part++)
                {
                    float w[3][4];
                    if (Re4Enemies::PartWorld(on, part, w))
                    {
                        fprintf(stderr, " %d:%.0f", part, w[1][3] - ReadF(on + PlaceY) * MillimetresPerUnit);
                    }
                }
                fprintf(stderr, "\n");
            }
            p = g_state.player.get();
        }
    }
    if (p == nullptr)
    {
        return;
    }
    std::uint32_t room = rd32(AreaList);
    if (room != g_state.room)
    {
        p->Clear();
        g_state.room = room;
        g_state.bigBurst = 0;
    }
    if (g_state.bigBurst > 0)
    {
        g_state.bigBurst--;
    }
    p->Step(g_state.host);
    g_state.shown = std::move(g_state.shownNext);
    g_state.shownNext.clear();
}

void ShowModel(std::uint32_t key, int model, const float worldMm[3][4], float fade)
{
    if (Mods::Original() || Player() == nullptr)
    {
        return;
    }
    const fx::Model* m = g_state.library.FindModel(model);
    if (m == nullptr)
    {
        return;
    }
    fx::Mtx place;
    for (int r = 0; r < 3; r++)
    {
        for (int k = 0; k < 4; k++)
        {
            place[r][k] = worldMm[r][k];
        }
    }
    // each bone at its rest place down its chain, the model's frame `place` (the triangles' corners are their bone's own)
    State::Shown shown{key, {}};
    shown.draw.model = model;
    shown.draw.fade = fade;
    for (const auto& bone : m->bones)
    {
        fx::Mtx at = bone.parent >= 0 && static_cast<std::size_t>(bone.parent) < shown.draw.bones.size()
                         ? shown.draw.bones[static_cast<std::size_t>(bone.parent)]
                         : place;
        fx::Vec3 moved = fx::Apply(at, bone.rest);
        for (int r = 0; r < 3; r++)
        {
            at[r][3] = moved[r];
        }
        shown.draw.bones.push_back(at);
    }
    shown.draw.before = shown.draw.bones;
    for (const auto& last : g_state.shown)
    {
        if (last.key == key && last.draw.model == model)
        {
            shown.draw.before = last.draw.bones;
        }
    }
    g_state.shownNext.push_back(std::move(shown));
}

void ShowPosed(std::uint32_t key, int model, const float* bonesMm, int count, float fade)
{
    if (Mods::Original() || Player() == nullptr)
    {
        return;
    }
    const fx::Model* m = g_state.library.FindModel(model);
    if (m == nullptr || static_cast<std::size_t>(count) != m->bones.size())
    {
        return;
    }
    State::Shown shown{key, {}};
    shown.draw.model = model;
    shown.draw.fade = fade;
    for (int b = 0; b < count; b++)
    {
        fx::Mtx at;
        for (int r = 0; r < 3; r++)
        {
            for (int k = 0; k < 4; k++)
            {
                at[r][k] = bonesMm[12 * b + 4 * r + k];
            }
        }
        shown.draw.bones.push_back(at);
    }
    shown.draw.before = shown.draw.bones;
    for (const auto& last : g_state.shown)
    {
        if (last.key == key && last.draw.model == model)
        {
            shown.draw.before = last.draw.bones;
        }
    }
    g_state.shownNext.push_back(std::move(shown));
}

void Draw(Ps2Cpu* c)
{
    auto start = std::chrono::steady_clock::now();
    bool effects = DrawEffects(c);
    g_timing.Draw(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count(), effects);
}

namespace
{
bool DrawEffects(Ps2Cpu* c)
{
    std::uint32_t room = rd32(AreaList);
    static std::uint32_t keptRoom = 0;
    if (room != keptRoom)
    {
        Give(c);           // (a new room: nothing kept across rooms)
        keptRoom = room;
    }
    fx::Player* p = g_state.player.get();
    if (p == nullptr || (!Busy(p->Drawn()) && g_state.shown.empty()))
    {
        // given back once nothing has played for a second (an effect's sets start a step apart)
        if (g_kept != 0 && ++g_state.quietSteps > 60)
        {
            Give(c);
        }
        return false;
    }
    g_state.quietSteps = 0;
    bool had = g_kept != 0;
    if (!Keep(c))
    {
        return false;
    }
    if (!had)
    {
        g_timing.keptAt = std::chrono::steady_clock::now();
    }
    if (g_state.shown.empty())
    {
        DrawFrame(c, p->Drawn(), g_state.library);
        return true;
    }
    fx::Frame frame = p->Drawn();
    for (const auto& shown : g_state.shown)
    {
        frame.models.push_back(shown.draw);
    }
    DrawFrame(c, frame, g_state.library);
    return true;
}
}

void Stop(Ps2Cpu* c)
{
    Give(c);
    g_state.shown.clear();
    g_state.shownNext.clear();
    if (g_state.player)
    {
        g_state.player->Clear();
    }
}

bool LoadModels(const std::filesystem::path& file)
{
    std::string error;
    if (Player() == nullptr || !std::filesystem::exists(file) || !g_state.library.LoadModels(file, error))
    {
        fprintf(stderr, "re4 effects: no models from %s (%s)\n", file.string().c_str(), error.c_str());
        return false;
    }
    return true;
}
}
