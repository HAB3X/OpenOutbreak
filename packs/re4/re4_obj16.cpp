// Resident Evil 4's cObj16 heads (re4_obj16.h)
#include "re4_obj16.h"

#include <algorithm>
#include <cmath>

namespace re4
{
namespace
{
// obj16_atk_info: the bites' sphere and power (kinds 0, 1), the spit window's (2), the decapitation's (3)
constexpr float AttackRadius[4] = {500.0f, 500.0f, 500.0f, 800.0f};
constexpr int AttackPower[4] = {0x320, 0x320, 0x1F4, 0x270F};
// em3c.snd's sounds of em3c's heads (types 0xB, 0xD): the waiting voice, the bites' (start, end, frame 45), the decapitation's
// (start, bite, frames 10 and 42), a bite landing
constexpr int SoundWait = 0x21, SoundBite = 0x1E, SoundBiteEnd = 0x1F, SoundBite45 = 0x20, SoundCriticalStart = 0x28,
              SoundCriticalBite = 0x29, SoundCritical10 = 0x2B, SoundCritical42 = 0x2A, SoundHit = 0x12;

// RotMatrix: Rz * Ry * Rx of the turn, at `place`, scaled by `scale`
Mat4 Placed(const Vec3& turn, const Vec3& place, float scale)
{
    float sx = std::sin(turn[0]), sy = std::sin(turn[1]), sz = std::sin(turn[2]);
    float cx = std::cos(turn[0]), cy = std::cos(turn[1]), cz = std::cos(turn[2]);
    Mat4 m{{{cz * cy, cz * sx * sy - sz * cx, cz * cx * sy + sz * sx, place[0]},
            {sz * cy, sz * sx * sy + cz * cx, sz * cx * sy - cz * sx, place[1]},
            {-sy, cy * sx, cy * cx, place[2]},
            {0.0f, 0.0f, 0.0f, 1.0f}}};
    for (int r = 0; r < 3; r++)
    {
        for (int c = 0; c < 3; c++)
        {
            m[r][c] *= scale;
        }
    }
    return m;
}

// Bone `bone` of a posed skeleton turned `angle` about its own y (a part's inv_offset y with motParts 0x40000000), what hangs on
// it with it
void TurnedAboutY(std::vector<Mat4>& world, const std::vector<Bone>& bones, size_t bone, float angle)
{
    if (bone >= world.size())
    {
        return;
    }
    const Mat4 b = world[bone];
    Mat4 inverse = IdentityMat();     // b's frame undone (its axes orthonormal times a scale: transposed over its squared length)
    for (int r = 0; r < 3; r++)
    {
        float l2 = b[0][r] * b[0][r] + b[1][r] * b[1][r] + b[2][r] * b[2][r];
        for (int c = 0; c < 3; c++)
        {
            inverse[r][c] = l2 > 0.0f ? b[c][r] / l2 : 0.0f;
        }
    }
    for (int r = 0; r < 3; r++)
    {
        inverse[r][3] = -(inverse[r][0] * b[0][3] + inverse[r][1] * b[1][3] + inverse[r][2] * b[2][3]);
    }
    Mat4 turn = IdentityMat();
    turn[0][0] = std::cos(angle);
    turn[0][2] = std::sin(angle);
    turn[2][0] = -std::sin(angle);
    turn[2][2] = std::cos(angle);
    const Mat4 by = Product(Product(b, turn), inverse);
    std::vector<bool> under(world.size(), false);
    under[bone] = true;
    for (size_t i = bone + 1; i < world.size() && i < bones.size(); i++)
    {
        under[i] = bones[i].parent >= 0 && under[static_cast<size_t>(bones[i].parent)];
    }
    for (size_t i = bone; i < world.size(); i++)
    {
        if (under[i])
        {
            world[i] = Product(by, world[i]);
        }
    }
}
}  // namespace

HeadParasite::HeadParasite(int type, int entry, int part, const Vec3& place, const Vec3& turn)
    : m_type(type), m_entry(entry), m_part(part), m_place(place), m_turn(turn)
{
}

void HeadParasite::SetMotion(World& world, int number, int blend, std::uint32_t flags, int frame)
{
    const Motion* motion = number ? world.MotionOf(number) : nullptr;
    m_motion.Set(motion, nullptr, blend, flags, frame);
    m_hasMotion = motion != nullptr;
}

std::uint16_t HeadParasite::MoveMotion()
{
    if (!m_hasMotion)
    {
        return 0;
    }
    Vec3 travel;
    float turn;
    std::uint16_t state = m_motion.Move(travel, turn);
    return state & (Ended | EndedBack | Looped | LoopedBack);
}

void HeadParasite::Sound(World& world, int number, const Vec3& at)
{
    Vec3 place = at;
    world.Sound(8, number, &place);
}

void HeadParasite::SetMotions(const std::array<int, 11>& motions, bool knocksDown)
{
    // setMotData: the idle (a decapitating head's wait 2) from frame 0, into the idle cycle
    m_motions = motions;
    m_knocksDown = knocksDown;
    m_group = 1;
    m_routine = 1;
    m_step = 1;
    m_sub = 0;
    m_pendingStart = true;
}

void HeadParasite::SetLoop(World& world, int motion, int frame)
{
    // MotSetObj16: a 10-frame blend, its attr 4 (a loop) from `frame`
    SetMotion(world, motion, 10, Loop, frame);
}

void HeadParasite::SetAttack(int mode)
{
    m_group = 1;
    m_routine = 2;
    m_attackHit = false;
    m_step = 0;
    m_sub = mode;
}

void HeadParasite::SetCritical()
{
    m_group = 1;
    m_routine = 3;
    m_attackHit = false;
    m_step = 0;
    m_sub = 0;
}

void HeadParasite::SetDamage()
{
    m_group = 1;
    m_routine = 4;
    m_step = 0;
    m_sub = 0;
}

void HeadParasite::ClearLostWait()
{
    m_lostWait = 0;
    m_lostRuns = true;
}

void HeadParasite::Step(World& world, const Mat4& parent, const Enemy& owner, const Vec3& ownerPlace)
{
    if (m_gone)
    {
        return;
    }
    if (m_pendingStart)
    {
        m_pendingStart = false;
        SetMotion(world, m_type == 0xD ? m_motions[2] : m_motions[0], 0, Loop);
    }
    if (m_hitWait)
    {
        m_hitWait--;
    }
    // cObj16::move: its lost wait counts down once set; alive while its enemy lives or the wait runs: growing to its scale, else
    // shrinking and fading out for good
    if (m_lostRuns && m_lostWait)
    {
        m_lostWait--;
    }
    if (!m_lostRuns && owner.hp > 0)
    {
        m_lostWait = 90;
    }
    const bool alive = m_lostWait != 0 || (!m_lostRuns && owner.hp > 0);
    if (!alive)
    {
        m_scale *= 0.9f;
        m_fade *= 0.85f;
        if (m_fade <= 0.01f)
        {
            m_fade = 0.0f;
            m_gone = true;
            return;
        }
    }
    else
    {
        m_scale = m_scale * 0.9f + m_scaleTo * 0.1f;
    }
    if (m_appear)
    {
        m_appear--;
    }
    m_attackEnable = false;
    switch (m_routine)
    {
    case 0:
        MoveMotion();
        Pose(world, parent, owner, ownerPlace);
        break;
    case 1: CoreMove(world, ownerPlace); Pose(world, parent, owner, ownerPlace); break;
    case 2: Attack(world, ownerPlace); Pose(world, parent, owner, ownerPlace); break;
    case 3: Critical(world, ownerPlace); Pose(world, parent, owner, ownerPlace); break;
    default: Damage(world, ownerPlace); Pose(world, parent, owner, ownerPlace); break;
    }
    // its windows' hit checks on the parts as posed this frame (obj16AtkCk after obj16MatCalc)
    if (m_checkKind >= 0 && owner.hp > 0)
    {
        for (int part : m_checkParts)
        {
            if (part >= 0 && AttackCheck(world, m_checkKind, part, owner, ownerPlace) && m_checkKind == 3)
            {
                break;
            }
        }
    }
    m_checkKind = -1;
}

void HeadParasite::CoreMove(World& world, const Vec3& ownerPlace)
{
    // obj16_R1_CoreMove: the idle or wait motion a while; a spitting head (0xB) opens up when he's near (or one time in four),
    // then waits open (its bite window on parts 0x10-0x15, its voice now and then), closing again far off; a decapitating one
    // (0xD) idles on
    m_attackEnable = true;
    m_attackHit = false;
    bool open = false;
    switch (m_step)
    {
    case 0:
        if (m_waitMode)
            SetMotion(world, m_motions[2], 3, Loop, static_cast<int>(Rnd(world.Random()) % 15));
        else
            SetMotion(world, (Rnd(world.Random()) & 1) ? m_motions[0] : m_motions[1], 3, Loop);
        m_timer = static_cast<int>(Rnd(world.Random()) % 5) + 15;
        m_step++;
        [[fallthrough]];
    case 1:
        if (MoveMotion())
        {
            if (m_type == 0xD)
            {
                m_step = 0;
                break;
            }
            if (m_type == 0xB)
            {
                const Vec3 player = world.PlayerPlace();
                Vec3 d = Minus(m_partsWorld[0], player);
                float dist = Length2(d);
                if (m_waitMode)
                {
                    if ((Rnd(world.Random()) & 3) == 0 && dist > 49000000.0f)
                    {
                        m_step = 2;
                        break;
                    }
                }
                else if ((Rnd(world.Random()) & 3) == 0 || dist < 25000000.0f)
                {
                    m_step = 4;
                    break;
                }
            }
            else if ((Rnd(world.Random()) & 3) == 0)
            {
                m_step = 0;
                break;
            }
        }
        if (m_type == 0xB && m_waitMode)
        {
            open = true;
            if (m_timer)
                m_timer--;
            else
            {
                m_timer = static_cast<int>(Rnd(world.Random()) % 5) + 15;
                Sound(world, SoundWait, ownerPlace);
            }
        }
        break;
    case 2:
        SetMotion(world, m_motions[10], 3, 0);
        m_timer = 36;
        m_step++;
        [[fallthrough]];
    case 3:
        if (m_timer && --m_timer == 0)
            m_waitMode = false;
        if (MoveMotion())
        {
            m_waitMode = false;
            m_step = 0;
        }
        break;
    case 4:
        SetMotion(world, m_motions[9], 3, 0);
        m_timer = 20;
        m_step++;
        [[fallthrough]];
    case 5:
        if (m_timer && --m_timer == 0)
            m_waitMode = true;
        if (MoveMotion())
            m_step = 0;
        break;
    }
    if (open)
    {
        m_checkKind = 2;
        m_checkParts = {0x10, 0x11, 0x12, 0x13, 0x14, 0x15};
    }
}

void HeadParasite::Attack(World& world, const Vec3& ownerPlace)
{
    // obj16_R1_Atk: open up first unless waiting open, then one of its two bites (r_no_3 the second), its sounds, its hit window
    // (after 34 or 28 frames, 8 or 6 frames on parts 0x10-0x15), back to the idle cycle at its end
    if (m_step == 0 && m_waitMode)
        m_step = 2;
    m_attackHit = false;
    bool bite = false;
    switch (m_step)
    {
    case 0:
        SetMotion(world, m_motions[9], 10, 0);
        m_step++;
        [[fallthrough]];
    case 1:
        if (MoveMotion())
        {
            m_waitMode = true;
            m_step++;
        }
        break;
    case 2:
        if ((Rnd(world.Random()) & 1) || m_sub)
        {
            SetMotion(world, m_motions[3], 10, 0);
            m_timer = 34;
            m_timer2 = 8;
            m_sub = 0;
        }
        else
        {
            SetMotion(world, m_motions[4], 3, 0);
            m_timer = 28;
            m_timer2 = 6;
            m_sub = 1;
        }
        if (m_type == 0xB)
            Sound(world, SoundBite, ownerPlace);
        m_step++;
        [[fallthrough]];
    case 3:
        if (MoveMotion())
        {
            m_routine = 1;
            m_step = 0;
            m_sub = 0;
            break;
        }
        if (m_timer)
        {
            if (--m_timer == 0 && m_type == 0xB)
                Sound(world, SoundBiteEnd, ownerPlace);
        }
        else if (m_timer2)
        {
            m_timer2--;
            bite = true;
        }
        if (m_motion.sequenceFrame > 44.7f && m_motion.sequenceFrame < 45.3f && m_type == 0xB)
            Sound(world, SoundBite45, ownerPlace);
        break;
    }
    if (bite)
    {
        m_checkKind = m_sub ? 1 : 0;
        m_checkParts = {0x10, 0x11, 0x12, 0x13, 0x14, 0x15};
    }
}

void HeadParasite::Critical(World& world, const Vec3& ownerPlace)
{
    // obj16_R1_Critical: the wind-up, then the bite by where his head is from its own (over it by 500: the high one; within 1.2 m,
    // 1.8 m or farther: the near, the middle or the far one), its hit on part 9 14 frames on, back to the idle cycle at its end
    m_attackHit = false;
    bool bite = false;
    switch (m_step)
    {
    case 0:
        SetMotion(world, m_motions[9], 3, 0);
        if (m_type == 0xD)
            Sound(world, SoundCriticalStart, ownerPlace);
        m_timer = 0;
        m_step++;
        [[fallthrough]];
    case 1:
        if (MoveMotion())
            m_step++;
        break;
    case 2:
    {
        const Vec3 head = m_partsWorld[0];
        Vec3 target = world.PlayerPlace();
        target[1] += 1600.0f;    // (pPL's part 3: his head)
        int number;
        if (head[1] - target[1] > 500.0f)
            number = m_motions[6];
        else
        {
            float dx = head[0] - target[0], dz = head[2] - target[2], d2 = dx * dx + dz * dz;
            number = d2 < 1440000.0f ? m_motions[3] : d2 < 3240000.0f ? m_motions[4] : m_motions[5];
        }
        SetMotion(world, number, 0, 0);
        m_timer = 14;
        if (m_type == 0xD)
            Sound(world, SoundCriticalBite, ownerPlace);
        m_step++;
        [[fallthrough]];
    }
    case 3:
        if (MoveMotion())
        {
            m_routine = 1;
            m_step = 0;
            m_sub = 0;
            break;
        }
        if (m_timer && --m_timer == 0)
            bite = true;
        if (m_motion.sequenceFrame > 9.7f && m_motion.sequenceFrame < 10.3f && m_type == 0xD)
            Sound(world, SoundCritical10, ownerPlace);
        if (m_motion.sequenceFrame > 41.7f && m_motion.sequenceFrame < 42.3f && m_type == 0xD)
            Sound(world, SoundCritical42, ownerPlace);
        break;
    }
    if (bite)
    {
        m_checkKind = 3;
        m_checkParts = {9, -1, -1, -1, -1, -1};
    }
}

void HeadParasite::Damage(World& world, const Vec3& ownerPlace)
{
    // obj16_R1_Damage: its hit motion (a decapitating head shrunk to 0.3 for 30 frames), then back to the idle cycle
    (void)ownerPlace;
    switch (m_step)
    {
    case 0:
        SetMotion(world, m_waitMode ? m_motions[8] : m_motions[7], 0, 0);
        if (m_type == 0xD)
            m_scaleTo = 0.3f;
        m_timer = 30;
        m_timer2 = 0;
        m_step++;
        [[fallthrough]];
    case 1:
        if (m_type == 0xD && m_timer && --m_timer == 0)
            m_scaleTo = 1.0f;
        if (MoveMotion())
        {
            m_routine = 1;
            m_step = 0;
            m_sub = 0;
        }
        break;
    }
}

void HeadParasite::Pose(World& world, const Mat4& parent, const Enemy& owner, const Vec3& ownerPlace)
{
    // obj16MatCalc: its place, turn and scale in its parent part's frame; its pose by its motion; obj16NeckMove: its neck (parts
    // 1, 2) turned half its Neck_dir about their own up, Neck_dir eased (0.1 a frame) toward him 1.6 m up from its enemy's facing
    const std::vector<Bone>* bones = world.ObjectBones(m_entry);
    if (bones == nullptr || bones->empty())
    {
        m_room.clear();
        return;
    }
    const Mat4 frame = Product(parent, Placed(m_turn, m_place, m_scale));
    std::vector<Mat4> pose;
    if (m_hasMotion)
        m_motion.Pose(*bones, {}, pose);
    if (pose.size() != bones->size())
    {
        pose.assign(bones->size(), IdentityMat());
        for (size_t i = 0; i < bones->size(); i++)
        {
            const Bone& b = (*bones)[i];
            for (int r = 0; r < 3; r++)
                pose[i][r][3] = b.rest[r] + (b.parent >= 0 ? pose[static_cast<size_t>(b.parent)][r][3] : 0.0f);
        }
    }
    if (m_type == 0xB || m_type == 0xD)
    {
        Vec3 target = Plus(world.PlayerPlace(), {0.0f, 1600.0f, 0.0f});
        m_neck = m_neck * 0.9f + Clamp(Limit(std::atan2(target[0] - ownerPlace[0], target[2] - ownerPlace[2]) - owner.facing), HalfPi) * 0.1f;
        TurnedAboutY(pose, *bones, 1, m_neck * 0.5f);
        TurnedAboutY(pose, *bones, 2, m_neck * 0.5f);
    }
    m_room.resize(pose.size());
    for (size_t i = 0; i < pose.size(); i++)
    {
        m_room[i] = Product(frame, pose[i]);
        if (i < 32)
            m_partsWorld[i] = {m_room[i][0][3], m_room[i][1][3], m_room[i][2][3]};
    }
}

bool HeadParasite::AttackCheck(World& world, int kind, int part, const Enemy& owner, const Vec3& ownerPlace)
{
    // obj16AtkCk: its enemy alive, he alive and not hurt, a spit window not within 90 frames of its last hit, the part no more than
    // 2.5 m over its enemy (a decapitation's 500 mm lower); the part's sphere on him: the knock-down (or, without one, its blood
    // only) and its power off his life, a decapitation his head off
    if (owner.hp <= 0 || world.PlayerLife() <= 0 || world.PlayerHurtNow() || (kind == 2 && m_hitWait) || part >= 32)
        return false;
    const Vec3 at = m_partsWorld[part];
    if (at[1] - (kind == 3 ? 500.0f : 0.0f) > ownerPlace[1] + 2500.0f)
        return false;
    if (!PlayerInSweep(at, at, AttackRadius[kind], world.PlayerPlace()))
        return false;
    LifeDown(world, AttackPower[kind], false);
    m_attackHit = true;
    switch (kind)
    {
    case 3:
        // obj16PlHeadLost: his life gone, his head off
        world.SetPlayerLife(0);
        world.HoldPlayer(World::HeldMotion::SawDeath);
        world.PlayerHeadLost();
        break;
    case 2:
        m_hitWait = 90;
        Sound(world, SoundHit, ownerPlace);
        break;
    default:
        Sound(world, SoundHit, ownerPlace);
        if (kind == 0 && m_knocksDown && world.PlayerLife() > 0)
        {
            // plemDmMStar: knocked down, turned to face the enemy (or away when it's behind him)
            world.HoldPlayer(World::HeldMotion::ArmaduraKnocked);
            world.ReleasePlayer();
        }
        break;
    }
    return true;
}
}  // namespace re4
