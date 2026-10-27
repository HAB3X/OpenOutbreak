// Resident Evil 4's effects (re4_effects.h): each part named after the decomp's code it follows
#include "re4_effects.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>

namespace re4::effects
{
namespace
{
// The effect code converts degrees with 3.14, not pi (esp_sub.cpp's DEG2RAD)
constexpr float Deg2Rad = 3.14f / 180.0f;
constexpr float NoFloor = -100000.0f;
// cEspSeqTbl's parts numbers (ESP_PARTS_NO): 0xFF none (put by the matrix), 0xFE the world (a free place), 0xF8-0xFD the screen
constexpr int PartsNone = 0xFF, PartsWorld = 0xFE, PartsScreenFirst = 0xF8, PartsScreenLast = 0xFD;

Vec3 Add(const Vec3& a, const Vec3& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
Vec3 Sub(const Vec3& a, const Vec3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
Vec3 Scale(const Vec3& a, float k) { return {a[0] * k, a[1] * k, a[2] * k}; }
float Dot(const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
float Length(const Vec3& a) { return std::sqrt(Dot(a, a)); }
Vec3 Cross(const Vec3& a, const Vec3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
Vec3 Normalised(const Vec3& a)
{
    float l = Length(a);
    return l > 0 ? Scale(a, 1.0f / l) : Vec3{};
}

// fRandSeed1_1: a caller's own LCG seed, a float in [-1, 1)
float RandSeed1_1(std::uint32_t& seed)
{
    seed = seed * 0x19660D + 0x3C6EF35F;
    std::uint32_t bits = (seed & 0x007FFFFF) | 0x3F800000;
    float f;
    std::memcpy(&f, &bits, 4);
    return f * 2.0f - 2.0f - 1.0f;
}

Mtx Translated(Mtx m, const Vec3& place)
{
    for (int r = 0; r < 3; r++)
    {
        m[r][3] = place[r];
    }
    return m;
}

Vec3 PlaceOf(const Mtx& m) { return {m[0][3], m[1][3], m[2][3]}; }

// PSMTXInverse for a turn and place (the parts' matrices: no shear)
Mtx Inverse(const Mtx& m)
{
    Mtx out{};
    float a = m[0][0], b = m[0][1], c = m[0][2], d = m[1][0], e = m[1][1], f = m[1][2], g = m[2][0], h = m[2][1], i = m[2][2];
    float det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
    if (std::fabs(det) < 1e-12f)
    {
        return Identity();
    }
    float k = 1.0f / det;
    out[0] = {(e * i - f * h) * k, (c * h - b * i) * k, (b * f - c * e) * k, 0};
    out[1] = {(f * g - d * i) * k, (a * i - c * g) * k, (c * d - a * f) * k, 0};
    out[2] = {(d * h - e * g) * k, (b * g - a * h) * k, (a * e - b * d) * k, 0};
    Vec3 place = ApplySR(out, PlaceOf(m));
    return Translated(out, Scale(place, -1.0f));
}

// Matrix2AxisAngle (math_sub.cpp): the turn RotMatrix makes the matrix's turn from
Vec3 TurnOf(const Mtx& m)
{
    float sy = std::clamp(-m[2][0], -1.0f, 1.0f);
    float y = std::asin(sy);
    if (std::fabs(sy) < 0.9999f)
    {
        return {std::atan2(m[2][1], m[2][2]), y, std::atan2(m[1][0], m[0][0])};
    }
    return {std::atan2(-m[1][2], m[1][1]), y, 0.0f};
}

template <typename T> T Read(const std::vector<std::uint8_t>& d, std::size_t at)
{
    T v{};
    if (at + sizeof(T) <= d.size())
    {
        std::memcpy(&v, d.data() + at, sizeof(T));
    }
    return v;
}

Vec3 ReadVec(const std::vector<std::uint8_t>& d, std::size_t at) { return {Read<float>(d, at), Read<float>(d, at + 4), Read<float>(d, at + 8)}; }

bool ReadFile(const std::filesystem::path& path, std::vector<std::uint8_t>& out)
{
    std::ifstream f(path, std::ios::binary);
    if (!f)
    {
        return false;
    }
    out.assign(std::istreambuf_iterator<char>(f), {});
    return true;
}

// cEspSeqTbl (include/esp.h's offsets; tools/guest/re4_effects.py's RECORD_FIELDS)
Record ReadRecord(const std::vector<std::uint8_t>& d, std::size_t at)
{
    Record r;
    r.Id = Read<std::uint8_t>(d, at + 0x01);
    r.Tex_id = Read<std::uint8_t>(d, at + 0x02);
    r.Type = Read<std::uint8_t>(d, at + 0x03);
    r.Set_time = Read<std::uint16_t>(d, at + 0x04);
    r.Parent_no = Read<std::uint8_t>(d, at + 0x06);
    r.Parts_no = Read<std::uint8_t>(d, at + 0x07);
    r.Tool_flg = Read<std::uint32_t>(d, at + 0x08);
    r.Pos = ReadVec(d, at + 0x0C);
    r.R_pos = ReadVec(d, at + 0x18);
    r.Speed = ReadVec(d, at + 0x24);
    r.D_speed = Read<float>(d, at + 0x30);
    r.R_speed = ReadVec(d, at + 0x34);
    r.Speed_plus = ReadVec(d, at + 0x40);
    r.R_speed_plus = ReadVec(d, at + 0x4C);
    r.Ang = ReadVec(d, at + 0x58);
    r.R_ang = ReadVec(d, at + 0x64);
    r.Ang_plus = ReadVec(d, at + 0x70);
    r.R_ang_plus = ReadVec(d, at + 0x7C);
    r.Size_base_x = Read<float>(d, at + 0x88);
    r.Size_base_y = Read<float>(d, at + 0x8C);
    r.R_size_base = Read<float>(d, at + 0x90);
    r.Size_plus = Read<float>(d, at + 0x94);
    r.D_size_plus = Read<float>(d, at + 0x98);
    for (int k = 0; k < 4; k++)
    {
        r.Col_start[k] = Read<std::uint8_t>(d, at + 0x9C + k);
        r.Col_d[k] = Read<float>(d, at + 0xA0 + 4 * k);
        r.Work8[k] = Read<std::uint8_t>(d, at + 0xC8 + k);
        r.Espgen_work8[k] = Read<std::int8_t>(d, at + 0x10C + k);
        r.Espgen_work16[k] = Read<std::int16_t>(d, at + 0x110 + 2 * k);
        r.Espgen_work8_2[k] = Read<std::int8_t>(d, at + 0x124 + k);
        r.Espgen_work8_3[k] = Read<std::uint8_t>(d, at + 0x128 + k);
        r.WorkSp8[k] = Read<std::uint8_t>(d, at + 0xFC + k);
    }
    r.Col_max_cnt = Read<std::uint16_t>(d, at + 0xB0);
    r.Col_start_cnt = Read<std::uint16_t>(d, at + 0xB2);
    r.Pos_start_cnt = Read<std::uint16_t>(d, at + 0xB4);
    r.Size_start_cnt = Read<std::uint16_t>(d, at + 0xB6);
    r.Life_max = Read<std::uint16_t>(d, at + 0xB8);
    r.Life_time = Read<std::uint16_t>(d, at + 0xBA);
    r.Ptn_no = Read<std::uint8_t>(d, at + 0xBC);
    r.Anm_rate = Read<std::int8_t>(d, at + 0xBD);
    r.Anm_cnt = Read<std::uint16_t>(d, at + 0xBE);
    r.Release_time = Read<std::uint8_t>(d, at + 0xC0);
    r.Blend_type = Read<std::uint8_t>(d, at + 0xC2);
    r.Shimmer_type = Read<std::uint8_t>(d, at + 0xC3);
    r.MaskTex_id = Read<std::uint8_t>(d, at + 0xC5);
    r.Del_far = Read<std::uint8_t>(d, at + 0xC6);
    r.Del_near = Read<std::uint8_t>(d, at + 0xC7);
    for (int k = 0; k < 3; k++)
    {
        r.Work32[k] = Read<std::int32_t>(d, at + 0xCC + 4 * k);
    }
    r.Vec0 = ReadVec(d, at + 0xD8);
    r.Vec1 = ReadVec(d, at + 0xE4);
    r.Vec2 = ReadVec(d, at + 0xF0);
    r.Kind = Read<std::uint8_t>(d, at + 0x108);
    r.Espgen_id = Read<std::uint8_t>(d, at + 0x109);
    r.Espgen_flg = Read<std::uint8_t>(d, at + 0x10B);
    return r;
}

// A texture's pattern (re4_effects.py's textures_file): its size, its palette and its indices; its RGBA made from them
Picture ReadIndexed(const std::vector<std::uint8_t>& d, std::size_t& at)
{
    Picture p;
    p.width = Read<std::uint16_t>(d, at);
    p.height = Read<std::uint16_t>(d, at + 2);
    at += 4;
    std::size_t count = static_cast<std::size_t>(p.width) * p.height;
    if (at + 1024 + count > d.size())
    {
        at = d.size();
        return p;
    }
    p.palette.assign(d.begin() + static_cast<std::ptrdiff_t>(at), d.begin() + static_cast<std::ptrdiff_t>(at + 1024));
    p.indices.assign(d.begin() + static_cast<std::ptrdiff_t>(at + 1024), d.begin() + static_cast<std::ptrdiff_t>(at + 1024 + count));
    at += 1024 + count;
    p.rgba.resize(count * 4);
    for (std::size_t i = 0; i < count; i++)
    {
        std::memcpy(&p.rgba[i * 4], &p.palette[p.indices[i] * 4u], 4);
    }
    return p;
}

}

Mtx Identity()
{
    Mtx m{};
    for (int i = 0; i < 3; i++)
    {
        m[i][i] = 1.0f;
    }
    return m;
}

Mtx RotMatrix(const Vec3& turn)
{
    float sx = std::sin(turn[0]), sy = std::sin(turn[1]), sz = std::sin(turn[2]);
    float cx = std::cos(turn[0]), cy = std::cos(turn[1]), cz = std::cos(turn[2]);
    Mtx m{};
    m[0] = {cz * cy, cz * sx * sy - sz * cx, cz * cx * sy + sz * sx, 0};
    m[1] = {sz * cy, sz * sx * sy + cz * cx, sz * cx * sy - cz * sx, 0};
    m[2] = {-sy, cy * sx, cy * cx, 0};
    return m;
}

Mtx Concat(const Mtx& a, const Mtx& b)
{
    Mtx out{};
    for (int r = 0; r < 3; r++)
    {
        for (int c = 0; c < 4; c++)
        {
            out[r][c] = a[r][0] * b[0][c] + a[r][1] * b[1][c] + a[r][2] * b[2][c] + (c == 3 ? a[r][3] : 0.0f);
        }
    }
    return out;
}

Vec3 Apply(const Mtx& m, const Vec3& v)
{
    return {m[0][0] * v[0] + m[0][1] * v[1] + m[0][2] * v[2] + m[0][3], m[1][0] * v[0] + m[1][1] * v[1] + m[1][2] * v[2] + m[1][3],
            m[2][0] * v[0] + m[2][1] * v[1] + m[2][2] * v[2] + m[2][3]};
}

Vec3 ApplySR(const Mtx& m, const Vec3& v)
{
    return {m[0][0] * v[0] + m[0][1] * v[1] + m[0][2] * v[2], m[1][0] * v[0] + m[1][1] * v[1] + m[1][2] * v[2],
            m[2][0] * v[0] + m[2][1] * v[1] + m[2][2] * v[2]};
}

// ---- the pack's files (tools/guest/re4_effects.py's write_pack)

bool Library::Load(const std::filesystem::path& folder, const std::string& name, int owner, std::string& error)
{
    std::vector<std::uint8_t> eff, tex, efm;
    if (!ReadFile(folder / (name + ".eff"), eff) || !ReadFile(folder / (name + ".tex"), tex) || !ReadFile(folder / (name + ".efm"), efm))
    {
        error = name + ": its .eff, .tex and .efm aren't all in " + folder.string();
        return false;
    }
    // ESP_EFF_HEADER (eff_sys.cpp): 0xB, the id tables, then the data tables
    if (Read<std::uint32_t>(eff, 0) != 0xB)
    {
        error = name + ".eff isn't an RE4 effect file (not version 0xB)";
        return false;
    }
    std::uint32_t texIds = Read<std::uint32_t>(eff, 0x04), setIds = Read<std::uint32_t>(eff, 0x08);
    std::uint32_t anms = Read<std::uint32_t>(eff, 0x1C), sets = Read<std::uint32_t>(eff, 0x20);
    std::map<int, std::size_t> anmAt;
    for (std::uint32_t i = 0, n = texIds ? Read<std::uint32_t>(eff, texIds) : 0; i < n; i++)
    {
        anmAt[Read<std::uint16_t>(eff, texIds + 4 + 8 * i)] = anms + Read<std::uint32_t>(eff, anms + 4 + 4 * i);
    }
    for (std::uint32_t i = 0, n = setIds ? Read<std::uint32_t>(eff, setIds) : 0; i < n; i++)
    {
        int id = Read<std::uint16_t>(eff, setIds + 4 + 8 * i);
        std::size_t at = sets + Read<std::uint32_t>(eff, sets + 4 + 4 * i);
        // cEspSeqHead: u16 count, u16 flags at +8, u8 parts at +0xA, the place at +0xC, the turn (degrees) at +0x18, records from 0x30
        Set set;
        std::uint16_t count = Read<std::uint16_t>(eff, at);
        set.flags = Read<std::uint16_t>(eff, at + 8);
        set.parts = Read<std::uint8_t>(eff, at + 0xA);
        set.pos = ReadVec(eff, at + 0xC);
        set.rot = ReadVec(eff, at + 0x18);
        if (Read<std::uint8_t>(eff, at + 0x24) != 0x10)
        {
            error = name + ".eff: effect set " + std::to_string(id) + " isn't of version 0x10";
            return false;
        }
        for (std::uint16_t k = 0; k < count; k++)
        {
            set.records.push_back(ReadRecord(eff, at + 0x30 + 0x12C * k));
            set.records.back().owner = owner;
        }
        sets_.emplace(std::make_pair(owner, id), std::move(set));
    }
    // NAME.tex: "RE4T", the count, each texture's id, its patterns and their pictures
    if (tex.size() < 8 || std::memcmp(tex.data(), "RE4T", 4) != 0)
    {
        error = name + ".tex isn't a texture file of re4_effects.py's";
        return false;
    }
    std::size_t at = 8;
    for (std::uint32_t i = 0, n = Read<std::uint32_t>(tex, 4); i < n && at < tex.size(); i++)
    {
        Texture t;
        int id = Read<std::uint16_t>(tex, at);
        int patterns = Read<std::uint16_t>(tex, at + 2);
        at += 4;
        for (int k = 0; k < patterns; k++)
        {
            t.patterns.push_back(ReadIndexed(tex, at));
        }
        // cAnm: Width, Height, Cx, Cy, Frames, Loop at +0xB, Data_num at +0xC, the patterns' frame counts after the Frames table
        std::size_t a = anmAt.count(id) ? anmAt[id] : 0;
        t.anmWidth = Read<std::uint16_t>(eff, a);
        t.anmHeight = Read<std::uint16_t>(eff, a + 2);
        t.cx = Read<std::int16_t>(eff, a + 4);
        t.cy = Read<std::int16_t>(eff, a + 6);
        int frames = Read<std::uint16_t>(eff, a + 8);
        t.loop = Read<std::uint8_t>(eff, a + 0xB) & 3;
        bool timed = Read<std::uint8_t>(eff, a + 0xC) != 0;
        for (int k = 0; k < frames; k++)
        {
            t.times.push_back(timed ? Read<std::uint8_t>(eff, a + 0x10 + frames + k) : 1);
        }
        if (frames != patterns)
        {
            error = name + ": texture " + std::to_string(id) + " has " + std::to_string(patterns) + " pictures for " + std::to_string(frames) +
                    " patterns";
            return false;
        }
        textures_.emplace(owner << 16 | id, std::move(t));
    }
    return ReadModels(efm, name + ".efm", owner, error);
}

bool Library::LoadModels(const std::filesystem::path& file, std::string& error)
{
    std::vector<std::uint8_t> efm;
    if (!ReadFile(file, efm))
    {
        error = file.string() + " can't be read";
        return false;
    }
    return ReadModels(efm, file.filename().string(), 0, error);
}

bool Library::ReadModels(const std::vector<std::uint8_t>& efm, const std::string& name, int owner, std::string& error)
{
    // "RE4M", the count, each model's id, bones, textures and triangles
    if (efm.size() < 8 || std::memcmp(efm.data(), "RE4M", 4) != 0)
    {
        error = name + " isn't a model file of re4_effects.py's";
        return false;
    }
    std::size_t at = 8;
    for (std::uint32_t i = 0, n = Read<std::uint32_t>(efm, 4); i < n && at < efm.size(); i++)
    {
        Model m;
        int id = Read<std::uint16_t>(efm, at);
        int bones = Read<std::uint16_t>(efm, at + 2);
        at += 4;
        for (int k = 0; k < bones; k++, at += 16)
        {
            m.bones.push_back({Read<std::int16_t>(efm, at), ReadVec(efm, at + 4)});
        }
        int pictures = Read<std::uint16_t>(efm, at);
        at += 2;
        for (int k = 0; k < pictures; k++)
        {
            m.textures.push_back(ReadIndexed(efm, at));
        }
        std::uint32_t triangles = Read<std::uint32_t>(efm, at);
        at += 4;
        for (std::uint32_t k = 0; k < triangles; k++, at += 4 + 3 * 20)
        {
            Model::Triangle t;
            t.bone = Read<std::uint8_t>(efm, at);
            t.texture = Read<std::uint8_t>(efm, at + 1);
            for (int c = 0; c < 3; c++)
            {
                std::size_t p = at + 4 + 20 * c;
                t.corners[c] = {ReadVec(efm, p), Read<float>(efm, p + 12), Read<float>(efm, p + 16)};
            }
            m.triangles.push_back(t);
        }
        // drawn a texture at a time (each one placed in the GS once a model): its triangles in their textures' order
        std::stable_sort(m.triangles.begin(), m.triangles.end(), [](const Model::Triangle& a, const Model::Triangle& b) { return a.texture < b.texture; });
        models_.emplace(owner << 16 | id, std::move(m));
    }
    return true;
}

const Set* Library::FindSet(int owner, int id) const
{
    auto it = sets_.find({owner, id});
    return it == sets_.end() ? nullptr : &it->second;
}

int Library::TextureKey(int owner, int id) const
{
    return textures_.count(owner << 16 | id) ? owner << 16 | id : textures_.count(id) ? id : -1;
}

int Library::ModelKey(int owner, int id) const
{
    return models_.count(owner << 16 | id) ? owner << 16 | id : models_.count(id) ? id : -1;
}

const Texture* Library::FindTexture(int id) const
{
    auto it = textures_.find(id);
    return it == textures_.end() ? nullptr : &it->second;
}

const Model* Library::FindModel(int id) const
{
    auto it = models_.find(id);
    return it == models_.end() ? nullptr : &it->second;
}

// ---- the live things

// A sprite (cEsp and its type's own work)
struct Particle
{
    const Record* record = nullptr;
    int id = 0, tex = 0;
    std::uint32_t tool = 0;
    const void* model = nullptr;       // its parent's model (null: the world)
    int part = -1;                     // the parent's part (-1: the world)
    int partsNo = 0;                   // m_Parts_no
    std::uint8_t release = 0;          // m_Release_time
    Vec3 pos{}, speed{}, speedPlus{}, ang{}, angPlus{};
    float dSpeed = 1, sizeX = 0, sizeY = 0, sizeMul = 1, sizePlus = 0, dSizePlus = 0;
    std::array<std::uint8_t, 4> colStart{};
    std::array<float, 4> col{}, colD{};
    int blend = 0;
    bool premultiplied = false;        // m_Flg & 1 (Blend_type 4)
    std::uint16_t colMax = 0, colStartCnt = 0, posStart = 0, sizeStart = 0, lifeMax = 0, life = 0;
    int ptn = 0, anmRate = 0, anmCnt = 0;
    float delFar = 0, delNear = 0;     // m_Del_far, m_Del_near (Del_far x 10)
    bool dead = false;
    Vec3 before{};                     // its world place the step before
    bool hasBefore = false;
    // esp0b
    Vec3 jitter{}, jitterAmp{};
    // esp01
    int wari = 0, longNum = 0;
    Vec3 basePos{};
    // esp0e
    float delDist = 0;
    // esp4a
    int quakeAxes = 0;
    float quakeRange = 0;
};

// espgen00: an emitter
struct Emitter
{
    const Record* record = nullptr;
    const void* model = nullptr;
    int part = PartsWorld;
    std::uint16_t time = 0, lifeMax = 0;
    int nextMax = 0, nextCnt = 0, setNum = 0, rInter = 0;
    std::int8_t dSize = 0, dSpeed = 0, dAlpha = 0, dInter = 0;
    std::uint8_t flg = 0, espgenFlg = 0;
    std::uint32_t seed = 0;
    Mtx mat{};
    Vec3 offset{}, ang{};
    bool dead = false;
};

// espgen10: a set played
struct Sequence
{
    const Set* set = nullptr;
    const void* model = nullptr;
    int part = PartsWorld;
    std::uint16_t time = 0;
    std::size_t next = 0;
    std::uint8_t flg = 0;
    Vec3 offset{}, ang{};
    std::uint32_t seed = 0;
    Mtx mat = Identity();
    bool dead = false;
};

// obj05: an effect model whose parts burst away (Efm05)
struct Burst
{
    const Model* model = nullptr;
    int modelId = 0;
    Mtx root = Identity();           // the model's matrix (pos, ang, scale)
    Vec3 pos{}, ang{}, angPlus{};
    float sizeX = 0, sizeY = 0, sizeMul = 1, sizePlus = 0, dSizePlus = 0;
    std::array<std::uint8_t, 4> colStart{};
    std::array<float, 4> col{}, colD{};
    std::uint16_t colMax = 0, colStartCnt = 0, sizeStart = 0, lifeMax = 0, life = 0;
    std::uint32_t tool = 0, seed = 0, hitSize = 0;
    Vec3 kaboomPos{}, refRate{};
    int pow = 0, spd = 0, rnd = 0, rot = 0;
    float gravity = 0, dSpd = 1;
    int blend = 0;
    struct PartState
    {
        int flg = 0;
        Vec3 pos{}, ang{}, spd{}, angSpd{}, world{};
        Mtx mat = Identity();
    };
    std::vector<PartState> parts;
    std::vector<Mtx> before;
    bool dead = false;
};

Player::Player(const Library& library) : library_(library) {}
Player::~Player() = default;

int Player::Rnd()
{
    rnd_ = rnd_ * 1103515245u + 12345u;
    return static_cast<int>((rnd_ >> 16) & 0xFF);
}

void Player::Clear()
{
    sequences_.clear();
    newSequences_.clear();
    emitters_.clear();
    particles_.clear();
    bursts_.clear();
    frame_ = {};
}

bool Player::Spawn(int owner, int id, const void* model, int part, const Vec3* place, const Vec3* turn)
{
    const Set* set = library_.FindSet(owner, id);
    if (set == nullptr || set->records.empty())
    {
        return false;
    }
    // EstSet (est.cpp): a set's controller (espgen10)
    auto s = std::make_unique<Sequence>();
    s->set = set;
    s->model = model;
    s->part = part == -1 ? set->parts : part;
    if (place == nullptr)
    {
        s->offset = set->pos;
    }
    else
    {
        s->flg |= 2;
        s->offset = *place;
    }
    s->ang = turn == nullptr ? Scale(set->rot, Deg2Rad) : *turn;
    s->seed = static_cast<std::uint32_t>(Rnd() | (Rnd() << 8) | (Rnd() << 16));
    newSequences_.push_back(std::move(s));
    return true;
}

// EspSeqSet (esp_sub.cpp): a record made into a live sprite
bool Player::Put(const Record& r, const void* model, const Mtx& matrix, std::uint32_t& seed, bool spread, float angle, const Vec3* offset,
                 const Host& host, Particle** made)
{
    *made = nullptr;
    if (r.Id >= 0xFC)
    {
        return PutModel(r, model, matrix, seed, host);
    }
    static const int played[] = {0x00, 0x01, 0x0B, 0x0E, 0x10, 0x4A};
    if (std::find(std::begin(played), std::end(played), r.Id) == std::end(played))
    {
        unplayed_[r.Id]++;
        return false;
    }
    int texture = library_.TextureKey(r.owner, r.Tex_id);
    if (texture < 0)
    {
        unplayed_[0x1000 | r.Tex_id]++;     // (a texture not loaded: "TEX_ID not initialized")
        return false;
    }
    auto e = std::make_unique<Particle>();
    e->record = &r;
    e->id = r.Id;
    e->tex = texture;
    e->partsNo = r.Parts_no;
    e->tool = r.Tool_flg;
    if (e->tool & 8)
    {
        e->tool = RandSeed1_1(seed) > 0.0f ? (e->tool | 2) : (e->tool & ~2u);
    }
    if (e->tool & 0x10)
    {
        e->tool = RandSeed1_1(seed) > 0.0f ? (e->tool | 4) : (e->tool & ~4u);
    }
    e->pos = r.Pos;
    for (int k = 0; k < 3; k++)
    {
        e->pos[k] += r.R_pos[k] * RandSeed1_1(seed);
    }
    e->speed = r.Speed;
    for (int k = 0; k < 3; k++)
    {
        e->speed[k] += r.R_speed[k] * RandSeed1_1(seed);
    }
    if (spread)
    {
        // RotMatrixZXY of (0, angle, 0): a turn about y
        e->speed = ApplySR(RotMatrix({0, angle, 0}), e->speed);
    }
    e->dSpeed = r.D_speed;
    e->speedPlus = r.Speed_plus;
    for (int k = 0; k < 3; k++)
    {
        e->speedPlus[k] += r.R_speed_plus[k] * RandSeed1_1(seed);
    }
    e->ang = r.Ang;
    for (int k = 0; k < 3; k++)
    {
        e->ang[k] += r.R_ang[k] * RandSeed1_1(seed);
    }
    e->ang = Scale(e->ang, Deg2Rad);
    e->angPlus = r.Ang_plus;
    for (int k = 0; k < 3; k++)
    {
        e->angPlus[k] += r.R_ang_plus[k] * RandSeed1_1(seed);
    }
    e->angPlus = Scale(e->angPlus, Deg2Rad);
    e->sizeX = r.Size_base_x;
    e->sizeY = r.Size_base_y;
    float rnd = r.R_size_base * RandSeed1_1(seed);
    e->sizeX += rnd;
    e->sizeY += rnd;
    e->sizePlus = r.Size_plus;
    e->dSizePlus = r.D_size_plus;
    e->colStart = r.Col_start;
    for (int k = 0; k < 4; k++)
    {
        e->col[k] = r.Col_start[k];
        e->colD[k] = r.Col_d[k];
    }
    if (r.Blend_type > 5)
    {
        return false;
    }
    e->blend = r.Blend_type;
    e->premultiplied = r.Blend_type == 4;
    e->colMax = r.Col_max_cnt;
    e->colStartCnt = r.Col_start_cnt;
    e->posStart = r.Pos_start_cnt;
    e->sizeStart = r.Size_start_cnt;
    e->lifeMax = r.Life_max;
    e->life = r.Life_time;
    e->ptn = r.Ptn_no;
    e->anmRate = r.Anm_rate + 0x20;
    e->anmCnt = r.Anm_cnt;
    e->release = r.Release_time;
    e->delFar = r.Del_far * 10.0f;
    e->delNear = r.Del_near * 10.0f;
    // where it's put (EspSeqSet's switch on m_Parts_no)
    auto apply = [&](const Mtx& m) {
        e->pos = Apply(m, e->pos);
        e->speed = ApplySR(m, e->speed);
        e->speedPlus = ApplySR(m, e->speedPlus);
        if (e->tool & 1)
        {
            e->ang = TurnOf(Concat(m, RotMatrix(e->ang)));
        }
    };
    if (e->partsNo == PartsNone)
    {
        apply(matrix);
    }
    else if (e->partsNo >= PartsScreenFirst && e->partsNo <= PartsScreenLast)
    {
        e->pos = Add(e->pos, PlaceOf(matrix));
    }
    else if (e->partsNo != PartsWorld)
    {
        Mtx part;
        if (model == nullptr || e->partsNo >= host.PartCount(model) || !host.Part(model, e->partsNo, part))
        {
            return false;
        }
        if (e->tool & 0x20)
        {
            // put in the world where the part is, the record's place turned by the model's turn
            Vec3 v = ApplySR(RotMatrix(host.OwnerTurn(model)), r.Pos);
            Mtx m2 = Translated(Identity(), Add(PlaceOf(part), v));
            e->pos = {};
            apply(m2);
            for (int k = 0; k < 3; k++)
            {
                e->pos[k] += r.R_pos[k] * RandSeed1_1(seed);
            }
        }
        else
        {
            e->model = model;
            e->part = e->partsNo;
            if (offset != nullptr)
            {
                e->pos = Add(e->pos, *offset);
            }
        }
    }
    // the type's SetFreeWork
    switch (e->id)
    {
    case 0x01:
        // esp01: the strip's segments and their interval, the place it left from
        e->basePos = e->pos;
        e->wari = static_cast<std::int8_t>(r.Work8[0]);
        e->longNum = static_cast<std::int8_t>(r.Work8[1]);
        e->wari = e->wari > 12 ? 2 : 15 - e->wari;
        e->wari = std::min(e->wari, 15);
        break;
    case 0x0B:
        e->jitterAmp = r.Vec0;
        break;
    case 0x0E:
        e->delDist = r.Vec0[2];
        break;
    case 0x10:
    {
        // esp10: into the world, just over the floor under it (65 mm, Vec0.y more)
        if (e->part >= 0)
        {
            Mtx part;
            if (host.Part(e->model, e->part, part))
            {
                apply(part);
            }
            e->model = nullptr;
            e->part = -1;
        }
        float floor = host.Floor(e->pos);
        if (floor <= NoFloor)
        {
            return false;      // (RE4's would be put at -100000: out of sight)
        }
        e->pos[1] = floor + 65.0f + r.Vec0[1];
        break;
    }
    case 0x4A:
    {
        static const int axes[] = {2, 1, 3};
        int type = static_cast<std::int8_t>(r.Work8[0]);
        if (type < 0 || type > 2)
        {
            return false;
        }
        e->quakeAxes = axes[type];
        e->quakeRange = r.Vec0[2];
        break;
    }
    default:
        break;
    }
    *made = e.get();
    particles_.push_back(std::move(e));
    return true;
}

// EfmSeqSet / EfmSetObj05 (esp_efm.cpp): an effect model put out (Id 0xFE: its parts burst away, obj05)
bool Player::PutModel(const Record& r, const void* model, const Mtx& matrix, std::uint32_t& seed, const Host& host)
{
    int key = library_.ModelKey(r.owner, r.Tex_id);
    const Model* m = key < 0 ? nullptr : library_.FindModel(key);
    if (r.Id != 0xFE || m == nullptr)
    {
        unplayed_[r.Id == 0xFE ? 0x2000 | r.Tex_id : r.Id]++;
        return false;
    }
    auto b = std::make_unique<Burst>();
    b->model = m;
    b->modelId = key;
    b->tool = r.Tool_flg;
    b->seed = seed;
    b->pos = r.Pos;
    for (int k = 0; k < 3; k++)
    {
        b->pos[k] += r.R_pos[k] * RandSeed1_1(seed);
    }
    b->ang = r.Ang;
    for (int k = 0; k < 3; k++)
    {
        b->ang[k] += r.R_ang[k] * RandSeed1_1(seed);
    }
    b->ang = Scale(b->ang, Deg2Rad);
    if ((b->tool & 0x10) && model != nullptr)
    {
        Mtx root;
        if (host.Part(model, 0, root))
        {
            b->ang = Add(b->ang, TurnOf(root));
        }
    }
    b->angPlus = r.Ang_plus;
    for (int k = 0; k < 3; k++)
    {
        b->angPlus[k] += r.R_ang_plus[k] * RandSeed1_1(seed);
    }
    b->angPlus = Scale(b->angPlus, Deg2Rad);
    b->sizeX = r.Size_base_x * 0.005f;
    b->sizeY = r.Size_base_y * 0.005f;
    float rnd = r.R_size_base * RandSeed1_1(seed);
    b->sizeX += rnd;
    b->sizeY += rnd;
    b->sizePlus = r.Size_plus;
    b->dSizePlus = r.D_size_plus;
    b->colStart = r.Col_start;
    for (int k = 0; k < 4; k++)
    {
        b->col[k] = r.Col_start[k];
        b->colD[k] = r.Col_d[k];
    }
    b->colMax = r.Col_max_cnt;
    b->colStartCnt = r.Col_start_cnt;
    b->sizeStart = r.Size_start_cnt;
    b->lifeMax = r.Life_max;
    b->life = r.Life_time;
    b->blend = r.Blend_type;
    b->kaboomPos = r.Vec0;
    for (int k = 0; k < 3; k++)
    {
        b->kaboomPos[k] += r.Vec2[k] * RandSeed1_1(seed);
    }
    b->refRate = Scale(r.Vec1, 0.1f);
    b->pow = r.Work8[0];
    b->spd = r.Work8[1];
    b->rnd = r.Work8[2];
    b->rot = r.Work8[3];
    b->gravity = static_cast<float>(r.Work32[0]) * -0.1f;
    b->dSpd = 1.0f - static_cast<float>(r.Work32[1]) * 0.001f;
    b->hitSize = static_cast<std::uint32_t>(r.Work32[2]);
    if (r.Col_max_cnt != 0)
    {
        b->col[3] = 0.0f;       // (invisible_factor 0 while it fades in)
    }
    // Efm05RotMatrix: the model's place and turn put on a matrix, its burst centre turned with its new turn
    auto onto = [&](const Mtx& m) {
        b->pos = Apply(m, b->pos);
        Mtx turned = Concat(m, RotMatrix(b->ang));
        b->ang = TurnOf(turned);
        b->kaboomPos = ApplySR(turned, b->kaboomPos);
    };
    if (r.Parts_no == PartsNone || (r.Parts_no >= PartsScreenFirst && r.Parts_no <= PartsScreenLast))
    {
        onto(matrix);
    }
    else if (r.Parts_no != PartsWorld)
    {
        // on the model's part: its matrix, or (Tool_flg 0x20) the model's turn at the part's place
        Mtx part;
        if (model == nullptr || r.Parts_no >= host.PartCount(model) || !host.Part(model, r.Parts_no, part))
        {
            return false;
        }
        onto((b->tool & 0x20) ? Translated(RotMatrix(host.OwnerTurn(model)), PlaceOf(part)) : part);
    }
    if (b->tool & 4)
    {
        unplayed_[0x5000 | r.WorkSp8[0]]++;       // (an effect set started on the model: not met yet)
    }
    // each part at its rest place from its parent, not flying (Kaboom_flg 0)
    b->parts.resize(m->bones.size());
    for (std::size_t i = 0; i < m->bones.size(); i++)
    {
        b->parts[i].pos = m->bones[i].rest;
    }
    bursts_.push_back(std::move(b));
    return true;
}

void Player::PutGenerator(const Set& set, std::size_t index, const void* model, int part, const Mtx& matrix, const Vec3& offset,
                          const Vec3& turn, bool passOffset)
{
    const Record& r = set.records[index];
    if (r.Espgen_id != 0)
    {
        unplayed_[0x4000 | r.Espgen_id]++;
        return;
    }
    // Espgen00_SetFreeWork
    auto g = std::make_unique<Emitter>();
    g->record = &r;
    g->model = model;
    g->lifeMax = static_cast<std::uint16_t>(r.Espgen_work16[0]);
    g->nextMax = static_cast<std::uint8_t>(r.Espgen_work8[0]);
    g->setNum = static_cast<std::uint8_t>(r.Espgen_work8[1]);
    g->dSize = r.Espgen_work8_2[0];
    g->dSpeed = r.Espgen_work8_2[1];
    g->dAlpha = r.Espgen_work8_2[2];
    g->dInter = r.Espgen_work8_2[3];
    g->espgenFlg = r.Espgen_flg;
    g->rInter = r.Espgen_work8_3[0];
    if (g->rInter)
    {
        g->nextMax += Rnd() % g->rInter;
    }
    if (set.flags & 1)
    {
        g->flg |= 2;
    }
    if (passOffset)
    {
        g->flg |= 4;
    }
    g->part = part;
    g->offset = offset;
    g->ang = turn;
    g->seed = (g->espgenFlg & 2) ? 0x12345678u + static_cast<std::uint8_t>(r.Espgen_work8[2])
                                 : static_cast<std::uint32_t>(Rnd() | (Rnd() << 8) | (Rnd() << 16));
    g->mat = matrix;
    emitters_.push_back(std::move(g));
}

namespace
{
// Calc_D256 (espgen00.cpp): d >= 0 falls from 1 to 1 - d/128 over the life, d < 0 grows to 1 + 10 x -d/128
float Rate256(float rate, std::int8_t d)
{
    return d >= 0 ? 1.0f - rate * (static_cast<float>(static_cast<std::uint8_t>(d)) * 0.0078125f)
                  : rate * (static_cast<float>(d) * -0.0078125f) * 10.0f + 1.0f;
}

// cEsp::ColorUpdate: false when it died
bool ColorUpdate(std::array<float, 4>& col, const std::array<float, 4>& colD, const std::array<std::uint8_t, 4>& colStart, std::uint16_t colMax,
                 std::uint16_t colStartCnt, std::uint16_t life, bool rgbFadesIn)
{
    if (colMax < life)
    {
        if (colMax + colStartCnt <= life)
        {
            for (int k = 0; k < 4; k++)
            {
                col[k] = std::min(col[k] * colD[k], 255.0f);
            }
            if (col[3] < 4.0f)
            {
                return false;
            }
        }
    }
    else if (colMax != 0)
    {
        float rate = static_cast<float>(life) / static_cast<float>(colMax);
        if (rgbFadesIn)
        {
            for (int k = 0; k < 3; k++)
            {
                col[k] = colStart[k] * rate;
            }
        }
        col[3] = colStart[3] * rate;
    }
    return true;
}
}

void Player::Step(const Host& host)
{
    frame_ = {};
    for (auto& s : newSequences_)
    {
        sequences_.push_back(std::move(s));
    }
    newSequences_.clear();

    // espgen10_Update: each set's records put out as its clock reaches them
    for (std::size_t i = 0; i < sequences_.size(); i++)
    {
        Sequence& s = *sequences_[i];
        if (s.model != nullptr && host.PartCount(s.model) <= 0)
        {
            s.dead = true;
            continue;
        }
        if ((s.part >= PartsScreenFirst && s.part <= PartsScreenLast) || s.part == PartsNone)
        {
            s.dead = true;
            continue;
        }
        if (s.part == PartsWorld)
        {
            s.mat = Translated(RotMatrix(s.ang), s.offset);
        }
        else if (!(s.flg & 1))
        {
            Mtx part;
            if (s.model == nullptr || s.part >= host.PartCount(s.model) || !host.Part(s.model, s.part, part))
            {
                s.dead = true;
                continue;
            }
            Mtx m = RotMatrix(Add(s.ang, host.OwnerTurn(s.model)));
            s.mat = Translated(m, Add(PlaceOf(part), ApplySR(m, s.offset)));
            if (!(s.set->flags & 1))
            {
                s.flg |= 1;
            }
        }
        while (!s.dead && s.next < s.set->records.size() && s.set->records[s.next].Set_time == s.time)
        {
            const Record& r = s.set->records[s.next];
            bool flag = (s.flg & 2) != 0;
            if (r.Kind == 0)
            {
                Particle* made;
                Put(r, s.model, s.mat, s.seed, false, 0.0f, flag ? &s.offset : nullptr, host, &made);
            }
            else if (r.Kind == 1)
            {
                PutGenerator(*s.set, s.next, s.model, s.part, s.mat, s.offset, s.ang, flag);
            }
            s.next++;
        }
        if (s.next >= s.set->records.size())
        {
            s.dead = true;
        }
        s.time++;
    }

    // espgen00_Update: each emitter
    for (std::size_t i = 0; i < emitters_.size(); i++)
    {
        Emitter& g = *emitters_[i];
        if (g.model != nullptr && host.PartCount(g.model) <= 0)
        {
            g.dead = true;
            continue;
        }
        if ((g.part >= PartsScreenFirst && g.part <= PartsScreenLast) || g.part == PartsNone)
        {
            g.dead = true;
            continue;
        }
        if (g.part != PartsWorld && g.model != nullptr && !(g.flg & 1))
        {
            Mtx part;
            if (g.part >= host.PartCount(g.model) || !host.Part(g.model, g.part, part))
            {
                g.dead = true;
                continue;
            }
            Mtx m = RotMatrix(Add(g.ang, host.OwnerTurn(g.model)));
            g.mat = Translated(m, Add(PlaceOf(part), ApplySR(m, g.offset)));
            if (!(g.flg & 2))
            {
                g.flg |= 1;
            }
        }
        float scaleR = 0, spdR = 0, colR = 0;
        bool bScale = false, bSpd = false, bCol = false;
        int add = 0;
        if (g.lifeMax != 0)
        {
            float rate = static_cast<float>(g.time) / static_cast<float>(g.lifeMax);
            if (g.dSize)
            {
                scaleR = Rate256(rate, g.dSize);
                bScale = true;
            }
            if (g.dSpeed)
            {
                spdR = Rate256(rate, g.dSpeed);
                bSpd = true;
            }
            if (g.dAlpha)
            {
                colR = Rate256(rate, g.dAlpha);
                bCol = true;
            }
            if (g.dInter)
            {
                add = static_cast<int>(rate * static_cast<float>(g.dInter));
            }
        }
        if (g.nextCnt == 0)
        {
            g.nextCnt = std::max(0, g.nextMax + add);
            if (g.rInter)
            {
                int r = Rnd() % (g.rInter * 2) - g.rInter;
                g.nextCnt = std::clamp(g.nextCnt + r, 0, 255);
            }
            float step = 6.28f / static_cast<float>(g.setNum + 1), ang = 0.0f;
            for (int k = 0; k < g.setNum + 1; k++)
            {
                Particle* esp = nullptr;
                const Vec3* pos = (g.flg & 4) ? &g.offset : nullptr;
                bool spread = (g.espgenFlg & 1) != 0;
                bool ok = Put(*g.record, g.model, g.mat, g.seed, spread, ang, pos, host, &esp);
                if (spread)
                {
                    ang += step;
                }
                if (ok && esp != nullptr)
                {
                    if (bScale)
                    {
                        esp->sizeX *= scaleR;
                        esp->sizeY *= scaleR;
                    }
                    if (bSpd)
                    {
                        esp->speed = Scale(esp->speed, spdR);
                    }
                    if (bCol)
                    {
                        esp->colStart[3] = static_cast<std::uint8_t>(std::min(esp->colStart[3] * colR, 255.0f));
                        esp->col[3] *= colR;
                    }
                }
            }
        }
        else
        {
            g.nextCnt--;
        }
        g.time++;
        if (g.lifeMax != 0 && g.lifeMax <= g.time)
        {
            g.dead = true;
        }
    }

    // the sprites: cEsp::CommonMove and each type's move
    Vec3 eye = host.CameraEye(), up = host.CameraUp();
    for (auto& ep : particles_)
    {
        Particle& e = *ep;
        auto world = [&](const Vec3& p) {
            Mtx part;
            if (e.part >= 0 && host.Part(e.model, e.part, part))
            {
                return Apply(part, p);
            }
            return p;
        };
        e.before = world(e.pos);
        if (e.part >= 0 && host.PartCount(e.model) <= 0)
        {
            e.dead = true;
            continue;
        }
        if (e.id == 0x0B)
        {
            e.pos = Sub(e.pos, e.jitter);
        }
        // release from the parent after its frames
        if (e.part >= 0 && e.release != 0xFF && e.release <= e.life)
        {
            Mtx part;
            if (host.Part(e.model, e.part, part))
            {
                e.pos = Apply(part, e.pos);
                e.speed = ApplySR(part, e.speed);
                e.speedPlus = ApplySR(part, e.speedPlus);
                if (e.id == 0x01)
                {
                    e.basePos = e.pos;
                }
            }
            e.model = nullptr;
            e.part = -1;
        }
        if (e.id != 0x01 && (e.posStart == 0 || e.posStart <= e.life))
        {
            e.pos = Add(e.pos, e.speed);
            e.speed = Scale(Add(e.speed, e.speedPlus), e.dSpeed);
        }
        if ((e.id == 0x01 && e.sizeStart <= e.life) || (e.id != 0x01 && (e.sizeStart == 0 || e.sizeStart <= e.life)))
        {
            e.sizeMul += e.sizePlus;
            e.sizePlus *= e.dSizePlus;
            if (e.sizeMul <= 0.0f)
            {
                e.dead = true;
                continue;
            }
        }
        if (e.id != 0x01)
        {
            e.ang = Add(e.ang, e.angPlus);
        }
        if (!ColorUpdate(e.col, e.colD, e.colStart, e.colMax, e.colStartCnt, e.life, e.blend == 3))
        {
            e.dead = true;
            continue;
        }
        if (e.lifeMax != 0 && e.lifeMax <= e.life)
        {
            e.dead = true;
            continue;
        }
        e.life++;
        // AnmMove: the texture's patterns stepped (m_Anm_rate in 32ths of a frame)
        if (e.id != 0x4A)
        {
            const Texture* t = library_.FindTexture(e.tex);
            if (t == nullptr || t->times.empty())
            {
                e.dead = true;
                continue;
            }
            int time = t->times[static_cast<std::size_t>(std::min<int>(e.ptn, static_cast<int>(t->times.size()) - 1))];
            e.anmCnt += e.anmRate;
            bool ended = false;
            while ((e.anmCnt >> 5) > time && !ended)
            {
                e.ptn++;
                e.anmCnt -= time << 5;
                if (e.ptn >= static_cast<int>(t->patterns.size()))
                {
                    if (t->loop == 0)
                    {
                        ended = true;
                    }
                    else
                    {
                        e.ptn = t->loop == 1 ? 0 : static_cast<int>(t->patterns.size()) - 1;
                    }
                }
                time = t->times[static_cast<std::size_t>(std::min<int>(e.ptn, static_cast<int>(t->times.size()) - 1))];
            }
            if (ended)
            {
                e.dead = true;
                continue;
            }
        }
        if (e.id == 0x0B)
        {
            // esp0b: a jitter in the camera's plane every step
            Vec3 look = Normalised(Sub(world(e.pos), eye));
            Vec3 side = Cross(look, up);
            e.jitter = Scale(look, -e.jitterAmp[2]);
            e.jitter = Add(e.jitter, Scale(side, e.jitterAmp[0] * (static_cast<float>(Rnd()) / 128.0f - 1.0f)));
            e.jitter = Add(e.jitter, Scale(up, e.jitterAmp[1] * (static_cast<float>(Rnd()) / 128.0f - 1.0f)));
            if (e.part >= 0)
            {
                Mtx part;
                if (host.Part(e.model, e.part, part))
                {
                    e.jitter = ApplySR(Inverse(part), e.jitter);
                }
            }
            e.pos = Add(e.pos, e.jitter);
        }
        if (e.id == 0x4A)
        {
            float power = e.col[3] + e.col[3];
            if (e.quakeRange != 0.0f)
            {
                float d = Length(Sub(eye, world(e.pos)));
                power = d < e.quakeRange ? power * (e.quakeRange - d) / e.quakeRange : 0.0f;
            }
            frame_.quakes.push_back({e.quakeAxes, power});
        }
        e.hasBefore = true;
    }

    // obj05: the effect models' parts bursting away
    for (auto& bp : bursts_)
    {
        Burst& b = *bp;
        b.before.clear();
        for (auto& p : b.parts)
        {
            b.before.push_back(p.mat);
        }
        if (b.sizeStart <= b.life)
        {
            b.sizeMul += b.sizePlus;
            b.sizePlus *= b.dSizePlus;
            if (b.sizeMul <= 0.0f)
            {
                b.dead = true;
                continue;
            }
        }
        b.ang = Add(b.ang, b.angPlus);
        if (!ColorUpdate(b.col, b.colD, b.colStart, b.colMax, b.colStartCnt, b.life, false))
        {
            b.dead = true;
            continue;
        }
        if (b.lifeMax != 0 && b.lifeMax <= b.life)
        {
            b.dead = true;
            continue;
        }
        b.life++;
        Vec3 scale = {b.sizeX * b.sizeMul, b.sizeY * b.sizeMul, b.sizeX * b.sizeMul};
        Mtx root = Translated(RotMatrix(b.ang), b.pos);
        for (int r = 0; r < 3; r++)
        {
            for (int c = 0; c < 3; c++)
            {
                root[r][c] *= scale[c];
            }
        }
        b.root = root;
        float range = static_cast<float>((b.life + 1) * (b.spd * 2 + 1)) + 1.0f;
        float pow = static_cast<float>(b.pow) * 4096.0f / range;
        float rnd = static_cast<float>(b.rnd) / 32.0f;
        float rotAmp = static_cast<float>(b.rot) * 0.005f;
        for (std::size_t i = 0; i < b.parts.size(); i++)
        {
            Burst::PartState& p = b.parts[i];
            int parentIndex = b.model->bones[i].parent;
            const Mtx parent = parentIndex >= 0 && static_cast<std::size_t>(parentIndex) < i ? b.parts[static_cast<std::size_t>(parentIndex)].mat : b.root;
            if (p.flg == 0)
            {
                p.world = Apply(parent, p.pos);
                Vec3 d = Sub(p.world, Add(b.pos, b.kaboomPos));
                if (Length(d) < range || b.spd == 0xFF)
                {
                    p.flg = 1;
                    if (d == Vec3{})
                    {
                        d[1] = 1.0f;
                    }
                    p.spd = Scale(Normalised(d), pow);
                    float amp = pow * rnd;
                    for (int k = 0; k < 3; k++)
                    {
                        p.spd[k] += amp * RandSeed1_1(b.seed);
                    }
                    for (int k = 0; k < 3; k++)
                    {
                        p.angSpd[k] = rotAmp * RandSeed1_1(b.seed);
                    }
                }
            }
            if (p.flg == 1)
            {
                Mtx inv = Inverse(parent);
                p.pos = Add(p.pos, ApplySR(inv, p.spd));
                p.spd = Scale(p.spd, b.dSpd);
                p.spd[1] += b.gravity;
                p.ang = Add(p.ang, p.angSpd);
                p.world = Apply(parent, p.pos);
                bool hit = false;
                if (b.tool & 1)
                {
                    // the floor under it (EatMgr.getFloor), the part's own size over it
                    float floor = host.Floor(p.world);
                    float ofs = static_cast<float>(b.hitSize);
                    if (floor > NoFloor && p.world[1] - ofs < floor)
                    {
                        p.spd[0] *= b.refRate[0];
                        p.spd[1] *= -b.refRate[1];
                        p.spd[2] *= b.refRate[0];
                        p.world[1] = floor + ofs;
                        hit = true;
                        p.angSpd = Scale(p.angSpd, 0.8f);
                    }
                }
                if (hit)
                {
                    p.pos = Apply(inv, p.world);
                    if (Length(p.spd) < 15.0f)
                    {
                        p.flg = 2;
                    }
                }
            }
            p.mat = Concat(parent, Translated(RotMatrix(p.ang), p.pos));
        }
        if (b.before.size() != b.parts.size() || b.life == 1)
        {
            b.before.clear();
            for (auto& p : b.parts)
            {
                b.before.push_back(p.mat);
            }
        }
    }

    auto gone = [](const auto& v) { return v->dead; };
    std::erase_if(sequences_, gone);
    std::erase_if(emitters_, gone);
    std::erase_if(particles_, gone);
    std::erase_if(bursts_, gone);
    Draw(host);
}

// What to draw: cEsp::ChannelSet's colour and EspCommonTrans's placing (esp_sub.cpp), esp01's strip, esp0e's glow
void Player::Draw(const Host& host)
{
    Vec3 eye = host.CameraEye(), target = host.CameraTarget();
    Vec3 dir = Normalised(Sub(target, eye));
    for (auto& ep : particles_)
    {
        const Particle& e = *ep;
        if (e.id == 0x4A || e.partsNo >= PartsScreenFirst && e.partsNo <= PartsScreenLast)
        {
            continue;      // (draws nothing; screen sprites aren't the scene's)
        }
        const Texture* t = library_.FindTexture(e.tex);
        if (t == nullptr || e.ptn >= static_cast<int>(t->patterns.size()))
        {
            continue;
        }
        Mtx part = Identity();
        bool onPart = e.part >= 0 && host.Part(e.model, e.part, part);
        Vec3 place = onPart ? Apply(part, e.pos) : e.pos;
        std::array<std::uint8_t, 4> c;
        if (e.premultiplied)
        {
            for (int k = 0; k < 3; k++)
            {
                c[k] = static_cast<std::uint8_t>(e.col[k] * e.col[3] * (1.0f / 255.0f));
            }
            c[3] = 0xFF;
        }
        else
        {
            for (int k = 0; k < 4; k++)
            {
                c[k] = static_cast<std::uint8_t>(e.col[k]);
            }
        }
        if (e.delFar != 0.0f)
        {
            float dot = Dot(dir, Sub(place, eye));
            if (dot < e.delFar * 10.0f)
            {
                float rate = std::clamp(1.0f - (e.delFar * 10.0f - dot) / ((e.delFar - e.delNear) * 10.0f), 0.0f, 1.0f);
                if (e.premultiplied)
                {
                    for (int k = 0; k < 3; k++)
                    {
                        c[k] = static_cast<std::uint8_t>(c[k] * rate);
                    }
                }
                else
                {
                    c[3] = static_cast<std::uint8_t>(c[3] * rate);
                }
            }
        }
        if (e.id == 0x0E && e.delDist != 0.0f)
        {
            // esp0e's GetDistAlpha (its screen-centre, facing and Z-buffer tests aren't made here)
            float a = std::clamp(Length(Sub(place, eye)) / e.delDist, 0.0f, 1.0f);
            c[3] = static_cast<std::uint8_t>(c[3] * (1.0f - a));
        }
        if (c[3] == 0 && !e.premultiplied)
        {
            continue;
        }
        // ChannelSet's TEV: the material colour over 255, x4 where its colour op (0x80; 0x40 lit, the light taken as 1) or alpha op
        // (0x20000) scales by 4
        std::array<float, 4> modulate;
        for (int k = 0; k < 4; k++)
        {
            modulate[k] = c[k] / 255.0f;
        }
        if (e.tool & (0x80 | 0x40))
        {
            for (int k = 0; k < 3; k++)
            {
                modulate[k] *= 4.0f;
            }
        }
        if (e.tool & 0x20000)
        {
            modulate[3] *= 4.0f;
        }
        if (e.id == 0x01)
        {
            // esp01: the trail replayed from where it left, segment by segment
            Mtx m = Translated(RotMatrix(e.ang), e.basePos);
            if (onPart)
            {
                m = Concat(part, m);
            }
            Vec3 spd = ApplySR(m, e.speed), acc = ApplySR(m, e.speedPlus), org = Apply(m, Vec3{});
            std::vector<Vec3> pts;
            for (int i = 0; i < e.wari + 1; i++)
            {
                int n = std::max(0, static_cast<int>(e.life) - i * (e.longNum + 1));
                Vec3 p = org, s = spd;
                for (int j = 0; j < n; j++)
                {
                    p = Add(p, s);
                    s = Scale(Add(s, acc), e.dSpeed);
                }
                pts.push_back(p);
            }
            StripDraw strip;
            strip.texture = e.tex;
            strip.pattern = e.ptn;
            strip.flipS = e.tool & 2;
            strip.flipT = e.tool & 4;
            strip.modulate = modulate;
            strip.blend = e.blend;
            std::array<Vec3, 4> v{};
            for (int i = 0; i < e.wari; i++)
            {
                Vec3 d = Sub(pts[i + 1], pts[i]);
                Vec3 cross = Cross(d, pts[i]);
                if (cross == Vec3{})
                {
                    continue;
                }
                cross = Normalised(cross);
                float rate = e.wari > 1 ? static_cast<float>(i) / static_cast<float>(e.wari - 1) : 0.0f;
                float half = (rate * e.sizeY + (1.0f - rate) * e.sizeX) * e.sizeMul;
                Vec3 q0 = Scale(cross, half), q1 = Scale(cross, -half);
                if (i == 0)
                {
                    v[0] = Add(pts[i], q0);
                    v[1] = Add(pts[i], q1);
                }
                else
                {
                    v[0] = v[2];
                    v[1] = v[3];
                }
                v[2] = Add(pts[i + 1], q0);
                v[3] = Add(pts[i + 1], q1);
                strip.quads.push_back(v);
                float tw = 1.0f / static_cast<float>(e.wari);
                strip.uvs.push_back({0.0f, (e.tool & 4) ? 1.0f - tw * i : tw * i, 1.0f, tw});
            }
            frame_.strips.push_back(std::move(strip));
            continue;
        }
        SpriteDraw s;
        s.texture = e.tex;
        s.pattern = e.ptn;
        s.place = place;
        s.before = e.hasBefore ? e.before : place;
        s.sizeX = e.sizeX * e.sizeMul;
        s.sizeY = e.sizeY * e.sizeMul;
        s.anchorX = t->cx == 0 ? -0.5f : -static_cast<float>(t->cx) / static_cast<float>(t->anmWidth);
        s.anchorY = t->cy == 0 ? -0.5f : static_cast<float>(t->cy) / static_cast<float>(t->anmHeight) - 1.0f;
        s.flipS = e.tool & 2;
        s.flipT = e.tool & 4;
        s.modulate = modulate;
        s.blend = e.blend;
        if (e.tool & 0x80001)
        {
            // its own turn in the world (a parent's turn, the camera's pan about y for 0x80000, its Rz Ry Rx)
            Mtx m = RotMatrix(e.ang);
            if (e.tool & 0x80000)
            {
                Vec3 look = Sub(target, eye);
                m = Concat(RotMatrix({0, std::atan2(look[0], look[2]), 0}), m);
            }
            if (onPart)
            {
                m = Concat(part, m);
            }
            s.facing = false;
            s.turn = m;
        }
        else
        {
            s.turnZ = e.ang[2];
        }
        frame_.sprites.push_back(s);
    }
    for (auto& bp : bursts_)
    {
        const Burst& b = *bp;
        ModelDraw d;
        d.model = b.modelId;
        for (const auto& p : b.parts)
        {
            d.bones.push_back(p.mat);
        }
        d.before = b.before.size() == d.bones.size() ? b.before : d.bones;
        d.colour = {static_cast<std::uint8_t>(b.col[0]), static_cast<std::uint8_t>(b.col[1]), static_cast<std::uint8_t>(b.col[2])};
        d.fade = std::min(b.col[3], 255.0f) / 255.0f;
        d.blend = b.blend;
        frame_.models.push_back(std::move(d));
    }
}
}
