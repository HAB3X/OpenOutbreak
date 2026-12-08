// The Modern camera's view of the game's memory (modern_camera_game.h).
#include "modern_camera_game.h"

#include "guest_memory.h"
#include "restroom_mirrors.h"

#include "ps2/recomp.h"

#include <algorithm>
#include <bit>
#include <cmath>

namespace ModernCamera
{
// File 1 (SLPM-65428): each address read from the decomp's symbols and structures (docs/research/camera-decomp.md), the camera block's
// fields from `Camera`, the characters' from `DrawObjFull`, the room's from `Room` and `RoomCams`
const Layout File1 = {.name = "file1",
                      .eye = 0x306338,
                      .target = 0x306344,
                      .nearValue = 0x30637C,
                      .farPlane = 0x306378,
                      .fovDeg = 0x306380,
                      .block = 0x306320,
                      .blockSize = 0x70,
                      .aspect = 0x239D48,
                      .entityLight = 0x306298,
                      .entityLightMode = 0x3062BC,
                      .frames = 0x3065C4,
                      .playMode = 0x3065C2,
                      .controlType = 0x3065BC,
                      .padRecords = 0x306410,
                      .buttonMap = 0x2168C0,
                      .padFrames = 0x258698,
                      .characters = 0x476DD0,
                      .characterSize = 0x10E0,
                      .localPlayerId = 0x48BF7D,
                      .enemies = 0x3FFCA0,
                      .enemySize = 0xD90,
                      .enemyFlags = 0xC94,
                      .cuts = 0x3AEF50,
                      .cutRecords = 0x34,
                      .objectCount = 0x470902,
                      .objectFlags = 0x470930,
                      .objectMatrices = 0x470BB0,
                      .castFunction = 0x5494C0,
                      .nearHide = 0x6D6CF0,
                      .systemPadPressed = 0x3063E0,
                      .roomNow = 0x3065AC,
                      .field = File1Fields};

// File 2 (SLPM-65692): the same code at the addresses of its map (the camera block is File 1's + 0xD210, the characters' fields from 0xB1C on
// sit higher: object.h's header)
const Layout File2 = {.name = "file2",
                      .eye = 0x313548,
                      .target = 0x313554,
                      .nearValue = 0x31358C,
                      .farPlane = 0x313588,
                      .fovDeg = 0x313590,
                      .block = 0x313530,
                      .blockSize = 0x70,
                      .aspect = 0x2491FC,
                      .entityLight = 0x3134A8,
                      .entityLightMode = 0x3134CC,
                      .frames = 0x3137D4,
                      .playMode = 0x3137D2,
                      .controlType = 0x3137CC,
                      .padRecords = 0x313620,
                      .buttonMap = 0x21C160,
                      .padFrames = 0x267918,
                      .characters = 0x47BD30,
                      .characterSize = 0x1100,
                      .localPlayerId = 0x4912BD,
                      .enemies = 0x403DB0,
                      .enemySize = 0xDB0,
                      .enemyFlags = 0xCB0,
                      .cuts = 0x3B31D0,
                      .cutRecords = 0x30,
                      .objectCount = 0x475052,
                      .objectFlags = 0x475080,
                      .objectMatrices = 0x475300,
                      .castFunction = 0x549660,
                      .nearHide = 0x718DB0,
                      .systemPadPressed = 0x3135F0,
                      .roomNow = 0x3137BC,
                      .field = File2Fields};

namespace
{
// A cut's header and records (Layout::cuts)
constexpr uint32_t CutCountAt = 1, CutCurrentAt = 3, CutForceIndexAt = 5, CutForceOnAt = 6;
constexpr uint32_t CutSize = 0x198, CutFovAt = 0x14, CutEyeAt = 0xA0, CutTargetAt = 0xB8;
constexpr uint32_t CutMask = 0x154; // 4 words, bit i: object i drawn by this cut
// An enemy record's fields the target finder checks: live (u8 +0), its model (+0x34), untargetable (bit 0 of +0xC94)
constexpr uint32_t EnemyLive = 0x000, EnemyModel = 0x034, EnemyPosition = 0x038;
// The artwork: a cut "looks at" an object whose origin is within its field of view and 15 degrees more

float F32(uint32_t a) { return std::bit_cast<float>(rd32(a)); }
void SetF32(uint32_t a, float v) { wr32(a, std::bit_cast<uint32_t>(v)); }
bool Sane(float v) { return std::isfinite(v) && v > -1e6f && v < 1e6f; }
// tan(a + b) from tan a and tan b (0 when the sum is past a right angle)
float TanAdd(float a, float b)
{
    float d = 1.0f - a * b;
    return d > 0.01f ? (a + b) / d : 0.0f;
}
bool InRam(uint32_t a, uint32_t n) { return GuestMemory::Holds(a, n); }

Vec3 ReadVec(uint32_t a) { return {F32(a), F32(a + 4), F32(a + 8)}; }
// A cut's authored eye and target: three s32, not floats
Vec3 ReadIntVec(uint32_t a)
{
    return {static_cast<float>(static_cast<int32_t>(rd32(a))), static_cast<float>(static_cast<int32_t>(rd32(a + 4))),
            static_cast<float>(static_cast<int32_t>(rd32(a + 8)))};
}

}

uint32_t Game::PlayerRecord() const
{
    // The record whose id is the local player's (offline the player's record, the first)
    const uint8_t id = rd8(m_layout.localPlayerId);
    for (uint32_t i = 0; i < 4; i++)
    {
        uint32_t record = m_layout.characters + i * m_layout.characterSize;
        if (rd8(record + m_layout.field.Id) == id)
        {
            return record;
        }
    }
    return m_layout.characters;
}

bool Game::PlayerLive() const
{
    Vec3 p = PlayerPosition();
    return Sane(p.x) && Sane(p.y) && Sane(p.z) && (p.x != 0 || p.y != 0 || p.z != 0);
}

Vec3 Game::PlayerPosition() const { return ReadVec(PlayerRecord() + m_layout.field.Position); }

void Game::SetPlayerPosition(const Vec3& p) const
{
    uint32_t a = PlayerRecord() + m_layout.field.Position;
    SetF32(a, p.x);
    SetF32(a + 4, p.y);
    SetF32(a + 8, p.z);
}

float Game::PlayerYaw() const
{
    uint32_t r = PlayerRecord();
    float fx = F32(r + m_layout.field.ForwardX), fz = F32(r + m_layout.field.ForwardZ);
    float n = std::hypot(fx, fz);
    if (!(n >= 1e-6f) || !Sane(n))
    {
        return 0;
    }
    return std::atan2(fx / n, fz / n) * RadToDeg;
}

float Game::PlayerHeading() const
{
    return static_cast<float>(static_cast<int16_t>(rd16(PlayerRecord() + m_layout.field.Heading))) * (360.0f / 65536.0f);
}

void Game::SetPlayerHeading(float degrees) const
{
    float d = std::fmod(degrees, 360.0f);
    if (d < 0)
    {
        d += 360.0f;
    }
    wr16(PlayerRecord() + m_layout.field.Heading, static_cast<uint16_t>(static_cast<int32_t>(std::floor(d * (65536.0f / 360.0f) + 0.5f))));
}

void Game::SetGunElevation(float degrees) const
{
    int v = std::clamp(static_cast<int>(std::floor(degrees * (65536.0f / 360.0f) + 0.5f)), -GunElevationMax, GunElevationMax);
    wr16(PlayerRecord() + m_layout.field.GunElevation, static_cast<uint16_t>(v));
}

bool Game::PlayerAiming() const { return rd8(PlayerRecord() + m_layout.field.Stance) == StanceAim; }

bool Game::PlayerMoveHeld() const { return (rd32(PlayerRecord() + m_layout.field.Actions + 8) & ActMove) != 0; }

bool Game::PlayerBusy() const { return rd8(PlayerRecord() + m_layout.field.Substate) == 0x40; }

bool Game::AimTarget(Vec3* position) const
{
    uint32_t r = PlayerRecord();
    uint8_t stance = rd8(r + m_layout.field.Stance);
    // Aiming, or hit while aiming, with the aim still held: the game keeps the target it picked
    if ((stance != StanceAim && stance != StanceAimHit) || (rd32(r + m_layout.field.Actions + 8) & ActAim) == 0)
    {
        return false;
    }
    uint32_t t = rd32(r + m_layout.field.AimTarget);
    // An enemy record (never a stray word): inside the finder's table, on a record's start
    if (t < m_layout.enemies || t >= m_layout.characters || (t - m_layout.enemies) % m_layout.enemySize != 0)
    {
        return false;
    }
    if (rd8(t + EnemyLive) == 0 || rd32(t + EnemyModel) == 0 || (rd32(t + m_layout.enemyFlags) & 1) != 0)
    {
        return false;
    }
    *position = ReadVec(t + EnemyPosition);
    return Sane(position->x) && Sane(position->y) && Sane(position->z);
}

void Game::WriteCamera(const Vec3& eye, const Vec3& look) const
{
    SetF32(m_layout.eye, eye.x);
    SetF32(m_layout.eye + 4, eye.y);
    SetF32(m_layout.eye + 8, eye.z);
    SetF32(m_layout.target, look.x);
    SetF32(m_layout.target + 4, look.y);
    SetF32(m_layout.target + 8, look.z);
}

Vec3 Game::CameraEye() const { return ReadVec(m_layout.eye); }

float Game::Fov() const
{
    float v = F32(m_layout.fovDeg);
    return Sane(v) && v > 0 ? v : 60.0f;
}

float Game::Aspect() const
{
    float v = F32(m_layout.aspect);
    return Sane(v) && v > 0 ? v : 4.0f / 3.0f;
}

void Game::SetFov(float degrees) const { SetF32(m_layout.fovDeg, degrees); }

void Game::SetNearFar(float nearValue, float farPlane) const
{
    if (nearValue > 0)
    {
        SetF32(m_layout.nearValue, nearValue);
    }
    if (farPlane > 0)
    {
        SetF32(m_layout.farPlane, farPlane);
    }
}

float Game::NearValue() const { return F32(m_layout.nearValue); }
float Game::FarPlane() const { return F32(m_layout.farPlane); }

void Game::SetAspect(float scale)
{
    if (!m_haveAspect)
    {
        m_aspect = F32(m_layout.aspect);
        m_haveAspect = true;
    }
    SetF32(m_layout.aspect, scale);
}

void Game::RestoreAspect()
{
    if (m_haveAspect)
    {
        SetF32(m_layout.aspect, m_aspect);
        m_haveAspect = false;
    }
}

uint32_t Game::CutCount() const
{
    uint32_t n = rd8(m_layout.cuts + CutCountAt);
    return n > 0 && n <= MaxCuts ? n : 0;
}

uint32_t Game::CutIndex() const { return rd8(m_layout.cuts + CutCurrentAt); }

bool Game::CutEye(uint32_t index, Vec3* eye) const
{
    if (index >= CutCount())
    {
        return false;
    }
    *eye = ReadIntVec(m_layout.cuts + m_layout.cutRecords + index * CutSize + CutEyeAt);
    return true;
}

bool Game::CutPose(Vec3* eye, Vec3* look, float* fov) const
{
    uint32_t i = CutIndex();
    if (i >= CutCount())
    {
        return false;
    }
    uint32_t rec = m_layout.cuts + m_layout.cutRecords + i * CutSize;
    *eye = ReadIntVec(rec + CutEyeAt);
    *look = ReadIntVec(rec + CutTargetAt);
    *fov = F32(rec + CutFovAt);
    return true;
}

void Game::ForceCut(uint32_t index) const
{
    // The index first, then the flag
    wr8(m_layout.cuts + CutForceIndexAt, static_cast<uint8_t>(index));
    wr8(m_layout.cuts + CutForceOnAt, 1);
}

void Game::ReleaseCut() const { wr8(m_layout.cuts + CutForceOnAt, 0); }

void Game::RestoreCutCamera() const
{
    Vec3 eye, look;
    float fov;
    if (CutPose(&eye, &look, &fov))
    {
        WriteCamera(eye, look);
        if (Sane(fov) && fov > 1.0f && fov < 120.0f)
        {
            SetFov(fov);
        }
    }
}

void Game::ShowAllObjects() const
{
    // Nothing to put back: the game writes these flags again at every cut change
    uint32_t n = rd16(m_layout.objectCount);
    if (n == 0 || n > 256)
    {
        return;
    }
    for (uint32_t i = 0; i < n; i++)
    {
        uint8_t f = rd8(m_layout.objectFlags + i);
        if ((f & 1) == 0)
        {
            wr8(m_layout.objectFlags + i, f | 1);
        }
    }
}

void Game::KeepArtwork()
{
    const uint32_t cuts = rd8(m_layout.cuts + CutCountAt), parts = rd16(m_layout.objectCount);
    if (cuts == 0 || cuts > MaxCuts || parts == 0 || parts > 32 * MaskWords)
    {
        return;
    }
    uint32_t drop[MaskWords] = {};
    static_assert(MaskWords == RestroomMirrors::MaskWords);
    if (&m_layout == &File1)
    {
        RestroomMirrors::Drop(drop);
    }
    // The cuts whose masks are shown: the nearest to the eye by their lens or by the point they look at (what they draw lies
    // between and beyond), and the one the game has chosen
    uint32_t shown[MaskWords] = {};
    auto add = [&](uint32_t cut)
    {
        for (uint32_t w = 0; w < MaskWords; w++)
        {
            shown[w] |= rd32(m_layout.cuts + m_layout.cutRecords + cut * CutSize + CutMask + 4 * w);
        }
    };
    if (m_artMatch)
    {
        const Vec3 eye = CameraEye();
        std::pair<float, uint32_t> ranked[MaxCuts];
        for (uint32_t i = 0; i < cuts; i++)
        {
            uint32_t rec = m_layout.cuts + m_layout.cutRecords + i * CutSize;
            Vec3 lens = ReadIntVec(rec + CutEyeAt), look = ReadIntVec(rec + CutTargetAt);
            ranked[i] = {std::min(Length(lens - eye), Length(look - eye)), i};
        }
        std::sort(ranked, ranked + cuts);
        for (uint32_t i = 0; i < std::min(cuts, m_artNearest); i++)
        {
            add(ranked[i].second);
        }
        if (CutIndex() < cuts)
        {
            add(CutIndex());
        }
    }
    else
    {
        for (uint32_t i = 0; i < cuts; i++)
        {
            add(i);
        }
    }
    for (uint32_t i = 0; i < parts; i++)
    {
        const uint32_t bit = 1u << (i & 31), word = i >> 5;
        uint8_t f = rd8(m_layout.objectFlags + i);
        uint8_t g = f;
        if (drop[word] & bit)
        {
            g &= ~1;
        }
        else if (shown[word] & bit)
        {
            g |= 1;
            if (m_artHidden)
            {
                g &= ~0x80;
            }
        }
        if (g != f)
        {
            wr8(m_layout.objectFlags + i, g);
        }
    }
    m_artOn = true;
    if (&m_layout == &File1)
    {
        RestroomMirrors::Frame();
    }
}

void Game::RestoreArtwork()
{
    if (&m_layout == &File1)
    {
        RestroomMirrors::Stop();
    }
    if (m_artOn)
    {
        // The game chooses its camera again at its next frame, as a new one: that sets the parts shown and the lights
        wr8(m_layout.cuts + CutCurrentAt, 0xFF);
        m_artOn = false;
    }
}

void Game::SetNearHideScale(float scale)
{
    // Never above the game's radii: a larger radius only hides more of what's near the camera (characters)
    scale = std::clamp(scale, 0.0f, 1.0f);
    if (!m_haveNearHide)
    {
        for (int i = 0; i < 4; i++)
        {
            m_nearHide[i] = F32(m_layout.nearHide + 4 * i);
        }
        m_haveNearHide = true;
    }
    for (int i = 0; i < 4; i++)
    {
        SetF32(m_layout.nearHide + 4 * i, m_nearHide[i] * scale); // from the game's, never compounded
    }
}

void Game::RestoreNearHide()
{
    if (!m_haveNearHide)
    {
        return;
    }
    for (int i = 0; i < 4; i++)
    {
        SetF32(m_layout.nearHide + 4 * i, m_nearHide[i]);
    }
    m_haveNearHide = false;
}

void Game::SetEntityLight(uint32_t rgb)
{
    // ModernCam's set_entity_light: R, G, B, alpha 0xFF, then the mode byte 2
    uint32_t rgba = ((rgb >> 16) & 0xFF) | (((rgb >> 8) & 0xFF) << 8) | ((rgb & 0xFF) << 16) | 0xFF000000u;
    if (!m_haveLight)
    {
        m_light = rd32(m_layout.entityLight);
        m_haveLight = true;
    }
    if ((rd32(m_layout.entityLight) & 0xFFFFFF) != (rgba & 0xFFFFFF))
    {
        wr32(m_layout.entityLight, rgba); // the colour first, then the mode
        wr8(m_layout.entityLightMode, 2);
    }
}

void Game::RestoreEntityLight()
{
    if (m_haveLight)
    {
        wr32(m_layout.entityLight, m_light);
        wr8(m_layout.entityLightMode, 2);
        m_haveLight = false;
    }
}

bool Game::Cast(Ps2Cpu* c, const Vec3& from, const Vec3& to, uint32_t mask, Vec3* hit) const
{
    // The game's own test of a segment against the room's collision (the decomp's shorten_segment_endpoint_across_grid_lists_...:
    // a0 from, a1 to, a2 the point hit, a3 the normal, t0 the kinds and flags wanted, t1 0, t2 the kind found; 1 when it hits).
    // The arguments live on the stack below the caller's, which the call then builds its own frame under
    const uint32_t sp = c->r[29].uw[0];
    const uint32_t base = (sp - 0x100) & ~15u;
    const uint32_t pFrom = base + 0x10, pTo = base + 0x20, pHit = base + 0x30, pNormal = base + 0x40, pKind = base + 0x50;
    SetF32(pFrom, from.x);
    SetF32(pFrom + 4, from.y);
    SetF32(pFrom + 8, from.z);
    SetF32(pTo, to.x);
    SetF32(pTo + 4, to.y);
    SetF32(pTo + 8, to.z);
    wr32(pKind, 0);
    c->r[29].sd[0] = static_cast<int32_t>(base);
    c->r[4].sd[0] = static_cast<int32_t>(pFrom);
    c->r[5].sd[0] = static_cast<int32_t>(pTo);
    c->r[6].sd[0] = static_cast<int32_t>(pHit);
    c->r[7].sd[0] = static_cast<int32_t>(pNormal);
    c->r[8].sd[0] = static_cast<int32_t>(mask);
    c->r[9].sd[0] = 0;
    c->r[10].sd[0] = static_cast<int32_t>(pKind);
    ps2_call(c, m_layout.castFunction);
    const bool hits = c->r[2].sd[0] != 0;
    c->r[29].sd[0] = static_cast<int32_t>(sp);
    if (hits)
    {
        *hit = ReadVec(pHit);
    }
    return hits;
}
}
