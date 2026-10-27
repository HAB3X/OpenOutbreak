// A model's motion as Resident Evil 4 plays it (re4_motion_player.h)
#include "re4_motion_player.h"

#include <cmath>

namespace re4
{
namespace
{
std::uint16_t U16(std::span<const std::uint8_t> d, std::size_t at) { return static_cast<std::uint16_t>(d[at] | d[at + 1] << 8); }

Mat4 Inverse(const Mat4& m)    // a turn and a place
{
    Mat4 r{};
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            r[i][j] = m[j][i];
    for (int i = 0; i < 3; i++)
        r[i][3] = -(r[i][0] * m[0][3] + r[i][1] * m[1][3] + r[i][2] * m[2][3]);
    r[3][3] = 1;
    return r;
}

Mat4 Times(const Mat4& a, const Mat4& b)
{
    Mat4 r{};
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            r[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j] + a[i][3] * b[3][j];
    return r;
}

using Quat = std::array<float, 4>;   // x, y, z, w

Quat QuatOf(const Mat4& m)
{
    float t = m[0][0] + m[1][1] + m[2][2];
    Quat q;
    if (t > 0)
    {
        float s = std::sqrt(t + 1.0f) * 2;
        q = {(m[2][1] - m[1][2]) / s, (m[0][2] - m[2][0]) / s, (m[1][0] - m[0][1]) / s, 0.25f * s};
    }
    else if (m[0][0] > m[1][1] && m[0][0] > m[2][2])
    {
        float s = std::sqrt(1.0f + m[0][0] - m[1][1] - m[2][2]) * 2;
        q = {0.25f * s, (m[0][1] + m[1][0]) / s, (m[0][2] + m[2][0]) / s, (m[2][1] - m[1][2]) / s};
    }
    else if (m[1][1] > m[2][2])
    {
        float s = std::sqrt(1.0f + m[1][1] - m[0][0] - m[2][2]) * 2;
        q = {(m[0][1] + m[1][0]) / s, 0.25f * s, (m[1][2] + m[2][1]) / s, (m[0][2] - m[2][0]) / s};
    }
    else
    {
        float s = std::sqrt(1.0f + m[2][2] - m[0][0] - m[1][1]) * 2;
        q = {(m[0][2] + m[2][0]) / s, (m[1][2] + m[2][1]) / s, 0.25f * s, (m[1][0] - m[0][1]) / s};
    }
    return q;
}

Quat Slerp(Quat a, Quat b, float t)
{
    float d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
    if (d < 0)
    {
        d = -d;
        for (float& v : b)
            v = -v;
    }
    float wa = 1 - t, wb = t;
    if (d < 0.9995f)
    {
        float th = std::acos(d), s = std::sin(th);
        wa = std::sin((1 - t) * th) / s;
        wb = std::sin(t * th) / s;
    }
    Quat q;
    float n = 0;
    for (int i = 0; i < 4; i++)
    {
        q[i] = a[i] * wa + b[i] * wb;
        n += q[i] * q[i];
    }
    n = std::sqrt(n);
    for (float& v : q)
        v /= n;
    return q;
}

void SetTurn(Mat4& m, const Quat& q)
{
    float x = q[0], y = q[1], z = q[2], w = q[3];
    m[0][0] = 1 - 2 * (y * y + z * z), m[0][1] = 2 * (x * y - z * w), m[0][2] = 2 * (x * z + y * w);
    m[1][0] = 2 * (x * y + z * w), m[1][1] = 1 - 2 * (x * x + z * z), m[1][2] = 2 * (y * z - x * w);
    m[2][0] = 2 * (x * z - y * w), m[2][1] = 2 * (y * z + x * w), m[2][2] = 1 - 2 * (x * x + y * y);
}
}  // namespace

bool Sequence::Parse(std::span<const std::uint8_t> d, std::string& error)
{
    if (d.size() < 4)
    {
        error = "shorter than a sequence's head";
        return false;
    }
    std::size_t n = U16(d, 0);
    if (4 + 4 * n > d.size())
    {
        error = "its keys run past its end";
        return false;
    }
    flag = d[2];
    keys.resize(n);
    // the PS2's key is the decomp's SEQUENCE_DATA (u16 Frame, u8 Se, u8 Free) as one little-endian word: the free bits first,
    // then the sound, then the frame (em10.dat's 0x87, the grab: Free 2 on its catch frames, 14 to 24; its walk's 9: a footstep
    // sound at keys 14, 37, 60 and 86; every key's frame its own number, 64ths)
    for (std::size_t k = 0; k < n; k++)
        keys[k] = {U16(d, 6 + 4 * k), d[5 + 4 * k], d[4 + 4 * k]};
    return true;
}

void MotionPlayer::Set(const Motion* motion, const Sequence* sequence, int blend, std::uint32_t newFlags, int frame)
{
    m_motion = motion;
    m_sequence = sequence && !sequence->keys.empty() ? sequence : nullptr;
    flags = newFlags;
    state = 0;
    speed = 1.0f;
    if (m_motion == nullptr)
        return;
    if (m_sequence == nullptr)
    {
        m_keys = static_cast<std::uint16_t>(m_motion->last + ((flags & Loop) ? 0 : 1));
        frame = std::min(frame, m_keys - 1);
        sequenceFrame = static_cast<float>(frame);
        key = keyOld = keyOld2 = {static_cast<std::uint16_t>(sequenceFrame * 64.0f), 0, 0};
    }
    else
    {
        m_keys = static_cast<std::uint16_t>(m_sequence->keys.size());
        frame = std::min(frame, m_keys - 1);
        sequenceFrame = static_cast<float>(frame);
        key = keyOld = m_sequence->keys[static_cast<std::size_t>(frame)];
        keyOld2 = {key.frame, 0, 0};
        if (m_sequence->flag & 1)
            flags |= 0x1000;
    }
    shownFrame = FrameOf(key);
    // the root's place and turn now (none for a motion without a root key: not the motion before's left over), and how far a
    // whole run of the motion takes it (for a loop)
    Vec3 p0{}, t0{}, p1{}, t1{};
    m_rootPlace = {};
    m_rootTurn = {};
    RootTravel(*m_motion, shownFrame, m_rootPlace, m_rootTurn);
    RootTravel(*m_motion, 0.0f, p0, t0);
    RootTravel(*m_motion, static_cast<float>(m_motion->last), p1, t1);
    for (int i = 0; i < 3; i++)
    {
        m_placeLoop[i] = p1[i] - p0[i];
        m_turnLoop[i] = std::remainder(t1[i] - t0[i], 6.2831853f);
    }
    m_blendFrames = m_blendLeft = blend > 0 && !m_local.empty() ? blend : 0;
    if (m_blendFrames)
        m_from = m_local;
}

void MotionPlayer::SequenceStep()
{
    keyOld2 = keyOld;
    if (flags & Paused)
    {
        keyOld = key;
        key.sound = 0;
        state &= 0xFFF0;
        return;
    }
    state = 0;
    float last = static_cast<float>(m_keys);
    if (flags & Backwards)
    {
        if (sequenceFrame <= 0.0f)
        {
            state = (flags & Loop) ? LoopedBack : EndedBack;
            sequenceFrame = (flags & Loop) ? sequenceFrame + last : 0.0f;
        }
        else
            sequenceFrame -= speed;
    }
    else
    {
        sequenceFrame += speed;
        if (sequenceFrame >= last)
        {
            state = (flags & Loop) ? Looped : Ended;
            sequenceFrame = (flags & Loop) ? sequenceFrame - last : last - 1;
        }
    }
    keyOld = key;
    if (m_sequence == nullptr)
    {
        key = {static_cast<std::uint16_t>(sequenceFrame * 64.0f), 0, 0};
        return;
    }
    std::uint16_t at = static_cast<std::uint16_t>(sequenceFrame);
    key = m_sequence->keys[at];
    if (static_cast<float>(at) != sequenceFrame)
    {
        // between two keys: the frame shown part way between theirs (to the motion's end past the last key)
        float part = sequenceFrame - static_cast<float>(at);
        std::uint16_t next = static_cast<std::uint16_t>(sequenceFrame + 1.0f);
        if (next >= m_keys)
        {
            float end = static_cast<float>(m_motion->last) * 64.0f;
            if (end == static_cast<float>(key.frame))
                key.frame = static_cast<std::uint16_t>(part * 64.0f);
            else if (m_sequence->keys[0].frame == 0)
                key.frame = static_cast<std::uint16_t>(key.frame + part * (end - key.frame));
        }
        else
            key.frame = static_cast<std::uint16_t>(key.frame + part * (m_sequence->keys[next].frame - key.frame));
    }
}

std::uint16_t MotionPlayer::Move(Vec3& travel, float& turnY)
{
    travel = {};
    turnY = 0.0f;
    if (m_motion == nullptr)
        return state;
    // MotionGetSpeed: the root's change since the last frame (across a loop the run's whole travel added), turned back by the
    // root's own turn of the last frame
    Vec3 place{}, turn{};
    shownFrame = FrameOf(key);
    Vec3 placeOld = m_rootPlace, turnOld = m_rootTurn;
    RootTravel(*m_motion, shownFrame, place, turn);
    m_rootPlace = place;
    m_rootTurn = turn;
    for (int i = 0; i < 3; i++)
    {
        travel[i] = place[i] - placeOld[i];
        float t = turn[i] - turnOld[i];
        if (state & Looped)
            travel[i] += m_placeLoop[i], t += m_turnLoop[i];
        else if (state & LoopedBack)
            travel[i] -= m_placeLoop[i], t -= m_turnLoop[i];
        if (i == 1)
            turnY = t;
    }
    float c = std::cos(turnOld[1]), s = std::sin(turnOld[1]);
    Vec3 t = travel;
    travel = {c * t[0] - s * t[2], t[1], s * t[0] + c * t[2]};   // RotRad y with its z row negated, as MotionGetSpeed
    if (flags & Mirrored)
    {
        turnY = -turnY;
        travel[0] = -travel[0];
    }
    if (!(flags & MoveByRoot))
    {
        travel = {};
        turnY = 0.0f;
    }
    SequenceStep();
    return state;
}

void MotionPlayer::Pose(std::span<const Bone> bones, std::span<const int> flip, std::vector<Mat4>& world)
{
    if (m_motion == nullptr)
        return;
    Locals locals;
    Sample(*m_motion, shownFrame, bones.size(), locals, (flags & Mirrored) ? flip : std::span<const int>{});
    Solve(bones, *m_motion, locals, world);
    std::size_t count = bones.size();
    m_local.assign(count, {});
    for (std::size_t i = 0; i < count; i++)
        m_local[i] = bones[i].parent >= 0 ? Times(Inverse(world[static_cast<std::size_t>(bones[i].parent)]), world[i]) : world[i];
    if (m_blendLeft <= 0 || m_from.size() != count)
        return;
    // MotionHokan: each bone's local matrix from the one it had when the motion was set, its place in a straight line and its
    // turn by slerp, the share of the new growing a frame
    m_blendLeft--;
    float t = static_cast<float>(m_blendFrames - m_blendLeft) / static_cast<float>(m_blendFrames);
    for (std::size_t i = 0; i < count; i++)
    {
        Mat4 m = m_local[i];
        SetTurn(m, Slerp(QuatOf(m_from[i]), QuatOf(m_local[i]), t));
        for (int r = 0; r < 3; r++)
            m[r][3] = m_from[i][r][3] * (1 - t) + m_local[i][r][3] * t;
        m_local[i] = m;
    }
    for (std::size_t i = 0; i < count; i++)
        world[i] = bones[i].parent >= 0 ? Times(world[static_cast<std::size_t>(bones[i].parent)], m_local[i]) : m_local[i];
}
}  // namespace re4
