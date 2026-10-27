// Resident Evil 4's Ganado (re4_ganado.h). The routine numbers (r_no_1), motion numbers (the decomp's, in em10's archive) and
// constants are em10.cpp's; distances there are squared millimetres
#include "re4_ganado.h"

#include "re4_math.h"

#include <cmath>

namespace re4
{
namespace
{

// em10's damage routines (r_no_1 with r_no_0 2: Em10_R1_dmg_tbl) and death routines (r_no_0 3: Em10_R1_die_tbl)
enum DamageRoutine
{
    DSmall = 0,
    DHead = 1,
    DBlow = 4,
    DKneeDown = 8,
    DDown = 0xA,
    DFire = 0xB,
    DFlash = 0xD,
};
enum DieRoutine
{
    XCramp = 0,
    XDown = 1,
    XNormal = 2,
};

// em10's routines (r_no_1)
enum Routine
{
    RWait = 0x00,
    RFind = 0x0D,
    RWalk = 0x10,
    RTurn180 = 0x15,
    RDash = 0x11,
    RDashCatch = 0x39,
    RDownWakeWait = 0x1E,
    RDownWake = 0x1F,
    RCatch = 0x33,
    RNeckHang = 0x34,
    RBackhold = 0x37,
    RStay = 0x1B,
    RSawStart = 0x0E,
    RSawAttack = 0x2F,
    RSawHit = 0x30,
    RSawCriticalAttack = 0x31,
    RSawCriticalHit = 0x32,
    RBombIgnition = 0x0F,
    RThrowAxe = 0x24,
    RThrowBomb = 0x25,
    RParasiteAttack = 0x20,
    RAxeAttack = 0x26,
    RTorchFrame = 0x28,
    RSukiAttack = 0x29,
    RClimbOver = 0x3C,
    RDoorAttack = 0x3D,
    RJumpDown = 0x43,
};
// em10's Wep_type of each village weapon (em10WeaponInit, em10MakeWeapon)
constexpr int Pitchfork = 1, Hatchet = 2, Sickle = 3, Chainsaw = 4, Bucket = 5, Torch = 7, Dynamite = 9;
// em->flag 0x10000, a dynamite Ganado that throws (em10ThrowBombCk asks it): the Studio's dynamite villager is one
constexpr bool DynamiteThrower = true;
constexpr int FuseLit = 9999;      // Fire_timer once lit: it burns down only once the throw starts (under 1000)
constexpr std::uint32_t SawRunning = 0x80000000u;   // Be_flg: the chainsaw started



// Every RE4 door's half width (emdoor.cpp's SetDoor: Width 650 for all of them); its base_mat stands at the leaf's middle, that
// far along the closed door's -x from its hinge
constexpr float DoorHalfWidth = 650.0f;
Vec3 DoorMiddle(const GanadoDoor& door) { return Plus(door.hinge, Turned({-DoorHalfWidth, 0.0f, 0.0f}, door.facing)); }

// A window's field (emwindow.cpp's cEmWindow::init: SceAtCreateFieldAt's quad round it) and where em10WindowCk2 looks
constexpr float WindowFieldX = 500.0f, WindowFieldZ = 1000.0f;
constexpr float WindowLookUp = 400.0f, WindowLookAhead = 1000.0f;
// em10's checks come round every 15 of HoseiCnt's values: the door's at 9, the window's at 10
constexpr int ChecksEvery = 15, DoorCheckAt = 9, WindowCheckAt = 10;
constexpr int MostDoors = 32, MostWindows = 32;
}  // namespace

bool DoorAhead(const Vec3& place, float facing, const GanadoDoor& door)
{
    if (Length2(Minus(place, door.hinge)) > 6250000.0f)
        return false;
    float ang = std::fabs(Muku2(door.facing, facing, Pi));
    if (ang > 0.7853982f && ang < 2.3561945f)
        return false;
    Vec3 v = Turned(Minus(place, DoorMiddle(door)), -door.facing);    // base_im
    if (ang < HalfPi ? (v[2] > 0.0f || v[2] < -800.0f) : (v[2] < 0.0f || v[2] > 800.0f))
        return false;
    return v[0] <= DoorHalfWidth && v[0] >= -DoorHalfWidth && v[1] <= 500.0f && v[1] >= -500.0f;
}

bool DoorStillBefore(const Vec3& place, float facing, const GanadoDoor& door)
{
    if (!door.closed || Length2(Minus(place, door.hinge)) > 4000000.0f)
        return false;
    Vec3 near = Plus(door.hinge, Turned({-DoorHalfWidth * 0.5f, 0.0f, 0.0f}, door.facing));
    if (std::fabs(Limit(std::atan2(near[0] - place[0], near[2] - place[2]) - facing)) > 0.7853982f)
        return false;
    Vec3 v = Turned(Minus(place, near), -door.facing);
    float across = DoorHalfWidth * 0.5f + 300.0f;
    return v[0] <= across && v[0] >= -across && v[1] <= 500.0f && v[1] >= -500.0f && v[2] <= 800.0f && v[2] >= -800.0f;
}

bool DoorInBlow(const Vec3& place, float facing, const GanadoDoor& door)
{
    if (Length2(Minus(place, door.hinge)) > 4000000.0f)
        return false;
    Vec3 middle = DoorMiddle(door);
    for (float along : {0.0f, DoorHalfWidth * 0.5f, -DoorHalfWidth * 0.5f})
    {
        Vec3 v = Turned(Minus(Plus(middle, Turned({along, 0.0f, 0.0f}, door.facing)), place), -facing);
        if (v[0] < 500.0f && v[0] > -500.0f && v[1] < 500.0f && v[1] > -500.0f && v[2] < 1500.0f && v[2] > 0.0f)
            return true;
    }
    return false;
}

bool WindowAhead(const Vec3& place, float facing, const GanadoWindow& window, float& across)
{
    Vec3 from = Turned(Minus(place, window.middle), -window.facing);
    Vec3 ahead = Plus(place, Turned({0.0f, WindowLookUp, WindowLookAhead}, facing));
    Vec3 to = Turned(Minus(ahead, window.middle), -window.facing);
    // the field holds the point ahead (its height isn't checked: the Studio's field stands from the floor up), and the two are
    // on either side of the window (Front_check's half turn)
    if (to[0] > WindowFieldX || to[0] < -WindowFieldX || to[2] > WindowFieldZ || to[2] < -WindowFieldZ)
        return false;
    bool fromFront = from[2] >= 0.0f, toFront = to[2] >= 0.0f;
    if (fromFront == toFront)
        return false;
    // ChkWindow's normal points back at the side it came from: the way through is against it (atan2(-dir.x, -dir.z))
    across = toFront ? window.facing : Limit(window.facing + Pi);
    return true;
}





void Ganado::Look(World& world)
{
    Vec3 player = world.PlayerPlace();
    float dx = player[0] - place[0], dz = player[2] - place[2];
    m_toPlayer2 = dx * dx + dz * dz;
    m_goDir = Muku(player, facing, Pi);
    m_goAngle = m_playerAngle = std::fabs(m_goDir);
    if (m_attackWait > 0)
        m_attackWait--;
}

void Ganado::SetAttackWait(World& world)
{
    // em10SetAtkWait: 30 frames before it attacks again (45 at rank 3 and under, 75 at 1)
    int level = world.GameLevel();
    m_attackWait = level <= 1 ? 75 : level <= 3 ? 45 : 30;
}

void Ganado::Blocked()
{
    // cEm10::move: counted up while the game's collision held it back to less than half of its move, else down (from at most
    // 60); the door and window checks come round on its values, so they're made where it's stuck
    float wanted = std::hypot(m_travelLast[0], m_travelLast[2]);
    float moved = std::hypot(place[0] - m_placeLast[0], place[2] - m_placeLast[2]);
    if (moved < wanted * 0.5f)
        m_blocked++;
    else
    {
        if (m_blocked > 60)
            m_blocked = 60;
        if (m_blocked)
            m_blocked--;
    }
}

void Ganado::Step(World& world, Vec3& travel)
{
    if (m_burn)
    {
        // plemDmFrame, the player's routine on fire, run here: 10 of his life a frame for its 50 frames (em10GetPower 1 for the
        // village Ganado)
        world.HurtPlayer(10);
        m_burn--;
    }
    m_frames++;
    if (!m_started)
    {
        // em10's init: a while before it may run (150 to 599 frames) or try the running grab (up to 149)
        m_started = true;
        m_dashWait = static_cast<int>(Rnd(world.Random()) % 450) + 150;
        m_jumpCatchWait = static_cast<int>(Rnd(world.Random()) % 150);
    }
    // cEm10::move: the waits counted down (Dash_wait faster at the higher ranks), the dash's flag (Be_flg 0x40) cleared each
    // frame (the dash sets it again)
    int level = world.GameLevel();
    for (int k = 0, n = level > 9 ? 3 : level > 6 ? 2 : 1; k < n && m_dashWait; k++)
        m_dashWait--;
    if (m_jumpCatchWait)
        m_jumpCatchWait--;
    m_flags &= ~0x40u;
    if (m_fireWait)
        m_fireWait--;
    if (m_poisonWait)
        m_poisonWait--;
    if (m_parasiteWait && --m_parasiteWait == 0)
        GrowParasite(world);
    FuseBurns(world);
    Blocked();
    m_placeLast = place;
    m_travel = {};
    Look(world);
    // em10_R0_Move: the routine's branch check, then its move (a check that changes the routine runs the new one's move)
    if (routine == RDashCatch && hp > 0 && (motion.keyOld.free & 2) && CatchCheck(world))
    {
        // br_DashCatch: the running grab's catch frame: from behind when he faces away with others near (or it holds the
        // dynamite), else the strangle
        if (std::fabs(Muku2(facing, world.PlayerFacing(), Pi)) < HalfPi &&
            (world.OtherGanadoNear(*this, 3000.0f) || weapon.type == Dynamite))
            Set(RBackhold);
        else
            Set(RNeckHang);
    }
    if (routine == RCatch && hp > 0 && (motion.keyOld.free & 2))
    {
        // br_Catch: on the catch frame, a hold if the player is caught: from behind when he faces away with others near,
        // else the strangle
        if (CatchCheck(world))
        {
            // (the dynamite Ganado always from behind: with its fuse lit RE4's Bombhold, not yet: the hold from behind)
            if (std::fabs(Muku2(facing, world.PlayerFacing(), Pi)) < HalfPi &&
                (world.OtherGanadoNear(*this, 3000.0f) || weapon.type == Dynamite))
                Set(RBackhold);
            else
                Set(RNeckHang);
        }
    }
    if (group == 2)
    {
        Damage(world);
        travel = m_travelLast = m_travel;
        return;
    }
    if (group == 3)
    {
        Die(world);
        travel = m_travelLast = m_travel;
        return;
    }
    if ((routine == RSawAttack || routine == RSawCriticalAttack) && hp > 0 && (motion.keyOld.free & 1) && weapon.type &&
        SawHitCheck(world))
    {
        // br_C_SawAtk / br_C_SawCriAtk: the saw caught him; the overhead critical takes his head unless he's above or below it
        if (routine == RSawCriticalAttack && std::fabs(world.PlayerPlace()[1] - place[1]) <= 50.0f)
            Set(RSawCriticalHit);
        else
            Set(RSawHit);
    }
    if (routine == RWalk && hp > 0)
    {
        // br_Walk's obstacles on the way: a door, then a window (not yet: goto orders, racks, ladders, ledges, low walls)
        if (!DoorOpenCheck(world, false))
            WindowCheck(world);
    }
    switch (routine)
    {
    case RWait:
        Wait(world);
        break;
    case RDoorAttack:
        DoorAttack(world);
        break;
    case RClimbOver:
        ClimbOver(world);
        break;
    case RJumpDown:
        JumpDown(world);
        break;
    case RStay:
        Stay(world);
        break;
    case RAxeAttack:
        AxeAttack(world);
        break;
    case RSukiAttack:
        SukiAttack(world);
        break;
    case RTorchFrame:
        TorchFrame(world);
        break;
    case RThrowAxe:
        ThrowAxe(world);
        break;
    case RThrowBomb:
        ThrowBomb(world);
        break;
    case RBombIgnition:
        BombIgnition(world);
        break;
    case RParasiteAttack:
        ParasiteAttack(world);
        break;
    case RDash:
        Dash(world);
        break;
    case RDashCatch:
        DashCatch(world);
        break;
    case RSawStart:
        SawStart(world);
        break;
    case RSawAttack:
        SawAttack(world, false);
        break;
    case RSawCriticalAttack:
        SawAttack(world, true);
        break;
    case RSawHit:
        SawHit(world);
        break;
    case RSawCriticalHit:
        SawCriticalHit(world);
        break;
    case RFind:
        Find(world);
        break;
    case RWalk:
        Walk(world);
        break;
    case RTurn180:
        Turn180(world);
        break;
    case RCatch:
        Catch(world);
        break;
    case RNeckHang:
        NeckHang(world);
        break;
    case RBackhold:
        Backhold(world);
        break;
    case RDownWakeWait:
        DownWakeWait(world);
        break;
    case RDownWake:
        DownWake(world);
        break;
    default:
        Set(RWait);
        break;
    }
    travel = m_travelLast = m_travel;
}

bool Ganado::FindCheck(World& world, int a)
{
    // em10FindCk: 15 m within 60 degrees of its facing, or 3.5 m anywhere; not 2 m above or below when walking (a != 0).
    // Not yet: the player's gunfire and footsteps heard, the alarm bell
    if (m_flags & 0x100)
        return false;
    bool find = false;
    if (m_flags & 1)
    {
        if (m_toPlayer2 < 225000000.0f && m_playerAngle < 1.0471976f)
            find = true;
        if (m_toPlayer2 < 12250000.0f)
            find = true;
        if (a != 0 && std::fabs(place[1] - world.PlayerPlace()[1]) > 2000.0f)
            find = false;
    }
    if (find)
        SetFind(world);
    return find;
}

void Ganado::SetFind(World& world)
{
    // em10SetRtnFind: the first to find him looks (Find), or walks straight at him when near or in his sight; one behind him
    // turns round first
    m_flags |= 0x100;
    if (weapon.type == Chainsaw && !(m_flags & SawRunning))
    {
        Set(RSawStart);      // em10IgnitionCk: the saw started first
        return;
    }
    if (world.OtherGanadoFinding(*this))
    {
        WalkSet(world);
        return;
    }
    if (m_playerAngle < HalfPi)
    {
        Vec3 player = world.PlayerPlace();
        float seen = std::fabs(Limit(std::atan2(place[0] - player[0], place[2] - player[2]) - world.PlayerFacing()));
        if (m_toPlayer2 < 9000000.0f || (m_toPlayer2 < 49000000.0f && seen < 0.7853982f))
            WalkSet(world);
        else
            Set(RFind);
    }
    else
        Set(RTurn180, 0, 1);
}

void Ganado::WalkSet(World& world)
{
    // em10WalkRtnSet, for the village Ganado: the chainsaw started or the dynamite lit, turn round when the player is behind,
    // the dash, else walk. Not yet: back off, stay
    if (weapon.type == Chainsaw && (m_flags & 0x100) && !(m_flags & SawRunning))
    {
        Set(RSawStart);      // em10IgnitionCk
        return;
    }
    if (IgnitionCheck(world))
        return;
    if (world.PlayerLife() <= 0)
    {
        Set(RStay);
        return;
    }
    if (m_goAngle > 2.7488937f)
    {
        Set(RTurn180);
        return;
    }
    if (DashCheck(world))
        return;
    Set(RWalk);
}

bool Ganado::AttackCheck(World& world)
{
    // em10AtkRtnCk: a shared attack wait running stops them all; then each attack's own check in em10's order. Not yet: the
    // back step (em10BackCk), Esc_timer, the parasite's, the shield's, the claws', the bowgun's, rocket's and gatling's, Ashley's
    // grab
    if (world.GroupWaitLeft(World::GroupWait::Attack))
        return false;
    if (ParasiteAttackCheck(world))
        return true;
    if (world.ParasiteOf(m_parasite))
        return false;      // (with its Plaga out it attacks with nothing else)
    return AxeAttackCheck(world) || SukiAttackCheck(world) || ThrowAxeCheck(world) || ThrowBombCheck(world) || SawAttackCheck(world) ||
           CatchStartCheck(world);
}

bool Ganado::PlayerRunsAt(World& world)
{
    // em10PlRunCk: the player running (at rank 4 and over) in front of it within 45 degrees, it within 1500 mm to either side of
    // his line
    if (!world.PlayerRunning() || world.GameLevel() <= 3 || m_playerAngle > 0.7853982f)
        return false;
    Vec3 v = Turned(Minus(place, world.PlayerPlace()), -world.PlayerFacing());
    return v[0] <= 1500.0f && v[0] >= -1500.0f;
}

void Ganado::AttackLocks(World& world)
{
    // the checks' Ctrl12Set: at rank 3 and under 60 frames before any of them attacks, else (RE4's village and castle, rank 9 and
    // under) 30; and 120 before any throws
    int level = world.GameLevel();
    if (level <= 3)
        world.SetGroupWait(World::GroupWait::Attack, 60);
    else if (level <= 9)
        world.SetGroupWait(World::GroupWait::Attack, 30);
    world.SetGroupWait(World::GroupWait::Throw, 120);
}

bool Ganado::AxeAttackCheck(World& world)
{
    // em10AxeAtkCk: a hatchet, sickle, bucket or torch in hand, no wait, the player in front within 45 degrees, within 1500 mm of
    // its height, within 1.7 m (the torch 2.5 m; 4 m when he runs at it) and nothing between; the torch's flame (TorchFrame),
    // else the swing (AxeAtk)
    if (weapon.type != Hatchet && weapon.type != Sickle && weapon.type != Bucket && weapon.type != Torch)
        return false;
    if (m_attackWait != 0 || !(m_flags & 1) || m_playerAngle > 0.7853982f)
        return false;
    Vec3 player = world.PlayerPlace();
    if (std::fabs(place[1] - player[1]) > 1500.0f)
        return false;
    float reach = weapon.type == Torch ? 6250000.0f : 2890000.0f;
    if (m_toPlayer2 > reach && (!PlayerRunsAt(world) || m_toPlayer2 > 16000000.0f))
        return false;
    Vec3 a = place, b = player;
    a[1] += 1500.0f;
    b[1] += 1500.0f;
    if (!world.LineClear(a, b))
        return false;
    Set(weapon.type == Torch ? RTorchFrame : RAxeAttack);
    AttackLocks(world);
    return true;
}

bool Ganado::SukiAttackCheck(World& world)
{
    // EM10_WEP_ATK_CK for the pitchfork: no wait, the player in front within 45 degrees, within 1500 mm of its height, within 2 m
    // (4.5 m when he runs at it), nothing between: SukiAtk
    if (weapon.type != Pitchfork || m_attackWait != 0 || !(m_flags & 1) || m_playerAngle > 0.7853982f)
        return false;
    Vec3 player = world.PlayerPlace();
    if (std::fabs(place[1] - player[1]) > 1500.0f)
        return false;
    if (m_toPlayer2 > 4000000.0f && (!PlayerRunsAt(world) || m_toPlayer2 > 20250000.0f))
        return false;
    Vec3 a = place, b = player;
    a[1] += 1500.0f;
    b[1] += 1500.0f;
    if (!world.LineClear(a, b))
        return false;
    Set(RSukiAttack);
    AttackLocks(world);
    return true;
}

bool Ganado::CatchStartCheck(World& world)
{
    // em10CatchPLRtnCk: bare-handed (or with the dynamite), the player alive and not held, level with it: the running grab, or
    // within 1.1 m (2 m when he runs at it) and nothing between the grab. Not yet: the low ranks' staying instead
    if ((weapon.type != 0 && weapon.type != Dynamite) || m_attackWait != 0 || world.PlayerHeld() || world.PlayerLife() <= 0 || !(m_flags & 1))
        return false;
    Vec3 player = world.PlayerPlace();
    if (std::fabs(place[1] - player[1]) > 300.0f)
        return false;
    if (m_jumpCatchWait == 0 && world.GameLevel() > 3 && m_toPlayer2 < 12250000.0f && m_toPlayer2 > 4000000.0f &&
        m_playerAngle < 0.7853982f && PlayerLooksAt(world, 0.5235988f))
    {
        // the running grab (DashCatch) half the time from 2 to 3.5 m, him facing it within 30 degrees; else not for 300 to 599
        // frames
        if ((Rnd(world.Random()) & 1) == 0)
        {
            Set(RDashCatch);
            return true;
        }
        m_jumpCatchWait = static_cast<int>(Rnd(world.Random()) % 300) + 300;
    }
    if (m_toPlayer2 > 1210000.0f && (!world.PlayerRunning() || m_toPlayer2 > 4000000.0f))
        return false;
    Vec3 a = place, b = player;
    a[1] += 1500.0f;
    b[1] += 1500.0f;
    if (!world.LineClear(a, b))
        return false;
    Set(RCatch);
    return true;
}

bool Ganado::CatchCheck(World& world)
{
    // em10CatchCk on the catch frame: the player not hurt, alive, not held, in the box in front of it (900 mm ahead, 400 mm
    // to each side, 500 mm up or down) and nothing between
    if (world.PlayerHurtNow() || world.PlayerLife() <= 0 || hp <= 0 || !(m_flags & 1) || world.PlayerHeld())
        return false;
    Vec3 player = world.PlayerPlace();
    Vec3 d{player[0] - place[0], player[1] - place[1], player[2] - place[2]};
    Vec3 v = Turned(d, -facing);
    if (v[1] < -500.0f || v[1] > 500.0f || v[2] < 0.0f || v[2] > 900.0f || v[0] <= -400.0f || v[0] >= 400.0f)
        return false;
    Vec3 a = place, b = player;
    a[1] += 500.0f;
    b[1] += 500.0f;
    return world.LineClear(a, b);
}


void Ganado::Wait(World& world)
{
    switch (step)
    {
    case 0:
    {
        // em10SetWaitMotion: the idle for what it holds, started at a random frame
        int number = WaitMotion();
        const Motion* idle = world.MotionOf(number);
        int frames = idle ? std::max<int>(1, idle->last) : 1;
        SetMotion(world, number, NoSequence, 10, Looping, static_cast<int>(Rnd(world.Random()) % static_cast<std::uint32_t>(frames)));
        step = 1;
        [[fallthrough]];
    }
    case 1:
        Move();
        if (world.PlayerLife() <= 0)
            break;
        if (FindCheck(world, 0))
            break;
        if (m_flags & 0x100)
            WalkSet(world);
        break;
    }
}

void Ganado::Find(World& world)
{
    switch (step)
    {
    case 0:
        SetMotion(world, 0x73, 0x74, 10, Plain);
        m_timer = 30;
        step = 1;
        [[fallthrough]];
    case 1:
        facing = Limit(facing + Muku(world.PlayerPlace(), facing, 0.19634955f));
        if (m_timer && --m_timer == 0)
        {
            // em10FindNotify: the others near are told (not yet)
        }
        if (Move())
            WalkSet(world);
        break;
    }
}

void Ganado::Walk(World& world)
{
    switch (step)
    {
    case 0:
        // em10SetWalkMotion: by what it holds (kind 5 the chainsaw's: the hunt once it has found him, else the search; kind 4 the
        // pitchfork's, 0x14B; kind 3, any other weapon once it has found him, 0xD8), else the walk (8); one of the five
        // sequences after each by the Ganado's set number
        if (weapon.type == Chainsaw)
            SetMotion(world, (m_flags & 0x100) ? 0xEF : 0xED, (m_flags & 0x100) ? 0xF0 : 0xEE, 7, Looping);
        else if (weapon.type == Pitchfork)
            SetMotion(world, 0x14B, 0x14C + static_cast<int>(m_walkStyle), 7, Looping);
        else if (weapon.type != 0 && (m_flags & 0x100))
            SetMotion(world, 0xD8, 0xD9 + static_cast<int>(m_walkStyle), 7, Looping);
        else
            SetMotion(world, 8, 9 + static_cast<int>(m_walkStyle), 7, Looping);
        m_timer = static_cast<int>(Rnd(world.Random()) % 2);
        m_timer2 = 0;
        m_timer3 = 15;
        m_tmpF2 = 0.0f;
        step = 1;
        [[fallthrough]];
    case 1:
    {
        float a = Muku(world.PlayerPlace(), facing, Pi);
        m_tmpF2 = Clamp(a * 0.3f, 0.15707964f);
        facing = Limit(facing + m_tmpF2);
        bool ended = Move() != 0 || m_looped;     // MotionMove's end: a looping motion's each time round
        if (world.PlayerLife() <= 0)
        {
            Set(RStay);
            break;
        }
        if (AttackCheck(world))
            break;
        if (m_goAngle > 2.7488937f && m_toPlayer2 > 36000000.0f)
        {
            Set(RTurn180);
            break;
        }
        if (ended)
            DashCheck(world);      // each run of the walk's motion: the dash (not yet: em10StayCk, the voice)
        break;
    }
    }
}

bool Ganado::DoorOpenCheck(World& world, bool kick)
{
    // em10DoorOpenCk: the first door it stands at decides. A closed one is bashed (DoorAtk) when the player is within 5 m and
    // no other Ganado is bashing one, else opened from its side; an open one is left. Not yet: Esc_timer's kick, Be_flg 0x4000's
    // opening without a bash, a locked door (ckOpen 2: bashed)
    if (m_blocked % ChecksEvery != DoorCheckAt)
        return false;
    GanadoDoor doors[MostDoors];
    int count = world.Doors(doors, MostDoors);
    for (int i = 0; i < count; i++)
    {
        const GanadoDoor& door = doors[i];
        if (!DoorAhead(place, facing, door))
            continue;
        if (!door.closed)
            return false;
        if (m_toPlayer2 < 25000000.0f && !kick)
        {
            if (world.OtherGanadoBashing(*this))
                return false;
            Set(RDoorAttack);
            return true;
        }
        world.OpenDoor(door.object, place);
        return false;
    }
    return false;
}

bool Ganado::WindowCheck(World& world)
{
    // em10WindowCk: a window it would cross 1000 mm ahead. It turns to go through it square and its climb starts 400 mm back
    // from it (Target_pos); it jumps down when the floor 1000 mm beyond is more than 500 mm below its own, else climbs through
    // a broken one. Not yet: an unbroken one smashed (WindowAtk), a rack in the way (DoorAtk), ChkEnableDamage
    if (m_blocked % ChecksEvery != WindowCheckAt)
        return false;
    GanadoWindow windows[MostWindows];
    int count = world.Windows(windows, MostWindows);
    for (int i = 0; i < count; i++)
    {
        const GanadoWindow& window = windows[i];
        float across;
        if (!WindowAhead(place, facing, window, across))
            continue;
        facing = across;
        m_window = window.object;
        Vec3 back = Turned({0.0f, 0.0f, -400.0f}, across);
        m_target = {window.middle[0] + back[0], place[1], window.middle[2] + back[2]};
        float floor;
        if (world.FloorHeight(Plus(window.middle, Turned({0.0f, 0.0f, 1000.0f}, across)), floor) && floor < place[1] - 500.0f)
        {
            Set(RJumpDown, 0, 1);
            return true;
        }
        if (!window.passable)
            return false;
        Set(RClimbOver);
        return true;
    }
    return false;
}

void Ganado::DamageDoor(World& world, int kind)
{
    // em10SetDamageDoor: every closed door the blow lands on is rattled (0) or opened (1; 2, the chainsaw's, breaks a wooden
    // one in RE4: opened here)
    GanadoDoor doors[MostDoors];
    int count = world.Doors(doors, MostDoors);
    for (int i = 0; i < count; i++)
    {
        const GanadoDoor& door = doors[i];
        if (!door.closed || !DoorInBlow(place, facing, door))
            continue;
        if (kind == 0)
            world.ShockDoor(door.object, place);
        else
            world.OpenDoor(door.object, place);
    }
}

bool Ganado::AnyDoorStillBefore(World& world)
{
    GanadoDoor doors[MostDoors];
    int count = world.Doors(doors, MostDoors);
    for (int i = 0; i < count; i++)
    {
        if (DoorStillBefore(place, facing, doors[i]))
            return true;
    }
    return false;
}

void Ganado::DoorAttack(World& world)
{
    // DoorAtk: the bash (0x79, its sequence 0x7A: rattles on its 0x20 frames, the blow on its 1 frame; the chainsaw's 0xE9 with
    // its revving). While its 4 frames run and no door stands before it any more (opened by another), the bash is cut short
    // (sequence 0x7B, the motion's end). Then it walks on, 15 frames before it attacks. Not yet: its voice, the racks
    // (em10SetDamageRack), the mirrored bash (em->flag 0x1000000)
    switch (step)
    {
    case 0:
        if (weapon.type == Chainsaw)
        {
            SetMotion(world, 0xE9, 0xEA, 10, Plain);
            world.Sound(6, 0x50, &place);
        }
        else
            SetMotion(world, 0x79, 0x7A, 10, Plain);
        step = 1;
        [[fallthrough]];
    case 1:
    {
        bool ended = Move() != 0;
        std::uint8_t free = motion.keyOld.free;    // the key just shown
        if (ended)
        {
            m_attackWait = 15;
            WalkSet(world);
        }
        else if (free & 0x21)
            DamageDoor(world, !(free & 1) ? 0 : weapon.type == Chainsaw ? 2 : 1);
        else if ((free & 4) && !AnyDoorStillBefore(world))
            step = 2;
        break;
    }
    case 2:
        SetMotion(world, 0x79, 0x7B, 10, Plain);
        step = 3;
        [[fallthrough]];
    case 3:
        if (Move())
        {
            m_attackWait = 15;
            WalkSet(world);
        }
        break;
    }
}

void Ganado::ClimbOver(World& world)
{
    // ClimbOver: the climb (0x1F, its sequence 0x20) carries it over; the way to Target_pos, taken in its own frame, is closed by
    // a fifth of what is left a frame. Then it walks on
    switch (step)
    {
    case 0:
        SetMotion(world, 0x1F, 0x20, 10, Plain);
        m_target = Turned(Minus(m_target, place), -facing);
        m_target[1] = 0.0f;
        step = 1;
        [[fallthrough]];
    case 1:
    {
        world.ThroughWindow(m_window);
        Vec3 part{m_target[0] * 0.2f, m_target[1] * 0.2f, m_target[2] * 0.2f};
        m_target = Minus(m_target, part);
        m_travel = Plus(m_travel, Turned(part, facing));
        if (Move())
            WalkSet(world);
        break;
    }
    }
}

void Ganado::JumpDown(World& world)
{
    // JumpDown: from a window (sub 1) the jump (0x23, its sequence 0x24) with the way to Target_pos closed a fifth a frame, else
    // the drop from where it stands (0x21); then falling (from 400 mm a frame, 20 more each frame) until it is below the floor
    // under it, landing on it (its sound, 0x25), and walking on. Not yet: its voice, water, the dust, knocking others over
    switch (step)
    {
    case 0:
        if (sub)
        {
            SetMotion(world, 0x23, 0x24, 3, Plain);
            m_target = Minus(m_target, place);
            m_target[1] = 0.0f;
        }
        else
        {
            SetMotion(world, 0x21, 0x22, 3, Plain);
            m_target = {};
            m_window = -1;
        }
        step = 1;
        [[fallthrough]];
    case 1:
    {
        if (m_window >= 0)
            world.ThroughWindow(m_window);
        Vec3 part{m_target[0] * 0.2f, m_target[1] * 0.2f, m_target[2] * 0.2f};
        m_travel = Plus(m_travel, part);
        m_target = Minus(m_target, part);
        bool ended = Move() != 0;
        if (motion.keyOld.free & 0x40)
            break;
        Vec3 now = Plus(place, m_travel);
        float floor;
        if (world.FloorHeight({now[0], place[1], now[2]}, floor) && now[1] < floor)
            Land(world, floor);
        else if (ended)
            step = 2;
        break;
    }
    case 2:
        m_fall = {0.0f, -400.0f, 0.0f};
        step = 3;
        [[fallthrough]];
    case 3:
    {
        m_travel = Plus(m_travel, m_fall);
        m_fall[1] -= 20.0f;
        Move();
        Vec3 now = Plus(place, m_travel);
        float floor;
        if (world.FloorHeight({now[0], place[1], now[2]}, floor) && now[1] < floor)
            Land(world, floor);
        break;
    }
    case 4:
    case 5:
        step = 5;
        if (Move())
        {
            m_attackWait = 15;
            WalkSet(world);
        }
        break;
    }
}

void Ganado::Land(World& world, float floor)
{
    // EM10_JUMP_DOWN_LAND: stood on the floor, its sound, the landing (0x25)
    m_travel[1] = floor - place[1];
    m_fall[1] = 0.0f;
    world.Sound(8, 5, &place);
    SetMotion(world, 0x25, NoSequence, 3, Plain);
    Move();
    step = 4;
}

void Ganado::Turn180(World& world)
{
    switch (step)
    {
    case 0:
        if (sub != 1)
            SetMotion(world, 0x18, 0x19, 10, m_goDir < 0.0f ? MirroredPlain : Plain);
        else
            SetMotion(world, 0x16, 0x17, 10, m_goDir < 0.0f ? MirroredPlain : Plain);
        m_tmpF = Limit(facing + Pi);
        m_timer = 60;
        step = 1;
        [[fallthrough]];
    case 1:
    {
        Vec3 player = world.PlayerPlace();
        if (motion.keyOld.free & 8)
        {
            float a = Muku(player, m_tmpF, 0.09817477f);
            m_tmpF = Limit(m_tmpF + a);
            facing = Limit(facing + a);
        }
        if (motion.keyOld.free & 4)
            facing = Limit(facing + Muku(player, facing, 0.09817477f));
        if (m_timer)
            m_timer--;
        if (Move())
        {
            if (sub == 1)
            {
                Set(RWait);
                break;
            }
            if (AttackCheck(world))
                break;
            Set(RWalk);
        }
        else
        {
            if (world.PlayerLife() <= 0)
            {
                Set(RWait);
                break;
            }
            AttackCheck(world);
        }
        break;
    }
    }
}

void Ganado::Catch(World& world)
{
    switch (step)
    {
    case 0:
    {
        // the lunge by where the player is: ahead (0x86), to a side (0x88, mirrored to the left), behind (0x8A)
        float ang = Muku(world.PlayerPlace(), facing, Pi), a = std::fabs(ang);
        if (a < 1.3089969f)
        {
            SetMotion(world, 0x86, 0x87, 10, Plain);
            m_lunge = 0;
        }
        else if (a < 1.9634955f)
        {
            m_lunge = ang < 0.0f ? 1 : 2;
            SetMotion(world, 0x88, 0x89, 10, ang < 0.0f ? MirroredPlain : Plain);
        }
        else
        {
            m_lunge = 3;
            SetMotion(world, 0x8A, 0x8B, 10, ang < 0.0f ? MirroredPlain : Plain);
        }
        static const float Offsets[4] = {0.0f, -HalfPi, HalfPi, Pi};
        m_tmpF = Limit(facing + Offsets[m_lunge]);
        m_tmpF2 = world.GameLevel() <= 3 ? 0.10471976f : 0.31415927f;
        step = 1;
        [[fallthrough]];
    }
    case 1:
        if (motion.keyOld.free & 8)
        {
            float a = Muku(world.PlayerPlace(), m_tmpF, m_tmpF2);
            m_tmpF = Limit(m_tmpF + a);
            facing = Limit(facing + a);
        }
        if (Move())
            WalkSet(world);
        break;
    }
}

void Ganado::NeckHang(World& world)
{
    m_flags |= 0x800;
    switch (step)
    {
    case 0:
        SetMotion(world, 0x28F, NoSequence, 5, Plain);
        if (world.PlayerIsAda())     // em10.cpp's NeckHang places Ada nearer than Leon
            HoldPlayer(world, 0.0f, -172.81f, 428.66f, World::HeldMotion::Strangled);
        else
            HoldPlayer(world, 0.0f, -180.0f, 470.18f, World::HeldMotion::Strangled);
        m_timer = 0xF;
        m_timer2 = 0x28;
        m_lifeAtHold = world.PlayerLife();
        SetAttackWait(world);
        step = 1;
        [[fallthrough]];
    case 1:
    {
        // the player's life drained 10 a frame while he mashes; at the motion's end (or its frame 35) a mash of 10 or more
        // kicks it off, else it throws him down
        world.HurtPlayer(10);
        bool ended = CatchMove(world);
        float frame = motion.shownFrame;
        if (ended || (frame > 34.7f && frame < 35.3f))
        {
            if (world.MashCount() <= 9 || (world.PlayerLife() <= 1 && m_lifeAtHold <= 0xC7))
                step = 2;
            else
                step = 4;
        }
        break;
    }
    case 2:
        SetMotion(world, 0x290, 0x291, 5, Plain);
        world.HoldPlayer(World::HeldMotion::Thrown);
        m_timer = 0x30;
        m_throwHurt = false;
        step = 3;
        [[fallthrough]];
    case 3:
    {
        bool ended;
        if (m_timer)
        {
            m_timer--;
            ended = CatchMove(world);
        }
        else
            ended = Move();
        // plem10_NeckHang's throw: hurt 180 at his motion's frame 37
        if (!m_throwHurt && motion.shownFrame > 36.7f)
        {
            world.HurtPlayer(180);
            m_throwHurt = true;
        }
        if (ended)
        {
            m_flags &= ~0x800u;
            world.ReleasePlayer();
            WalkSet(world);
        }
        break;
    }
    case 4:
    {
        // kicked in the head: 100 damage, 9999 (a critical) on a mash over 30, or over 20 half the time
        SetMotion(world, 0x292, 0x293, 5, Plain);
        if (world.PlayerIsAda())     // she is placed again for her kick off (em10.cpp: pl_type 2 only)
            HoldPlayer(world, 0.0f, -280.09f, 364.05f, World::HeldMotion::KickOff);
        else
            world.HoldPlayer(World::HeldMotion::KickOff);
        int damage = 100;
        int mash = world.MashCount();
        if (mash > 0x1E || (mash > 0x14 && (Rnd(world.Random()) & 1)))
            damage = 9999;
        hp -= damage;
        m_flags |= 0x20;
        m_timer = 0x37;
        step = 5;
        [[fallthrough]];
    }
    case 5:
        if (m_timer)
            m_timer--;
        else
            m_flags &= ~0x800u;
        if (Move())
        {
            m_flags &= ~0x800u;
            world.ReleasePlayer();
            SetAttackWait(world);
            // RE4 sends a Ganado killed by the kick to its death routine (setRno(3, ...)); until that is ported it lies down
            Set(RDownWakeWait);
        }
        break;
    }
}

void Ganado::Backhold(World& world)
{
    m_flags |= 0x800;
    switch (step)
    {
    case 0:
        // from behind (the player turned away from it): held for the others, 45 frames
        SetMotion(world, 0x294, NoSequence, 5, Plain);
        HoldPlayer(world, Pi, world.PlayerIsAda() ? 178.53f : 178.63f, -190.03f, World::HeldMotion::HeldBehind);
        m_timer2 = 0x2D;
        step = 1;
        [[fallthrough]];
    case 1:
        if (m_timer2)
            m_timer2--;
        // at 45 frames (or the motion's end) he throws it off; let go sooner when the hold is broken (STA_PL_CATCHHOLD
        // cleared: not yet, nothing here clears it)
        if (CatchMove(world) || m_timer2 == 0)
            step = 2;
        break;
    case 2:
    {
        // he throws it off: an elbow, 100 damage, 9999 on a mash over 40, or over 30 half the time
        SetMotion(world, 0x295, 0x296, 5, Plain);
        world.HoldPlayer(World::HeldMotion::BreakFree);
        int damage = 100;
        int mash = world.MashCount();
        if (mash > 0x28 || (mash > 0x1E && (Rnd(world.Random()) & 1)))
            damage = 9999;
        hp -= damage;
        step = 3;
        [[fallthrough]];
    }
    case 3:
        if (Move())
        {
            m_flags &= ~0x800u;
            world.ReleasePlayer();
            SetAttackWait(world);
            Set(RDownWakeWait);
        }
        break;
    case 4:
        // let go (0x57)
        SetMotion(world, 0x57, 0x58, 5, Plain);
        m_flags &= ~0x800u;
        world.ReleasePlayer();
        step = 5;
        [[fallthrough]];
    case 5:
        if (Move())
        {
            SetAttackWait(world);
            WalkSet(world);
        }
        break;
    }
}

void Ganado::DownWakeWait(World& world)
{
    switch (step)
    {
    case 0:
        m_wakeTimer = static_cast<int>(Rnd(world.Random()) % 60) + 60;
        step = 1;
        [[fallthrough]];
    case 1:
        m_flags |= 0x10 | 0x1000000;
        Move();
        if (m_wakeTimer)
            m_wakeTimer--;
        else
            Set(RDownWake);
        break;
    }
}

void Ganado::DownWake(World& world)
{
    switch (step)
    {
    case 0:
        if (m_flags & 0x20)
            SetMotion(world, 0x6D, 0x6E, 15, Plain);
        else
            SetMotion(world, 0x6F, 0x70, 15, Plain);
        step = 1;
        [[fallthrough]];
    case 1:
        if (motion.keyOld.free & 0x80)
            m_flags |= 0x18 | 0x1000000;
        else
            m_flags &= ~(0x10u | 0x1000000u);
        if (Move())
        {
            m_flags &= ~0x20u;
            WalkSet(world);
        }
        break;
    }
}

// ---- being hit and dying ------------------------------------------------------------------------------------------------

namespace
{
// Em10DmSetWep_tbl: the reaction family of each RE4 weapon id (00 a blow, 02 a bullet, 03 a shotgun, 09 a heavy weapon or
// blast, 23 the flash)
enum class Family
{
    Blow,
    Bullet,
    Shotgun,
    Heavy,
    Flash
};
Family FamilyOf(int weapon)
{
    static const char Table[46] = {0, 2, 2, 2, 2, 9, 9, 3, 3, 2, 2, 2, 2, 9, 2, 9, 2, 2, 9, 9, 0, 2, 2, 23,
                                   2, 2, 2, 2, 9, 2, 2, 2, 2, 3, 0, 0, 0, 0, 2, 2, 2, 9, 23, 2, 9, 9};
    switch (weapon >= 0 && weapon < 46 ? Table[weapon] : 2)
    {
    case 0:
        return Family::Blow;
    case 3:
        return Family::Shotgun;
    case 9:
        return Family::Heavy;
    case 23:
        return Family::Flash;
    default:
        return Family::Bullet;
    }
}
constexpr int Head = 5, Knife = 0x10;
bool Leg(int part) { return part == 0x13 || part == 0x17 || part == 0x14 || part == 0x18; }
}  // namespace

bool Ganado::IgnoresHits() const
{
    // no hit taken while dying, nor while RE4 holds its damage off (dmg.m_Timer set each frame): the saw in the player (C_SawHit,
    // C_SawCriHit) and the ends of the holds (NeckHang's throw and kick off, Backhold's throw off)
    if (group == 3)
        return true;
    return group == 1 && (routine == RSawHit || routine == RSawCriticalHit || (routine == RNeckHang && step >= 2) ||
                          (routine == RBackhold && (step == 2 || step == 3)));
}

void Ganado::Hit(World& world, const re4::Hit& hit)
{
    // em10DmCk: the reaction by the weapon's family, and the player found (none while hits are ignored)
    if (IgnoresHits())
        return;
    m_hit = hit;
    world.Sound(8, 0xC, &place);         // the hit (em10DmSetWep02 and the rest: SndCall(8, 0xC))
    if (ParasiteChange(world))
    {
        m_flags |= 0x100;
        return;
    }
    bool holding = (m_flags & 0x800) != 0;
    bool dead = hp <= 0;
    bool near = hit.distance2 < 36000000.0f;      // a shotgun's muzzle within 6 m (part->len)
    switch (FamilyOf(hit.weapon))
    {
    case Family::Blow:
        // em10DmSetWep00: a blow knocks it down (Dm_Blow, r_no_3 1); a killing one takes the head
        if (dead)
        {
            headLost = true;
            SetIn(2, Leg(hit.part) && (m_flags & 0x40) ? 3 : DBlow, 0, 1);
        }
        else if (m_flags & 8)
            m_wakeTimer = 0;
        else if (m_flags & 0x10)
        {
            m_wakeTimer = 0;
            SetIn(2, DDown);
        }
        else
            SetIn(2, DBlow, 0, 1);
        break;
    case Family::Shotgun:
        // em10DmSetWep03: near, blown off its feet (a near kill at the head loses it); far, as a bullet
        if (dead)
        {
            if (m_flags & 0x10)
            {
                headLost = hit.part == Head && near;
                SetIn(3, XDown);
            }
            else
            {
                headLost = hit.part == Head && near;
                SetIn(2, DBlow);
            }
        }
        else if (m_flags & 8)
            m_wakeTimer = 0;
        else if (m_flags & 0x10)
        {
            m_wakeTimer = 0;
            SetIn(2, DDown);
        }
        else if (near)
            SetIn(2, DBlow);
        else
            SetIn(2, DSmall);
        break;
    case Family::Heavy:
    {
        // em10DmSetWep09: blown away; a blast (rocket, grenades, the mine) kills outright (Die_Bomb's gibbing: not yet, it
        // is blown away dead); a killing hit at the head that isn't a blast loses it
        bool blast = hit.weapon == 0xD || hit.weapon == 0x12 || hit.weapon == 0x13 || hit.weapon == 0x29 || hit.weapon == 0x2D;
        if (hit.weapon == 0x2D)
            hp = 0, dead = true;
        if (dead)
        {
            headLost = hit.part == Head && !blast;
            SetIn(2, DBlow);
        }
        else if (m_flags & 8)
            m_wakeTimer = 0;
        else if (m_flags & 0x10)
        {
            m_wakeTimer = 0;
            SetIn(2, DDown);
        }
        else
            SetIn(2, DBlow);
        break;
    }
    case Family::Flash:
    {
        // em10DmSetWep23: the flash kills a Ganado whose Plaga is out, and the Plaga with it (its set 0x56, em10CoreBreak); else it
        // stuns (Dm_Flash), or a Ganado it finds killed dies (on the floor where it lay), down it wakes, reeling it reels on
        if (Plaga* plaga = world.ParasiteOf(m_parasite))
        {
            hp = 0;
            world.EffectOn(0x56, false);
            plaga->SetDie();
            m_parasite = 0;
            SetIn(3, (m_flags & 0x10) ? XDown : XNormal);
        }
        else if (dead)
            SetIn(3, (m_flags & 0x10) ? XDown : XNormal);
        else if (m_flags & 8)
            m_wakeTimer = 0;
        else if (m_flags & 0x10)
            SetIn(2, DDown);
        else
            SetIn(2, DFlash);
        break;
    }
    case Family::Bullet:
        HitByBullet(world, hit, true);
        break;
    }
    if (headLost && !m_headSound)
    {
        world.Sound(8, 7, &place);       // em10LostHead's burst
        m_headSound = true;
    }
    if (weapon.type == Chainsaw && group != 1 && m_sawSound)
    {
        world.StopSound(m_sawSound);     // the saw stops (SndStop(Seid_csaw) in the reactions)
        m_sawSound = 0;
    }
    m_flags |= 0x100;                              // em10FindCk2 / setFindPL: it has found the player
    if (holding && !(group == 1 && (routine == RNeckHang || routine == RBackhold)))
    {
        // the plem10 routines end the player's hold as soon as the Ganado leaves it
        m_flags &= ~0x800u;
        world.BreakHold();
    }
}

void Ganado::HitByBullet(World& world, const re4::Hit& hit, bool react)
{
    // em10DmSetWep02, the plain Ganado's branch
    if (hp <= 0)
    {
        if (m_flags & 0x10)
        {
            headLost = hit.part == Head && hit.weapon != Knife;
            SetIn(3, XDown);
            return;
        }
        if ((m_flags & 0x40) && Leg(hit.part))
        {
            SetIn(2, 3);
            return;
        }
        if (hit.part == Head && hit.weapon != Knife)
        {
            // the head shot off: blown down, or (two times in three, while walking at or grabbing for him) left standing
            // headless to fall (Dm_KnockOut: not yet, it is blown down)
            headLost = true;
            SetIn(2, DBlow);
            return;
        }
        if ((hit.part == 8 || hit.part == 0xE) && Rnd(world.Random()) % 3 != 0)
        {
            SetIn(2, DBlow);
            return;
        }
        SetIn(3, XNormal);
        return;
    }
    if (m_flags & 8)
    {
        m_wakeTimer = 0;
        return;
    }
    if (m_flags & 0x10)
    {
        m_wakeTimer = 0;
        if (react)
            SetIn(2, DDown);
        return;
    }
    if (weapon.type == Chainsaw)
    {
        // EM10_GUARD_CK: a chainsaw Ganado shrugs off a few hits (2 to 4) before each flinch
        if (m_sawGuard)
        {
            m_sawGuard--;
            return;
        }
        m_sawGuard = static_cast<int>(Rnd(world.Random()) % 3) + 2;
    }
    if (hit.part == Head)
    {
        if (react)
            SetIn(2, DHead);
        return;
    }
    if (m_flags & 0x40)
    {
        if (react)
            SetIn(2, Leg(hit.part) ? 3 : 2);
        return;
    }
    if (hit.weapon == Knife && Rnd(world.Random()) % 3 == 0)
        return;
    if (react)
        SetIn(2, DSmall);
}

void Ganado::Damage(World& world)
{
    // em10_R0_Damage: in a damage routine (Be_flg 8); its Plaga, able to, recoils with it (each reaction's setDamage)
    m_flags |= 8;
    if (Plaga* plaga = world.ParasiteOf(m_parasite); step == 0 && plaga && plaga->AttackEnabled())
        plaga->SetDamage();
    switch (routine)
    {
    case DSmall:
    case 2:      // Dm_DashUp: not yet, a flinch
        Flinch(world);
        break;
    case DHead:
        HeadHit(world);
        break;
    case DBlow:
    case 3:      // Dm_DashDown: not yet, knocked down
        Blow(world);
        break;
    case DKneeDown:
        KneeDown(world);
        break;
    case DDown:
        DownHit(world);
        break;
    case DFlash:
        Flash(world);
        break;
    case DFire:
        Burn(world);
        break;
    default:
        Flinch(world);
        break;
    }
}

void Ganado::Die(World& world)
{
    switch (routine)
    {
    case XDown:
        DieDown(world);
        break;
    case XNormal:
        DieNormal(world);
        break;
    default:
        DieCramp(world);
        break;
    }
}

void Ganado::Flinch(World& world)
{
    switch (step)
    {
    case 0:
    {
        // em10_R1_Dm_Small: the flinch by where it was hit, from in front or behind
        int part = m_hit.part;
        int type;
        if (std::fabs(Muku(m_hit.from, facing, Pi)) < HalfPi)
        {
            type = part == 8 ? 1 : 0;
            if (part == 9)
                type = 2;
            if (part == 0xE)
                type = 3;
            if (part == 0xF)
                type = 4;
            if (part == 0x13)
                type = 5;
            if (part == 0x17)
                type = 6;
            if (part == 0x14)
                type = 8;
            if (part == 0x18)
                type = 9;
        }
        else
        {
            type = 7;
            if (part == 0x14)
                type = 8;
            if (part == 0x18)
                type = 9;
            if (part == 9)
                type = 0xA;
            if (part == 0xF)
                type = 0xB;
        }
        m_timer = 0;
        m_timer2 = 0;
        m_timer5 = 10;
        int m0 = 0x26, m1 = 0x27;
        std::uint32_t flags = (motion.flags & Mirrored) ? Plain : MirroredPlain;
        auto pick2 = [&](int a0, int a1, int b0, int b1, bool b) {
            m0 = b ? b0 : a0;
            m1 = b ? b1 : a1;
            if (b)
            {
                m_timer = 10;
                m_timer2 = 0x3C;
            }
        };
        switch (type)
        {
        default:
        case 0:
            if (Rnd(world.Random()) % 3 != 0)
                m0 = 0x28, m1 = 0x29;
            if (weapon.type == Pitchfork)
                m0 = 0x159, m1 = 0x15A, flags = Plain;
            if (weapon.type == Chainsaw)
                m0 = 0xF7, m1 = 0xF8, flags = Plain;
            break;
        case 1:
            pick2(0x28, 0x29, 0x33, 0x34, Rnd(world.Random()) & 1);
            flags = Plain;
            break;
        case 2:
            pick2(0x32, NoSequence, 0x33, 0x34, Rnd(world.Random()) & 1);
            flags = Plain;
            break;
        case 3:
        {
            bool b = Rnd(world.Random()) & 1;
            pick2(0x2A, 0x2B, 0x33, 0x34, b);
            flags = b ? MirroredPlain : Plain;
            break;
        }
        case 4:
            pick2(0x32, NoSequence, 0x33, 0x34, Rnd(world.Random()) & 1);
            flags = MirroredPlain;
            break;
        case 5:
        case 6:
        {
            std::uint32_t r = Rnd(world.Random()) % 3;
            if (r == 0)
                m0 = 0x35, m1 = 0x36;
            else if (r == 1)
                m0 = 0x37, m1 = 0x38;
            else
            {
                m0 = 0x51, m1 = 0x52;      // down on a knee
                m_flags |= 0x20;
                m_timer = 999;
            }
            m_timer5 = 0;
            flags = type == 5 ? Plain : MirroredPlain;
            break;
        }
        case 7:
            m0 = weapon.type == Chainsaw ? 0xF9 : 0x45, m1 = weapon.type == Chainsaw ? 0xFA : 0x46;
            m_timer5 = 0;
            m_timer = 10;
            break;
        case 8:
        case 9:
            if (Rnd(world.Random()) % 3 != 2)
            {
                m0 = 0x39, m1 = 0x3A;      // stunned: RE4 offers Leon's kick here (not yet)
                m_timer = 10;
            }
            else
            {
                m0 = 0x51, m1 = 0x52;
                m_flags |= 0x20;
                m_timer = 999;
            }
            m_timer5 = 0;
            flags = type == 8 ? Plain : MirroredPlain;
            break;
        case 0xA:
        case 0xB:
            m0 = 0x47, m1 = 0x48;
            m_timer5 = 0;
            flags = type == 0xA ? Plain : MirroredPlain;
            break;
        }
        SetMotion(world, m0, m1, 6, flags);
        step = 1;
        [[fallthrough]];
    }
    case 1:
    {
        if (m_timer)
            m_timer--;
        else
            m_flags &= ~8u;
        if (m_timer2)
        {
            m_timer2--;
            facing = Limit(facing + Muku(world.PlayerPlace(), facing, 0.09817477f));
        }
        if (motion.keyOld.free & 2)
            m_flags |= 0x40000000;
        bool ended = Move();
        if (ended || (motion.keyOld.free & 4))
        {
            if (motion.keyOld.free & 0x80)
            {
                m_flags |= 0x10 | 0x1000000;
                Set(RDownWakeWait);
            }
            else
                WalkSet(world);
        }
        else if (!(motion.keyOld.free & 0x80) && m_timer5)
            m_timer5--;
        break;
    }
    }
}

void Ganado::HeadHit(World& world)
{
    switch (step)
    {
    case 0:
    {
        // em10_R1_Dm_Head: one of three head flinches from in front, two from behind (RE4 offers Leon's kick here: not yet)
        std::uint32_t flags = (m_flags & 0x1000000) ? MirroredPlain : Plain;
        int m = 0x2C;
        if (std::fabs(Muku(m_hit.from, facing, Pi)) < HalfPi)
        {
            std::uint32_t r = Rnd(world.Random()) % 3;
            m = r == 1 ? 0x2E : r == 2 ? 0x30 : 0x2C;
        }
        else
            m = (Rnd(world.Random()) & 1) ? 0x2E : 0x2C;
        SetMotion(world, m, m + 1, 6, flags);
        m_timer = 15;
        step = 1;
        [[fallthrough]];
    }
    case 1:
        if (m_timer)
            m_timer--;
        else
            m_flags &= ~8u;
        if (Move())
            WalkSet(world);
        break;
    }
}

void Ganado::Blow(World& world)
{
    switch (step)
    {
    case 0:
    {
        // em10_R1_Dm_Blow: blown off its feet, forward or back by where the hit came from (sub 1: a blow, its fall heavier); its
        // weapon dropped
        WeaponFall(world);
        m_timer = sub ? 1 : 0;
        sub = Rnd(world.Random()) & 1;
        std::uint32_t flags = sub ? Plain : MirroredPlain;
        float ang = std::fabs(Muku(m_hit.from, facing, Pi));
        m_travelScale = 1.0f;
        if ((Rnd(world.Random()) % 10) > 6 || hp > 0)
        {
            if (ang < HalfPi)
            {
                bool back = (Rnd(world.Random()) & 1) != 0;
                SetMotion(world, back ? 0x43 : 0x3F, back ? 0x44 : 0x40, 3, flags);
                facing = Limit(facing + Muku(m_hit.from, facing, Pi));
                if (back)
                    m_flags &= ~0x20u;
                else
                    m_flags |= 0x20;
            }
            else
            {
                bool first = (Rnd(world.Random()) & 1) != 0;
                SetMotion(world, first ? 0x4B : 0x4D, first ? 0x4C : 0x4E, 3, flags);
                // facing away from where the hit came from
                facing = Limit(facing + Clamp(Limit(std::atan2(place[0] - m_hit.from[0], place[2] - m_hit.from[2]) - facing), Pi));
                if (first)
                    m_flags |= 0x20;
                else
                    m_flags &= ~0x20u;
            }
        }
        else
        {
            if (ang < HalfPi && (Rnd(world.Random()) % 10) > 6)
            {
                SetMotion(world, 0x41, 0x42, 3, flags);
                m_flags &= ~0x20u;
            }
            else
            {
                SetMotion(world, 0x3B, 0x3C, 3, flags);
                m_flags |= 0x20;
                if (sub == 1)
                    m_travelScale = 2.0f;
            }
            facing = Limit(facing + Muku(m_hit.from, facing, Pi));
        }
        step = 1;
        [[fallthrough]];
    }
    case 1:
        // (RE4 also drops it off a ledge it's blown over, with landing damage: not yet)
        if (motion.keyOld.free & 0x80)
            m_flags |= 0x10 | 0x1000000;
        if (Move())
        {
            m_travelScale = 1.0f;
            if (hp <= 0)
                SetIn(3, XCramp, 0, 1);
            else
                Set(RDownWakeWait);
        }
        break;
    }
}

void Ganado::KneeDown(World& world)
{
    switch (step)
    {
    case 0:
    {
        std::uint32_t flags = (motion.flags & Mirrored) ? MirroredPlain : Plain;
        sub = Rnd(world.Random()) & 1;
        if (std::fabs(Muku(m_hit.from, facing, Pi)) < HalfPi)
        {
            SetMotion(world, 0x3D, 0x3E, 15, flags);
            m_flags |= 0x20;
        }
        else
        {
            SetMotion(world, 0x49, 0x4A, 15, flags);
            m_flags &= ~0x20u;
        }
        step = 1;
        [[fallthrough]];
    }
    case 1:
        if (motion.keyOld.free & 0x80)
            m_flags |= 0x10 | 0x1000000;
        if (Move())
        {
            if (hp <= 0)
            {
                WeaponFall(world);
                SetIn(3, XCramp);
            }
            else
                Set(RDownWakeWait);
        }
        break;
    }
}

void Ganado::DownHit(World& world)
{
    switch (step)
    {
    case 0:
        SetMotion(world, (m_flags & 0x20) ? 0x4F : 0x50, NoSequence, 5, (motion.flags & Mirrored) ? MirroredPlain : Plain);
        step = 1;
        [[fallthrough]];
    case 1:
        m_flags |= 0x10 | 0x1000000;
        if (Move())
            Set(RDownWake);
        break;
    }
}

bool Ganado::InFire(World& world)
{
    // em10DmCk's fire (DmgMgr's fire volumes: an incendiary's, a torch's): alive and not dying, 120 frames since its last burn: its
    // set 0x1E; down, 500 of its life (dying where it lies, else woken by it); else on fire (Dm_Frame). Not yet: the special
    // states' (carrying Ashley, on a ladder, a roof, a fence)
    if (hp <= 0 || group == 3 || m_fireWait)
        return false;
    m_fireWait = 120;
    world.EffectOn(0x1E, false);
    if (m_flags & 0x10)
    {
        hp -= 500;
        if (hp <= 0)
            SetIn(3, XDown);
        else
        {
            m_wakeTimer = 0;
            SetIn(2, DDown);
        }
        return true;
    }
    SetIn(2, DFire, 0, 1);
    return true;
}

void Ganado::Burn(World& world)
{
    switch (step)
    {
    case 0:
        // em10_R1_Dm_Frame: burning (0x65 from one of its first five frames; its sounds 8/0x8E, 8/0x90), 500 of its life then 10 a
        // frame for 50 frames; dying (Die_Cramp) or lying to get up. (RE4's flame set 0x24 is the torch's: sub 0; the room's fire
        // has played its own.) Not yet: its voice, the burnt corpse darkened
        SetMotion(world, 0x65, 0x66, 3, Plain, static_cast<int>(Rnd(world.Random()) % 5));
        hp -= 500;
        if (sub == 0)
            world.EffectOn(0x24, false);
        world.Sound(8, 0x8E, &place);
        world.Sound(8, 0x90, &place);
        m_timer = 50;
        m_flags &= ~0x20u;
        step = 1;
        [[fallthrough]];
    case 1:
        if (motion.keyOld.free & 0x80)
            m_flags |= 0x10 | 0x1000000;
        else
            m_flags &= ~8u;
        if (m_timer)
        {
            m_timer--;
            hp -= 10;
        }
        if (Move())
        {
            if (hp <= 0)
                SetIn(3, XCramp, 0, 1);
            else
                Set(RDownWakeWait);
        }
        break;
    }
}

void Ganado::Flash(World& world)
{
    switch (step)
    {
    case 0:
        // em10_R1_Dm_Flash: blinded (0x2AE from one of its first five frames, for 15 frames out of reach of other hits), reeling
        // (0x2B0) 5 to 9 runs of it, recovering (0x2B2), then the walk. Not yet: its voice, the kick prompt
        SetMotion(world, 0x2AE, 0x2AF, 6, Plain, static_cast<int>(Rnd(world.Random()) % 5));
        m_timer = 15;
        step = 1;
        [[fallthrough]];
    case 1:
        if (m_timer)
            m_timer--;
        else
            m_flags &= ~8u;
        if (Move())
            step = 2;
        break;
    case 2:
        SetMotion(world, 0x2B0, 0x2B1, 6, Looping);
        m_timer = static_cast<int>(Rnd(world.Random()) % 5) + 5;
        step = 3;
        [[fallthrough]];
    case 3:
        m_flags &= ~8u;
        if (Move() || m_looped)
        {
            if (m_timer)
                m_timer--;
            else
                step = 4;
        }
        break;
    case 4:
        SetMotion(world, 0x2B2, 0x2B3, 6, Plain);
        step = 5;
        [[fallthrough]];
    case 5:
        m_flags &= ~8u;
        if (Move())
            WalkSet(world);
        break;
    }
}

void Ganado::DieCramp(World& world)
{
    // dead and still, its weapon dropped and its Plaga gone out of it (RE4 later sinks the body away, Die_Lost: not yet)
    if (step == 0)
    {
        WeaponFall(world);
        ParasiteGoOut(world);
    }
    m_flags |= 0x10 | 0x1000000;
    step = 1;
    Move();
}

void Ganado::DieDown(World& world)
{
    m_flags |= 0x10 | 0x1000000;
    switch (step)
    {
    case 0:
        SetMotion(world, (m_flags & 0x20) ? 0x6B : 0x6C, NoSequence, 6, Plain);
        WeaponFall(world);
        step = 1;
        [[fallthrough]];
    case 1:
        if (Move())
            SetIn(3, XCramp, 0, 1);
        break;
    }
}

void Ganado::DieNormal(World& world)
{
    switch (step)
    {
    case 0:
        SetMotion(world, 0x67, 0x68, 15, Plain);
        WeaponFall(world);
        m_flags &= ~0x20u;
        step = 1;
        [[fallthrough]];
    case 1:
        if (motion.keyOld.free & 0x80)
            m_flags |= 0x10 | 0x1000000;
        if (Move())
            SetIn(3, XCramp, 0, 1);
        break;
    }
}

// ---- weapons in hand ---------------------------------------------------------------------------------------------------

int Ganado::WaitMotion() const
{
    // em10SetWaitMotion: the pitchfork's idle 0x14A, the chainsaw's 0xE6, the torch's and the dynamite's 0xD7, else 5
    switch (weapon.type)
    {
    case Pitchfork:
        return 0x14A;
    case Chainsaw:
        return 0xE6;
    case Torch:
    case 9:
        return 0xD7;
    default:
        return 5;
    }
}


bool Ganado::AttackHit(World& world, const Vec3& at, const Vec3& from, int attack)
{
    // em10AtkCk: once a swing; Em10AtkTbl[attack]'s sphere (0 the hand weapons', 8 the pitchfork's: 250 mm round, 380) swept from
    // `from` to `at` against the player (EmAtkHitCk2: alive, not in a damage reaction, no wall between his hips and `at`), his
    // life taken down by its power; the waits after a hit (rank 4 to 6: 45 frames before this one attacks again, the others 45,
    // their throws 120) and the blood on him (EmPlBloodSet2's set 0xB, 7 for the pitchfork). Not yet: his damage reaction
    // (PlSetDamage), the partner's hit
    struct AttackInfo
    {
        float radius;
        int power, blood;
    };
    static const AttackInfo Attacks[] = {{250.0f, 380, 0xB}, {250.0f, 380, 7}};
    if (m_attackHit)
        return false;
    const AttackInfo& info = Attacks[attack == 8 ? 1 : 0];
    if (world.PlayerLife() <= 0 || world.PlayerHurtNow())
        return false;
    Vec3 player = world.PlayerPlace();
    if (!world.LineClear({player[0], player[1] + 1000.0f, player[2]}, at) || !PlayerInSweep(from, at, info.radius, player))
        return false;
    m_attackHit = true;
    LifeDown(world, info.power, false);
    int level = world.GameLevel();
    int wait = level <= 3 ? 0x3C : level > 6 ? 0x1E : 0x2D;
    m_attackWait = wait;
    world.SetGroupWait(World::GroupWait::Attack, wait);
    world.SetGroupWait(World::GroupWait::Throw, level > 6 ? 0x5A : 0x78);
    world.Effect(info.blood, at);
    return true;
}

void Ganado::AttackEnd(World& world)
{
    // a swing's end (AxeAtk, SukiAtk, TorchFrame): after a hit 15 frames before it attacks again (45 at rank 3 and under, 90 at
    // 1), then the walk
    if (m_attackHit)
    {
        int level = world.GameLevel();
        m_attackWait = level <= 1 ? 90 : level <= 3 ? 45 : 15;
    }
    WalkSet(world);
}

void Ganado::AxeAttack(World& world)
{
    switch (step)
    {
    case 0:
    {
        // the swing (0x80): turned toward the player for its first 20 frames (5 at rank 3 and under, 30 over 6) and on its
        // sequence's 8 keys. Not yet: its voice
        SetMotion(world, 0x80, 0x81, 10, Plain);
        int level = world.GameLevel();
        m_timer = level <= 3 ? 5 : level > 6 ? 30 : 20;
        m_attackHit = false;
        step = 1;
        [[fallthrough]];
    }
    case 1:
    {
        std::uint8_t free = motion.keyOld.free;
        if ((m_timer && --m_timer) || (free & 8))
            facing = Limit(facing + Muku(world.PlayerPlace(), facing, (free & 8) ? 0.049087387f : 0.19634955f));
        if (free & 0x20)
            world.Sound(8, weapon.type == Torch ? 0x42 : 0x3D, &place);     // the swing's whoosh
        if ((free & 1) && WeaponPosed())
        {
            // its hit keys: the weapon swept from its point 1000 mm back along it to 200 back, and to 50 forward
            Vec3 back = WeaponPoint(-1000.0f);
            AttackHit(world, WeaponPoint(-200.0f), back, 0);
            AttackHit(world, WeaponPoint(50.0f), back, 0);
        }
        if (Move())
            AttackEnd(world);
        break;
    }
    }
}

void Ganado::SukiAttack(World& world)
{
    switch (step)
    {
    case 0:
    {
        // one of the pitchfork's three thrusts by the player's height against its own: level or above (0x15F), more than 800 mm
        // below (0x161), else 0x15D. Not yet: its voice
        float dy = world.PlayerPlace()[1] - place[1];
        if (dy > -100.0f)
            SetMotion(world, 0x15F, 0x160, 10, Plain);
        else if (dy < -800.0f)
            SetMotion(world, 0x161, 0x162, 10, Plain);
        else
            SetMotion(world, 0x15D, 0x15E, 10, Plain);
        int level = world.GameLevel();
        m_timer = level <= 3 ? 5 : level > 6 ? 30 : 20;
        m_attackHit = false;
        step = 1;
        [[fallthrough]];
    }
    case 1:
    {
        std::uint8_t free = motion.keyOld.free;
        if (free & 0x20)
            world.Sound(8, 0x3D, &place);
        if (m_timer)
        {
            m_timer--;
            facing = Limit(facing + Muku(world.PlayerPlace(), facing, 0.19634955f));
        }
        if ((free & 1) && WeaponPosed() && !m_attackHit)
        {
            // its hit keys: the tool swept from 2000 mm back along it to each of six points from 1000 back to 600 forward; a hit
            // sparks on the tool (0x44)
            Vec3 back = WeaponPoint(-2000.0f);
            for (float z : {-1000.0f, -700.0f, -400.0f, -100.0f, 300.0f, 600.0f})
                AttackHit(world, WeaponPoint(z), back, 8);
            if (m_attackHit)
                world.Effect(0x44, WeaponPoint(0.0f));
        }
        if (Move())
            AttackEnd(world);
        break;
    }
    }
}

void Ganado::TorchFrame(World& world)
{
    switch (step)
    {
    case 0:
        // the torch swung at the player (0x84, its sound 0x8C), turned toward him for 10 frames
        SetMotion(world, 0x84, 0x85, 10, Plain);
        world.Sound(8, 0x8C, &place);
        m_timer = 10;
        m_attackHit = false;
        step = 1;
        [[fallthrough]];
    case 1:
    {
        std::uint8_t free = motion.keyOld.free;
        if (m_timer)
        {
            m_timer--;
            facing = Limit(facing + Muku(world.PlayerPlace(), facing, 0.09817477f));
        }
        if ((free & 1) && weapon.type == Torch && !m_attackHit && world.PlayerLife() > 0 && !world.PlayerHurtNow())
        {
            // em10TorchFrameAtkCk: the player in the flame's box (500 mm to either side, 3500 mm ahead, 500 below to 1500 over
            // its feet) is set on fire (plemDmFrame: his burning, its sound 0x8F and flames 0x28 on him); none of the room's
            // Ganados comes near for 30 frames. Not yet: his burning motion (0x29C), the partner's
            Vec3 v = Turned(Minus(world.PlayerPlace(), place), -facing);
            if (v[0] <= 500.0f && v[0] >= -500.0f && v[2] <= 3500.0f && v[2] >= 0.0f && v[1] <= 1500.0f && v[1] >= -500.0f)
            {
                m_attackHit = true;
                Vec3 player = world.PlayerPlace();
                world.Sound(8, 0x8F, &player);
                world.SetGroupWait(World::GroupWait::NotNear, 30);
                world.EffectOn(0x28, true);
                m_burn = 50;
            }
        }
        if (free & 2)
            world.EffectOn(0x23, false);       // the flame swung
        if (free & 0x20)
            world.Sound(8, 0x8D, &place);
        if (Move())
            AttackEnd(world);
        break;
    }
    }
}

// ---- weapons out of the hand -------------------------------------------------------------------------------------------

namespace
{
// fRand1_1: a random number from -1 to 1
float Rand11(World& world) { return static_cast<float>(world.Random() % 2001u) / 1000.0f - 1.0f; }
}  // namespace

void Ganado::WeaponFall(World& world)
{
    // cEm10::setWeaponFall: the weapon in hand let fall, but never the dynamite (it goes off where it is), the torch while the
    // Ganado has over 300 of its life, the chainsaw (it stops: C_Saw's own)
    if (weapon.type == 0 || weapon.type == Dynamite || weapon.type == Chainsaw || !WeaponPosed())
        return;
    if (weapon.type == Torch && hp > 300)
        return;
    world.Release(FallOf(weapon.type, WeaponMatrix()));
    weapon.type = 0;
}

bool Ganado::ThrowAxeCheck(World& world)
{
    // em10ThrowAxeCk: a hatchet, sickle or bucket in hand, its check once in 16 frames, no shared attack or throw wait, the player
    // within 45 degrees of its facing, from 4.5 to 7 m off, looking at it (within 22.5 degrees), half the time, nothing between:
    // ThrowAxe, and the shared waits
    if (weapon.type != Hatchet && weapon.type != Sickle && weapon.type != Bucket)
        return false;
    if ((m_frames & 0xF) != (m_setNumber & 0xF) || world.GroupWaitLeft(World::GroupWait::Attack) ||
        world.GroupWaitLeft(World::GroupWait::Throw) || m_playerAngle > 0.7853982f)
        return false;
    if (m_toPlayer2 < 20250000.0f || m_toPlayer2 > 49000000.0f)
        return false;
    Vec3 player = world.PlayerPlace();
    if (std::fabs(Limit(std::atan2(place[0] - player[0], place[2] - player[2]) - world.PlayerFacing())) > 0.3926991f)
        return false;
    if (Rnd(world.Random()) & 1)
        return false;
    Vec3 a = place, b = player;
    a[1] += 1500.0f;
    b[1] += 1500.0f;
    if (!world.LineClear(a, b))
        return false;
    Set(RThrowAxe);
    AttackLocks(world);
    return true;
}

bool Ganado::ThrowBombCheck(World& world)
{
    // em10ThrowBombCk: lit dynamite in hand (a thrower's), its check once in 16 frames, no shared wait, the player within 45
    // degrees of its facing, from 3.5 to 15 m off, facing it within 60 degrees, nothing between: ThrowBomb
    if (weapon.type != Dynamite || m_fuse == 0 || !DynamiteThrower)
        return false;
    if ((m_frames & 0xF) != (m_setNumber & 0xF) || world.GroupWaitLeft(World::GroupWait::Attack) ||
        world.GroupWaitLeft(World::GroupWait::Throw) || m_playerAngle > 0.7853982f)
        return false;
    if (m_toPlayer2 < 12250000.0f || m_toPlayer2 > 225000000.0f)
        return false;
    Vec3 player = world.PlayerPlace();
    if (std::fabs(Limit(std::atan2(place[0] - player[0], place[2] - player[2]) - world.PlayerFacing())) > 1.0471976f)
        return false;
    Vec3 a = place, b = player;
    a[1] += 1500.0f;
    b[1] += 1500.0f;
    if (!world.LineClear(a, b))
        return false;
    Set(RThrowBomb);
    AttackLocks(world);
    return true;
}

bool Ganado::IgnitionCheck(World& world)
{
    // em10IgnitionCk's dynamite: found the player, the fuse not lit, within 15 m (RE4's route length: here straight), a thrower
    // (or level with him or above): BombIgnition
    if (weapon.type != Dynamite || m_fuse != 0 || !(m_flags & 0x100) || !(m_flags & 1) || m_toPlayer2 >= 225000000.0f)
        return false;
    if (!DynamiteThrower && place[1] <= world.PlayerPlace()[1] - 500.0f)
        return false;
    Set(RBombIgnition);
    return true;
}

void Ganado::FuseBurns(World& world)
{
    // cEm10::move: the lit dynamite in hand ticks (8/0x95 every 6 frames) and, once the throw has started its count, burns down;
    // out in the hand, it goes off there: the Ganado killed by its own blast (Die_Bomb: here the blast's hit), the player and
    // the others within reach
    if (weapon.type != Dynamite || m_fuse == 0 || hp <= 0)
        return;
    if (m_fuse <= 999)
        m_fuse--;
    if (++m_fuseTicks % 6 == 0)
        world.Sound(8, 0x95, &place);
    if (m_fuse == 0)
    {
        weapon.type = 0;
        Vec3 at{place[0], place[1] + 1200.0f, place[2]};
        world.Effect(0x48, at);        // the thrown stick's blast set, for Die_Bomb's own (not yet)
        world.Sound(8, 0x96, &place);
        BombHitsPlayer(world, place, 6000.0f);
        world.Blast(place);
    }
}

void Ganado::ThrowAxe(World& world)
{
    switch (step)
    {
    case 0:
        // the throw (0x82 from its frame 16), turned toward the player for 10 frames. Not yet: its voice, the eye glow
        SetMotion(world, 0x82, 0x83, 10, Plain, 0x10);
        m_timer = 10;
        step = 1;
        [[fallthrough]];
    case 1:
        if (m_timer)
        {
            m_timer--;
            facing = Limit(facing + Muku(world.PlayerPlace(), facing, 0.09817477f));
        }
        if ((motion.keyOld.free & 1) && WeaponPosed())
        {
            // let go on its 1 key: about 350 mm a frame ahead, 75 up and 20 to the side, more up the steeper the player is above
            // it (700, 500 or 400 by how near), falling 15 a frame (Em10AtkTbl[5])
            Vec3 speed{Rand11(world) * 50.0f + 20.0f, Rand11(world) * 10.0f + 75.0f, Rand11(world) * 10.0f + 350.0f};
            Vec3 d = Minus(world.PlayerPlace(), place);
            float length = std::sqrt(d[0] * d[0] + d[2] * d[2]);
            float t = -std::atan2(d[1], length);
            speed[1] += std::sin(t) * (length < 1500.0f ? -700.0f : length < 3000.0f ? -500.0f : -400.0f);
            world.Release(ThrowOf(weapon.type, WeaponMatrix(), Turned(speed, facing), 15.0f));
            weapon.type = 0;
        }
        if (Move())
            WalkSet(world);
        break;
    }
}

void Ganado::BombIgnition(World& world)
{
    switch (step)
    {
    case 0:
        // the fuse lit (0x7E): on its 1 key, alight (its sound 8/0x94) and maybe thrown at once; at its end it runs at him (Dash).
        // Not yet: the fuse's sparks and smoke on the stick
        SetMotion(world, 0x7E, 0x7F, 10, Plain);
        step = 1;
        [[fallthrough]];
    case 1:
        if (Move())
            Set(RDash);
        else if ((motion.keyOld.free & 1) && m_fuse == 0)
        {
            m_fuse = FuseLit;
            world.Sound(8, 0x94, &place);
            ThrowBombCheck(world);
        }
        break;
    }
}

void Ganado::ThrowBomb(World& world)
{
    switch (step)
    {
    case 0:
        // the throw (0x82 from its frame 16), its fuse from now on burning down from at most 90 frames
        SetMotion(world, 0x82, 0x83, 10, Plain, 0x10);
        m_timer = 10;
        if (m_fuse > 90)
            m_fuse = 90;
        step = 1;
        [[fallthrough]];
    case 1:
        if (m_timer)
        {
            m_timer--;
            facing = Limit(facing + Muku(world.PlayerPlace(), facing, 0.09817477f));
        }
        if ((motion.keyOld.free & 1) && weapon.type == Dynamite && WeaponPosed())
        {
            // em10BombThrow: farther the farther he is (at least 4 m: speed forward a 45th of it, a 55th and a longer fuse when he
            // is over 1 m below, a 65th over 3 m), up 50, 20 to the side; its fuse 50 to 59 frames (60-74, 70-84)
            float d = std::max(4000.0f, std::sqrt(m_toPlayer2));
            int fuse = static_cast<int>(Rnd(world.Random()) % 10) + 50;
            float below = place[1] - world.PlayerPlace()[1];
            if (below > 3000.0f)
                d *= 0.015384615f, fuse = static_cast<int>(Rnd(world.Random()) % 15) + 70;
            else if (below > 1000.0f)
                d *= 0.018181818f, fuse = static_cast<int>(Rnd(world.Random()) % 15) + 60;
            else
                d *= 0.022222223f;
            Vec3 speed{Rand11(world) * 5.0f + 20.0f, Rand11(world) * 5.0f + 50.0f, Rand11(world) * 5.0f + d};
            world.Release(BombOf(WeaponMatrix(), Turned(speed, facing), fuse));
            m_fuse = 0;
            weapon.type = 0;
        }
        if (Move())
            WalkSet(world);
        break;
    }
}

// ---- the Plaga -----------------------------------------------------------------------------------------------------------

bool Ganado::ParasiteChange(World& world)
{
    // em10ChgParasiteCk: a carrier killed, not already headless, fewer than two Plagas out in the room, half the time: em10LostHead
    // (2), the head burst open (its sound 8/7, the bursts 3 and 6), its life 3000, the Plaga out of the neck 1, 31 or 61 frames on
    // (not with the chainsaw: its head goes as a plain kill's)
    if (!parasiteCarrier || hp > 0 || (m_flags & 0x80) || world.RoomCountOf(World::RoomCount::Parasites) >= 2)
        return false;
    if (type != 8 && Rnd(world.Random()) % 10 > 4)
        return false;
    if (weapon.type == Chainsaw)
        return false;
    world.Sound(8, 7, &place);
    m_flags |= 0x80;
    m_parasiteWait = static_cast<int>(Rnd(world.Random()) % 3) * 30 + 1;
    hp = 3000;
    headLost = true;
    m_headSound = true;
    world.EffectOn(3, false);
    world.EffectOn(6, false);
    return true;
}

void Ganado::GrowParasite(World& world)
{
    // em10SetParasite: alive, its set 8, an em25 Plaga out of its neck (em10SearchParasite: setParent on part 3). Without one,
    // RE4 grows the Ganado's own (pCore, em10's archive's): not yet, the Ganado then dies
    if (hp <= 0)
        return;
    world.EffectOn(8, false);
    m_parasite = world.GrowParasite(*this);
    if (m_parasite == 0)
    {
        hp = 0;
        SetIn(3, XNormal);
    }
}

bool Ganado::ParasiteAttackCheck(World& world)
{
    // em10ParasiteAtkCk: its Plaga able to, no wait, the player within 3.5 m (1.3 m while the spit's wait runs), within 1500 mm of
    // its height and 45 degrees of its facing, nothing between: ParasiteAtk, and the shared waits
    Plaga* plaga = world.ParasiteOf(m_parasite);
    if (plaga == nullptr || m_attackWait != 0 || !plaga->AttackEnabled() || !(m_flags & 1))
        return false;
    float reach = m_poisonWait ? 1690000.0f : 12250000.0f;
    Vec3 player = world.PlayerPlace();
    if (m_toPlayer2 > reach || std::fabs(place[1] - player[1]) > 1500.0f || m_playerAngle > 0.7853982f)
        return false;
    if (!world.LineClear({place[0], place[1] + 1500.0f, place[2]}, {player[0], player[1] + 1500.0f, player[2]}))
        return false;
    Set(RParasiteAttack);
    AttackLocks(world);
    return true;
}

void Ganado::ParasiteAttack(World& world)
{
    switch (step)
    {
    case 0:
        // within 1.6 m its Plaga bites, else it spits (then not again for 300 to 599 frames); the body's 0x28E from its frame 30
        if (Plaga* plaga = world.ParasiteOf(m_parasite))
        {
            if (m_toPlayer2 < 2560000.0f)
                plaga->SetAttack();
            else
            {
                plaga->SetPoison();
                m_poisonWait = static_cast<int>(Rnd(world.Random()) % 300) + 300;
            }
        }
        SetMotion(world, 0x28E, NoSequence, 10, Plain, world.ParasiteOf(m_parasite) ? 0x1E : 0);
        m_attackHit = false;
        WeaponFall(world);
        step = 1;
        [[fallthrough]];
    case 1:
        if (Plaga* plaga = world.ParasiteOf(m_parasite); plaga && plaga->AttackHit())
            m_attackHit = true;
        if (Move())
            AttackEnd(world);
        break;
    }
}

void Ganado::ParasiteGoOut(World& world)
{
    // em10ParasiteGoOut: its Plaga, given 1000 of life, leaves it (landing as it was knocked down with it, or not)
    if (Plaga* plaga = world.ParasiteOf(m_parasite))
    {
        plaga->hp = 1000;
        plaga->GoOut((m_flags & 0x20) != 0);
    }
    m_parasite = 0;
}

// ---- the dash -----------------------------------------------------------------------------------------------------------

bool Ganado::PlayerLooksAt(World& world, float limit)
{
    Vec3 player = world.PlayerPlace();
    return std::fabs(Limit(std::atan2(place[0] - player[0], place[2] - player[2]) - world.PlayerFacing())) < limit;
}

bool Ganado::DashCheck(World& world)
{
    // em10DashCk: lit dynamite always runs; else (above rank 1) the player more than 3.5 m off (2 m over rank 6), its wait out,
    // him looking at it within 22.5 degrees (up to rank 6), and no more than one other Ganado near him already (rank 4 to 6)
    if (weapon.type == Dynamite && m_fuse)
    {
        Set(RDash);
        return true;
    }
    int level = world.GameLevel();
    if (level <= 1 || m_toPlayer2 < (level > 6 ? 4000000.0f : 12250000.0f) || m_dashWait || !(m_flags & 1))
        return false;
    if (level <= 6 && !PlayerLooksAt(world, 0.3926991f))
        return false;
    int most = level > 9 ? 6 : level > 6 ? 3 : level > 3 ? 1 : 0;
    if (world.OtherGanadosNearPlayer(*this, 3500.0f) > most)
        return false;
    Set(RDash);
    return true;
}

void Ganado::Dash(World& world)
{
    // Dash: running at the player (Be_flg 0x40, not with the chainsaw), for 5 to 7 runs of its motion (or the walls holding it
    // 60 frames), or until within 2.5 m (5 m at rank 3 and under); its attacks checked as it runs; turning round when he's behind
    if (weapon.type != Chainsaw)
        m_flags |= 0x40;
    switch (step)
    {
    case 0:
    {
        // em10SetDashMotion: the run by what it holds (the chainsaw's 0xF1, the pitchfork's 0x151, the torch's and the dynamite's
        // 0xDE, else 0xAE), one of five sequences after each by its set number
        int base = weapon.type == Chainsaw ? 0xF1 : weapon.type == Pitchfork ? 0x151 : (weapon.type == Torch || weapon.type == Dynamite) ? 0xDE : 0xAE;
        SetMotion(world, base, base + 1 + static_cast<int>(m_walkStyle), 5, Looping);
        m_timer = static_cast<int>(Rnd(world.Random()) % 3) + 5;
        m_dashWait = static_cast<int>(Rnd(world.Random()) % 150) + 150;
        step = 1;
        [[fallthrough]];
    }
    case 1:
    {
        facing = Limit(facing + Muku(world.PlayerPlace(), facing, 0.19634955f));
        bool ended = Move() != 0 || m_looped;
        if (world.PlayerLife() <= 0)
        {
            Set(RStay);
            break;
        }
        if (AttackCheck(world))
            break;
        if (m_goAngle > 1.9634955f)
        {
            Set(RTurn180);
            break;
        }
        if ((ended || m_blocked > 60) && --m_timer <= 0)
        {
            Set(RWalk);
            break;
        }
        float near = world.GameLevel() <= 3 ? 5000.0f : 2500.0f;
        if (m_toPlayer2 < near * near && m_timer)
            Set(RWalk);
        break;
    }
    }
}

void Ganado::DashCatch(World& world)
{
    switch (step)
    {
    case 0:
        // the running lunge (0x8E), turned toward him for 15 frames; missed, not again for 300 to 599 frames. Not yet: its voice
        SetMotion(world, 0x8E, 0x8F, 10, Plain);
        m_timer = 15;
        step = 1;
        [[fallthrough]];
    case 1:
        if (m_timer)
        {
            m_timer--;
            facing = Limit(facing + Muku(world.PlayerPlace(), facing, 0.19634955f));
        }
        if (Move())
        {
            m_jumpCatchWait = static_cast<int>(Rnd(world.Random()) % 300) + 300;
            WalkSet(world);
        }
        break;
    }
}

// ---- the chainsaw -----------------------------------------------------------------------------------------------------

void Ganado::Stay(World& world)
{
    // Stay: the player dead, it stands its ground (the idle)
    if (step == 0)
    {
        SetMotion(world, WaitMotion(), NoSequence, 10, Looping);
        step = 1;
    }
    Move();
}

void Ganado::SawStart(World& world)
{
    switch (step)
    {
    case 0:
        SetMotion(world, 0xE7, 0xE8, 10, Plain);
        m_timer = 30;
        step = 1;
        [[fallthrough]];
    case 1:
        if ((motion.keyOld.free & 4) && !(m_flags & SawRunning))
        {
            m_flags |= SawRunning;     // the saw runs (SndCall(6, 0x4C); its effect: not yet)
            world.Sound(6, 0x4C, &place);
        }
        if (m_timer)
            m_timer--;
        if (Move())
            WalkSet(world);
        else if ((motion.keyOld.free & 1) && m_goAngle > 1.9634955f)
            Set(RTurn180);
        break;
    }
}

bool Ganado::SawAttackCheck(World& world)
{
    // em10CsawAtkCk: running at the player in front within 1.5 m (4 m when he runs at it), level with it, nothing between;
    // the swing (C_SawAtk) three times in ten, else the overhead critical (C_SawCriAtk; the US disc: eff_country not 0)
    if (weapon.type != Chainsaw || m_attackWait != 0 || !(m_flags & 1))
        return false;
    if (m_playerAngle > 0.7853982f || std::fabs(place[1] - world.PlayerPlace()[1]) > 500.0f)
        return false;
    if (m_toPlayer2 > 2250000.0f && (!world.PlayerRunning() || m_toPlayer2 > 16000000.0f))
        return false;
    Vec3 a = place, b = world.PlayerPlace();
    a[1] += 1500.0f;
    b[1] += 1500.0f;
    if (!world.LineClear(a, b))
        return false;
    Set(Rnd(world.Random()) % 100 <= 29 ? RSawAttack : RSawCriticalAttack);
    return true;
}



effects::Mtx Ganado::WeaponMatrix() const
{
    // the hand's matrix (model space), the weapon on it moved and turned as em10WeaponSet hangs it (RotMatrix: Rz * Ry * Rx),
    // then the Ganado's facing and place
    const Mat4& hand = pose[static_cast<std::size_t>(weapon.bone)];
    effects::Mtx h{};
    for (int r = 0; r < 3; r++)
        for (int k = 0; k < 4; k++)
            h[r][k] = hand[r][k];
    effects::Mtx grip = effects::RotMatrix(weapon.turn);
    for (int r = 0; r < 3; r++)
        grip[r][3] = weapon.offset[r];
    effects::Mtx room = effects::RotMatrix({0.0f, facing, 0.0f});
    for (int r = 0; r < 3; r++)
        room[r][3] = place[r];
    return effects::Concat(room, effects::Concat(h, grip));
}

Vec3 Ganado::WeaponPoint(float z) const { return effects::Apply(WeaponMatrix(), {0.0f, 0.0f, z}); }

bool Ganado::WeaponPosed() const { return weapon.type != 0 && pose.size() > static_cast<std::size_t>(weapon.bone); }

bool Ganado::SawHitCheck(World& world)
{
    // em10CsawHitCk on the swing's hit frames: the blade (from 500 ahead of the saw's origin to 1000 behind it, then from its
    // origin, then from 200 behind) swept by Em10AtkTbl[12]'s 500 mm sphere against the player (PlayerInSweep), not hurt
    // already, nothing between; a catch leaves him 1 life (the kill is the catch's)
    if (!(motion.keyOld.free & 1) || !WeaponPosed())
        return false;
    if (world.PlayerHurtNow() || world.PlayerLife() <= 0)
        return false;
    Vec3 player = world.PlayerPlace();
    for (float from : {500.0f, 0.0f, -200.0f})
    {
        Vec3 a = WeaponPoint(from), b = WeaponPoint(-1000.0f);
        if (PlayerInSweep(a, b, 500.0f, player) && world.LineClear(Vec3{player[0], player[1] + 1000.0f, player[2]}, a))
        {
            world.SetPlayerLife(1);
            return true;
        }
    }
    return false;
}

void Ganado::SawAttack(World& world, bool critical)
{
    switch (step)
    {
    case 0:
        // the swing (0xE9, from its frame 30) or the overhead critical (0xEB); the saw's roar (not yet)
        if (critical)
            SetMotion(world, 0xEB, 0xEC, 10, Plain);
        else
            SetMotion(world, 0xE9, 0xEA, 10, Plain, 0x1E);
        m_timer = 5;
        world.StopSound(m_sawSound);
        m_sawSound = world.Sound(6, 0x50, &place);   // the saw revved, and its roar
        world.Sound(6, 0x3D, &place);
        step = 1;
        [[fallthrough]];
    case 1:
        if (m_timer)
        {
            m_timer--;
            facing = Limit(facing + Muku(world.PlayerPlace(), facing, 0.09817477f));
        }
        if (Move())
            WalkSet(world);
        break;
    }
}

void Ganado::SawHit(World& world)
{
    m_flags |= 0x800;
    switch (step)
    {
    case 0:
        // the saw in his neck: 19 then 41 frames to mash his way out (over 30 presses), else he dies
        if (world.PlayerIsAda())
            HoldPlayer(world, 0.0f, 8.56f, 520.49f, World::HeldMotion::SawStruggle);
        else
            HoldPlayer(world, 0.0f, -15.17f, 853.48f, World::HeldMotion::SawStruggle);
        SetMotion(world, 0xFB, NoSequence, 5, Plain);
        world.StopSound(m_sawSound);
        m_sawSound = world.Sound(6, 0x4F, &place);   // into his neck
        m_timer = 19;
        m_timer2 = 41;
        step = 1;
        [[fallthrough]];
    case 1:
    {
        if (m_timer)
            m_timer--;
        else if (m_timer2)
            m_timer2--;
        else
            world.SetPlayerLife(0);
        if (world.PlayerLife() <= 0)
        {
            world.StopSound(m_sawSound);
            m_sawSound = world.Sound(6, 0x54, &place);
            step = 4;
            SawHit(world);
            return;
        }
        if (CatchMove(world) || world.MashCount() > 30)
        {
            world.StopSound(m_sawSound);
            m_sawSound = world.Sound(6, 0x54, &place);
            step = 2;
        }
        break;
    }
    case 2:
        SetMotion(world, 0xFE, 0xFF, 5, Plain);
        world.HoldPlayer(World::HeldMotion::SawBreakFree);
        step = 3;
        [[fallthrough]];
    case 3:
        m_flags &= ~0x800u;
        if (Move())
        {
            world.ReleasePlayer();
            int level = world.GameLevel();
            m_attackWait = level <= 1 ? 90 : level <= 3 ? 45 : 15;
            WalkSet(world);
        }
        break;
    case 4:
        // he dies: the saw through his neck, his head off 15 frames into his death
        SetMotion(world, 0xFD, NoSequence, 5, Plain);
        world.HoldPlayer(World::HeldMotion::SawDeath);
        m_timer = 30;
        m_timer3 = 15;
        step = 5;
        [[fallthrough]];
    case 5:
        if (m_timer)
            m_timer--;
        else
            m_flags &= ~0x800u;
        if (m_timer3 && --m_timer3 == 0)
            world.PlayerHeadLost();
        if (Move())
        {
            world.ReleasePlayer();
            Set(RStay);
        }
        break;
    }
}

void Ganado::SawCriticalHit(World& world)
{
    m_flags |= 0x800;
    switch (step)
    {
    case 0:
        // the overhead critical: his head off at once, no escape
        SetMotion(world, 0x100, NoSequence, 5, Plain);
        HoldPlayer(world, 0.0f, 24.27f, 805.87f, World::HeldMotion::SawDecapitated);
        world.StopSound(m_sawSound);
        m_sawSound = world.Sound(6, 0x4F, &place);
        m_timer = 18;
        step = 1;
        [[fallthrough]];
    case 1:
        if (m_timer && --m_timer == 0)
        {
            world.SetPlayerLife(0);
            world.PlayerHeadLost();
            world.StopSound(m_sawSound);
            m_sawSound = world.Sound(6, 0x54, &place);
        }
        if (CatchMove(world))
        {
            world.ReleasePlayer();
            Set(RStay);
        }
        break;
    }
}
}  // namespace re4
