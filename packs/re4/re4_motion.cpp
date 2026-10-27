// RE4 motions (re4_motion.h): tools/guest/re4_motion.py's reading and posing, the same steps in the same order
#include "re4_motion.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <utility>

namespace re4
{
namespace
{
// A key layout: bytes a key, then the value's, the in-tangent's and the out-tangent's form and place ('f' a float, 'h' and
// 'b' 16 and 8 bit 1/10000ths; 0 none)
struct Layout
{
    int size;
    char forms[3];
    int offsets[3];
};

bool LayoutOf(int layout, Layout& out)
{
    switch (layout)
    {
    case 0: out = {12, {'f', 'f', 'f'}, {0, 4, 8}}; return true;
    case 1: out = {8, {'f', 'h', 'h'}, {0, 4, 6}}; return true;
    case 2: out = {6, {'f', 'b', 'b'}, {0, 4, 5}}; return true;
    case 4: out = {10, {'h', 'f', 'f'}, {0, 2, 6}}; return true;
    case 5: out = {6, {'h', 'h', 'h'}, {0, 2, 4}}; return true;
    case 6: out = {4, {'h', 'b', 'b'}, {0, 2, 3}}; return true;
    case 8: out = {9, {'b', 'f', 'f'}, {0, 1, 5}}; return true;
    case 9: out = {5, {'b', 'h', 'h'}, {0, 1, 3}}; return true;
    case 10: out = {3, {'b', 'b', 'b'}, {0, 1, 2}}; return true;
    case 15: out = {4, {'f', 0, 0}, {0, 0, 0}}; return true;
    default: return false;
    }
}

float Number(const std::uint8_t* p, char form)
{
    if (form == 'f')
    {
        float f;
        std::memcpy(&f, p, 4);
        return f;
    }
    if (form == 'h')
    {
        std::int16_t s;
        std::memcpy(&s, p, 2);
        return s * 0.0001f;
    }
    return static_cast<std::int8_t>(*p) * 0.0001f;
}

std::uint16_t U16(std::span<const std::uint8_t> d, std::size_t at) { return static_cast<std::uint16_t>(d[at] | d[at + 1] << 8); }
std::uint32_t U32(std::span<const std::uint8_t> d, std::size_t at)
{
    return d[at] | d[at + 1] << 8 | d[at + 2] << 16 | static_cast<std::uint32_t>(d[at + 3]) << 24;
}

using Vec3 = std::array<float, 3>;
using Mat3 = std::array<Vec3, 3>;  // [row][column]

Vec3 Sub(const Vec3& a, const Vec3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
float Dot(const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
float Length(const Vec3& v) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }
Vec3 Normal(const Vec3& v)
{
    float l = Length(v);
    return {v[0] / l, v[1] / l, v[2] / l};
}
Vec3 Cross(const Vec3& a, const Vec3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
Vec3 Times(const Mat3& m, const Vec3& v)
{
    return {m[0][0] * v[0] + m[0][1] * v[1] + m[0][2] * v[2], m[1][0] * v[0] + m[1][1] * v[1] + m[1][2] * v[2],
            m[2][0] * v[0] + m[2][1] * v[1] + m[2][2] * v[2]};
}
Mat3 Times(const Mat3& a, const Mat3& b)
{
    Mat3 r{};
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            r[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
    return r;
}
Mat3 Transposed(const Mat3& m)
{
    Mat3 r{};
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            r[i][j] = m[j][i];
    return r;
}
Mat3 Columns(const Vec3& x, const Vec3& y, const Vec3& z)
{
    return {{{x[0], y[0], z[0]}, {x[1], y[1], z[1]}, {x[2], y[2], z[2]}}};
}

// The game's turn of Euler angles: Rz * Ry * Rx (math_sub.cpp's RotMatrix in the decomp)
Mat3 Turn(const Vec3& a)
{
    float sx = std::sin(a[0]), sy = std::sin(a[1]), sz = std::sin(a[2]);
    float cx = std::cos(a[0]), cy = std::cos(a[1]), cz = std::cos(a[2]);
    return {{{cz * cy, cz * sx * sy - sz * cx, cz * cx * sy + sz * sx},
             {sz * cy, sz * sx * sy + cz * cx, sz * cx * sy - cz * sx},
             {-sy, cy * sx, cy * cx}}};
}

// A turn whose z axis is `z` and whose y (or x) axis is `other`, made square (SetOrientationZY / ZX)
Mat3 Orient(const Vec3& zIn, const Vec3& otherIn, bool otherIsY)
{
    Vec3 z = Normal(zIn), o = Normal(otherIn), x, y;
    if (otherIsY)
    {
        x = Normal(Cross(o, z));
        y = Normal(Cross(z, x));
    }
    else
    {
        y = Normal(Cross(z, o));
        x = Normal(Cross(y, z));
    }
    return Columns(x, y, z);
}

// A turn by `angle` about `axis` (PSMTXRotAxisRad)
Mat3 About(const Vec3& axisIn, float angle)
{
    Vec3 a = Normal(axisIn);
    float c = std::cos(angle), s = std::sin(angle), t = 1 - c;
    float x = a[0], y = a[1], z = a[2];
    return {{{t * x * x + c, t * x * y - s * z, t * x * z + s * y},
             {t * x * y + s * z, t * y * y + c, t * y * z - s * x},
             {t * x * z - s * y, t * y * z + s * x, t * z * z + c}}};
}

Mat4 Compose(const Mat3& r, const Vec3& place)
{
    Mat4 m{};
    for (int i = 0; i < 3; i++)
    {
        for (int j = 0; j < 3; j++)
            m[i][j] = r[i][j];
        m[i][3] = place[i];
    }
    m[3][3] = 1;
    return m;
}
Mat4 Times(const Mat4& a, const Mat4& b)
{
    Mat4 r{};
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            r[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j] + a[i][3] * b[3][j];
    return r;
}
Mat3 Rotation(const Mat4& m) { return {{{m[0][0], m[0][1], m[0][2]}, {m[1][0], m[1][1], m[1][2]}, {m[2][0], m[2][1], m[2][2]}}}; }
Vec3 Place(const Mat4& m) { return {m[0][3], m[1][3], m[2][3]}; }

constexpr float kTwoPi = 6.283185307179586f;
}  // namespace

float Axis::At(float frame) const
{
    if (frame >= frames.back())
        return values.back();
    if (frame <= frames.front())
        return values.front();
    std::size_t i = 0;
    while (i + 1 < frames.size() && frames[i + 1] <= frame)
        i++;
    float t = (frame - frames[i]) / static_cast<float>(frames[i + 1] - frames[i]);
    float t2 = t * t, t3 = t2 * t;
    float h01 = -2 * t3 + 3 * t2, h11 = t3 - t2, h10 = h11 - t2 + t;
    return values[i] * (1 - h01) + values[i + 1] * h01 + outs[i] * h10 + ins[i + 1] * h11;
}

bool Motion::Parse(std::span<const std::uint8_t> d, std::string& error)
{
    if (d.size() < 3)
    {
        error = "shorter than an FCV's head";
        return false;
    }
    last = U16(d, 0) & 0x3FFF;
    std::size_t count = d[2];
    std::size_t table = ((3 + 3 * count + 3) & ~std::size_t{3}) + 4;
    if (table + 4 * count > d.size())
    {
        error = "its joint table runs past its end";
        return false;
    }
    joints.assign(count, {});
    for (std::size_t i = 0; i < count; i++)
    {
        std::uint16_t info = U16(d, 3 + 2 * i);
        Joint& j = joints[i];
        j.kind = info & 0xFF;
        j.channel = (info >> 8) & 0xF;
        j.part = d[3 + 2 * count + i];
        Layout layout;
        if (!LayoutOf(info >> 12, layout))
        {
            error = "joint " + std::to_string(i) + ": key layout " + std::to_string(info >> 12) + ", which the game doesn't have";
            return false;
        }
        bool posed = j.channel != 6 && j.channel != 7 && j.kind != 1 && j.kind != 0x40;
        if (posed && (j.kind & 0x30) && j.channel > 5)
        {
            error = "joint " + std::to_string(i) + ": an IK chain with bend channel " + std::to_string(j.channel);
            return false;
        }
        std::size_t at = U32(d, table + 4 * i);
        for (Axis& axis : j.axes)
        {
            if (at + 2 > d.size())
            {
                error = "joint " + std::to_string(i) + ": its keys run past the end";
                return false;
            }
            std::size_t n = U16(d, at);
            std::size_t keys = at + 2 + 2 * n;
            if (keys + static_cast<std::size_t>(layout.size) * n > d.size() || (posed && n == 0))
            {
                error = "joint " + std::to_string(i) + ": " + (n ? "its keys run past the end" : "an axis without keys");
                return false;
            }
            axis = {};
            for (std::size_t k = 0; k < n; k++)
            {
                axis.frames.push_back(U16(d, at + 2 + 2 * k));
                const std::uint8_t* key = d.data() + keys + layout.size * k;
                axis.values.push_back(Number(key + layout.offsets[0], layout.forms[0]));
                axis.ins.push_back(layout.forms[1] ? Number(key + layout.offsets[1], layout.forms[1]) : 0.0f);
                axis.outs.push_back(layout.forms[2] ? Number(key + layout.offsets[2], layout.forms[2]) : 0.0f);
            }
            at = keys + layout.size * n;
        }
    }
    return true;
}

void Sample(const Motion& motion, float frame, std::size_t count, Locals& out, std::span<const int> flip)
{
    out.turn.assign(count, {});
    out.place.assign(count, {});
    out.placed.assign(count, false);
    for (const Joint& j : motion.joints)
    {
        if (j.channel == 6 || j.channel == 7 || j.kind == 1 || j.kind == 0x40)
            continue;
        // MotionMoveCore: a mirrored motion's part is its flip table's partner, its turn's y and z and its place's x negated
        std::size_t part = j.part;
        if (!flip.empty() && part < flip.size() && flip[part] >= 0)
            part = static_cast<std::size_t>(flip[part]);
        if (part >= count)
            continue;
        Vec3 v{j.axes[0].At(frame), j.axes[1].At(frame), j.axes[2].At(frame)};
        if ((j.kind & 2) || (j.kind & 0x30))
        {
            for (float& a : v)
                a = std::remainder(a, kTwoPi);
            if (!flip.empty())
                v[1] = -v[1], v[2] = -v[2];
            out.turn[part] = v;
        }
        else if (j.kind & 4)
        {
            if (!flip.empty())
                v[0] = -v[0];
            out.place[part] = v;
            out.placed[part] = true;
        }
    }
}

bool RootTravel(const Motion& motion, float frame, Vec3& place, Vec3& turn)
{
    bool any = false;
    for (const Joint& j : motion.joints)
    {
        if (j.kind != 1 && j.kind != 0x40)
            continue;
        Vec3 v{j.axes[0].At(frame), j.axes[1].At(frame), j.axes[2].At(frame)};
        (j.kind == 1 ? place : turn) = v;
        any = true;
    }
    return any;
}

void Pose(std::span<const Bone> bones, const Motion& motion, float frame, std::vector<Mat4>& world)
{
    Locals locals;
    Sample(motion, frame, bones.size(), locals);
    Solve(bones, motion, locals, world);
}

void Solve(std::span<const Bone> bones, const Motion& motion, const Locals& locals, std::vector<Mat4>& world)
{
    std::size_t count = bones.size();
    const std::vector<Vec3>& turn = locals.turn;
    const std::vector<Vec3>& place = locals.place;
    const std::vector<bool>& placed = locals.placed;
    auto local = [&](std::size_t i) { return Compose(Turn(turn[i]), placed[i] ? place[i] : bones[i].rest); };

    world.assign(count, Mat4{});
    std::function<void(std::size_t)> putBelow = [&](std::size_t i) {
        world[i] = bones[i].parent >= 0 ? Times(world[bones[i].parent], local(i)) : local(i);
        for (std::size_t c = 0; c < count; c++)
            if (bones[c].parent == static_cast<int>(i))
                putBelow(c);
    };
    for (std::size_t i = 0; i < count; i++)
        if (bones[i].parent < 0)
            putBelow(i);

    std::vector<Vec3> bind(count, Vec3{});
    for (std::size_t i = 0; i < count; i++)
        for (int b = static_cast<int>(i); b >= 0; b = bones[b].parent)
            for (int k = 0; k < 3; k++)
                bind[i][k] += bones[b].rest[k];

    static const Vec3 kAxes[6] = {{0, 1, 0}, {0, -1, 0}, {1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}};
    for (const Joint& j : motion.joints)
    {
        // IKInit: kinds 0x10 and 0x20 a leg (hip, knee, ankle); 0x20 alone also heel2toe: the ankle's keys are where the
        // toe lands; 0x80 with 0x20 an arm whose end is the hand's end (part + 3), solved to it, the wrist carried by the
        // forearm and the hand's twist shared back along the arm (InverseKinematics' 0x100 branch)
        bool arm = (j.kind & 0x80) && (j.kind & 0x20), toeLed = (j.kind & 0x20) && !arm;
        if (!(j.kind & 0x30) || j.part + ((arm || toeLed) ? 3u : 2u) >= count)
            continue;
        std::size_t hip = j.part, knee = hip + 1, end = arm ? hip + 3 : hip + 2;
        Mat3 bend = Orient(Sub(bind[end], bind[hip]), kAxes[j.channel], true);
        Vec3 up = Times(bend, Vec3{1, 0, 0});
        float thigh = Length(Sub(bind[knee], bind[hip])), shin = Length(Sub(bind[end], bind[knee]));
        Mat3 endTurn = Turn(turn[end]);
        Vec3 target = placed[end] ? place[end] : bind[end];
        if (toeLed)
        {
            std::size_t toe = hip + 3;
            target = Sub(target, Times(endTurn, placed[toe] ? place[toe] : bones[toe].rest));
        }
        Vec3 start = Place(world[hip]);
        float reach = Length(Sub(target, start));
        float a1 = 0, a2 = 0;
        if (reach < thigh + shin)
        {
            a1 = std::acos(std::clamp((thigh * thigh + reach * reach - shin * shin) / (2 * thigh * reach), -1.0f, 1.0f));
            a2 = std::acos(std::clamp((reach * reach + shin * shin - thigh * thigh) / (2 * reach * shin), -1.0f, 1.0f));
        }
        Mat3 aim = Times(Orient(Sub(target, start), Times(Rotation(world[hip]), up), false), Transposed(bend));
        world[hip] = Compose(Times(aim, About(up, -a1)), start);
        Vec3 kneePlace = Place(Times(world[hip], Compose(Turn(Vec3{}), bones[knee].rest)));
        world[knee] = Compose(Times(aim, About(up, a2)), kneePlace);
        world[end] = Compose(endTurn, target);
        if (arm)
        {
            std::size_t wrist = hip + 2;
            world[wrist] = Times(world[knee], local(wrist));
            // IK_TWIST_ANGLE: the hand's turn about the forearm, from the hand's x and z axes in the wrist's frame
            Mat3 wristTurn = Rotation(world[wrist]);
            Vec3 a = Times(Transposed(wristTurn), Vec3{endTurn[0][0], endTurn[1][0], endTurn[2][0]});
            Vec3 b = Times(Transposed(wristTurn), Vec3{endTurn[0][2], endTurn[1][2], endTurn[2][2]});
            Vec3 c = Cross(a, Vec3{0, 1, 0});
            if (Length(c) > 1e-6f)
            {
                float angle = std::acos(std::clamp(Dot(c, b) / (Length(c) * Length(b)), -1.0f, 1.0f));
                if (Dot(Cross(c, b), a) < 0)
                    angle = -angle;
                for (auto [q, rate] : {std::pair{wrist, 0.5f}, std::pair{knee, 0.25f}, std::pair{hip, 0.125f}})
                {
                    Mat3 r = Rotation(world[q]);
                    world[q] = Compose(Times(About(Vec3{r[0][0], r[1][0], r[2][0]}, angle * rate), r), Place(world[q]));
                }
            }
        }
        else if (toeLed)
            world[end] = Compose(endTurn, Place(Times(world[knee], Compose(Turn(Vec3{}), Sub(bind[end], bind[knee])))));
        for (std::size_t c = 0; c < count; c++)
            if (bones[c].parent == static_cast<int>(end))
                putBelow(c);
    }
}
}  // namespace re4
