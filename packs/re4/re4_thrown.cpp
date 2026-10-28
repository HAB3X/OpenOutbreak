// A Ganado's weapon out of its hand (re4_thrown.h). The numbers are emwep.cpp's and em10.cpp's (em10WepSeEffSet's sounds)
#include "re4_thrown.h"

#include "re4_world.h"

#include <algorithm>
#include <cmath>

namespace re4
{
namespace
{
namespace fx = effects;
constexpr float HalfPi = 1.5707964f;
constexpr int Dynamite = 9, Pitchfork = 1, Torch = 7;
constexpr float HitRadius = 250.0f;    // Em10AtkTbl[5], the thrown weapons' attack: 250 mm round, 380
constexpr int HitPower = 380;
constexpr int RestFrames = 90, FadeFrames = 30;   // LostWait's 90 frames lying still; then its fade (its length not read: 30)

fx::Mtx RotY(float a) { return fx::RotMatrix({0.0f, a, 0.0f}); }

// PSMTXRotAxisRad: a turn of `a` about the unit axis `u`
fx::Mtx RotAxis(const Vec3& u, float a)
{
    float c = std::cos(a), s = std::sin(a), t = 1.0f - c;
    fx::Mtx m{};
    m[0] = {t * u[0] * u[0] + c, t * u[0] * u[1] - s * u[2], t * u[0] * u[2] + s * u[1], 0.0f};
    m[1] = {t * u[0] * u[1] + s * u[2], t * u[1] * u[1] + c, t * u[1] * u[2] - s * u[0], 0.0f};
    m[2] = {t * u[0] * u[2] - s * u[1], t * u[1] * u[2] + s * u[0], t * u[2] * u[2] + c, 0.0f};
    return m;
}

void Placed(fx::Mtx& m, const Vec3& place)
{
    for (int r = 0; r < 3; r++)
        m[r][3] = place[r];
}

// The tumble of emWep_R1_Throw and _BombThrow: turned `angle` about the level axis across the way it went this frame
void Tumble(Thrown& t, float angle)
{
    float dx = t.place[0] - t.before[0], dz = t.place[2] - t.before[2];
    float heading = std::atan2(dx, dz);
    // up x forward, forward level: the axis is level and square to the heading (acos(up . forward) is a quarter turn)
    Vec3 axis{std::cos(heading), 0.0f, -std::sin(heading)};
    fx::Mtx turned = fx::Concat(RotAxis(axis, angle), t.matrix);
    t.matrix = turned;
    Placed(t.matrix, t.place);
}

// em10WepSeEffSet's fall sound: the pitchfork's 0x41, the torch's 0x43, the rest 0x40
int FallSound(int type) { return type == Pitchfork ? 0x41 : type == Torch ? 0x43 : 0x40; }

void StartFall(Thrown& t)
{
    t.kind = Thrown::Kind::Fall;
    t.speed = {0.0f, 0.0f, 0.0f};
    t.gravity = 20.0f;          // setFall(0, 0, 20.0f)
}

bool Below(World& world, const Thrown& t, float& floor)
{
    return world.FloorHeight({t.place[0], t.before[1], t.place[2]}, floor) && t.place[1] < floor;
}

void Lie(World& world, Thrown& t, float floor)
{
    // on the floor, flat (the long axis, +z, level along the way it pointed), still; its fall's sound
    float heading = std::atan2(t.matrix[0][2], t.matrix[2][2]);
    t.place[1] = floor;
    t.matrix = RotY(heading);
    Placed(t.matrix, t.place);
    world.Sound(8, FallSound(t.type), &t.place);
    t.kind = Thrown::Kind::Rest;
    t.timer = RestFrames + FadeFrames;
}
}  // namespace

Thrown ThrowOf(int type, const fx::Mtx& held, const Vec3& speed, float gravity)
{
    // setThrow: turned to fly along the throw, on its side (Rz of a quarter turn), from where the hand held it
    Thrown t;
    t.kind = Thrown::Kind::Throw;
    t.type = type;
    t.speed = speed;
    t.gravity = gravity;
    t.place = {held[0][3], held[1][3], held[2][3]};
    t.before = t.place;
    t.matrix = fx::Concat(RotY(std::atan2(speed[0], speed[2])), fx::RotMatrix({0.0f, 0.0f, HalfPi}));
    Placed(t.matrix, t.place);
    return t;
}

Thrown BombOf(const fx::Mtx& held, const Vec3& speed, int fuse)
{
    Thrown t = ThrowOf(Dynamite, held, speed, 15.0f);
    t.kind = Thrown::Kind::Bomb;
    t.fuse = fuse;
    t.bounced = false;
    return t;
}

Thrown FallOf(int type, const fx::Mtx& held)
{
    Thrown t;
    t.type = type;
    t.matrix = held;
    t.place = {held[0][3], held[1][3], held[2][3]};
    t.before = t.place;
    StartFall(t);
    return t;
}

Thrown SpitOf(const Vec3& from, const Vec3& speed, int module)
{
    Thrown t;
    t.kind = Thrown::Kind::Spit;
    t.type = Spat;
    t.module = module;
    t.place = t.before = from;
    t.speed = speed;
    t.gravity = 10.0f;
    t.timer = 30;
    t.matrix = fx::Identity();
    Placed(t.matrix, t.place);
    return t;
}

bool BombHitsPlayer(World& world, const Vec3& at, float radius)
{
    if (world.PlayerLife() <= 0 || world.PlayerHurtNow())
        return false;
    Vec3 player = world.PlayerPlace();
    Vec3 hips{player[0], player[1] + 1000.0f, player[2]};      // his part 0 (Outbreak's characters: their hips about 1 m up)
    float dx = at[0] - hips[0], dy = at[1] - hips[1], dz = at[2] - hips[2];
    float d2 = dx * dx + dy * dy + dz * dz;
    if (d2 > 36000000.0f || d2 > (radius + 300.0f) * (radius + 300.0f) || d2 > 2500.0f * 2500.0f)
        return false;
    if (!world.LineClear(hips, at))
        return false;
    LifeDown(world, 1200, world.PlayerLife() >= 501);
    return true;
}

bool Step(Thrown& t, World& world)
{
    switch (t.kind)
    {
    case Thrown::Kind::Throw:
    {
        // emWep_R1_Throw: its sound every 4 frames (seThrow: 8/0x45); falls by its gravity; a wall drops it, the player hit (the
        // thrown weapons' attack, Em10AtkTbl[5]) is hurt and bloodied and it drops; it tumbles a fifth of a turn a frame
        if (t.timer)
            t.timer--;
        else
        {
            t.timer = 4;
            world.Sound(8, 0x45, &t.place);
        }
        t.before = t.place;
        t.speed[1] -= t.gravity;
        for (int k = 0; k < 3; k++)
            t.place[k] += t.speed[k];
        float floor;
        if (!world.LineClear(t.before, t.place) || Below(world, t, floor))
        {
            t.place = t.before;
            StartFall(t);
        }
        else if (world.PlayerLife() > 0 && !world.PlayerHurtNow() && PlayerInSweep(t.before, t.place, HitRadius, world.PlayerPlace()))
        {
            Vec3 player = world.PlayerPlace();
            if (world.LineClear({player[0], player[1] + 1000.0f, player[2]}, t.place))
            {
                LifeDown(world, HitPower, false);
                world.Sound(8, 0xB, &t.place);            // seHit
                world.Effect(0xB, t.place);               // EmPlBloodSet2 with effHit (0x10, 0xB)
                world.SetGroupWait(World::GroupWait::Attack, 0x1E);
                world.SetGroupWait(World::GroupWait::Throw, 0x78);
                StartFall(t);
            }
        }
        if (t.kind == Thrown::Kind::Throw)
            Tumble(t, 0.62831855f);
        Placed(t.matrix, t.place);
        return true;
    }
    case Thrown::Kind::Bomb:
    {
        // emWep_R1_BombThrow: its fuse ticking (8/0x95 every 6 frames); blown up when the fuse is out (the blast 0x48, its sound
        // 8/0x96, the player and the Ganados in its reach); else falling (15 a frame), bouncing at half its speed off the floor
        // and the walls (RE4's EatMgr.adjust reflects it about the surface: here the floor's up, a wall's way back), tumbling
        // by its speed
        if (t.ticks++ % 6 == 0)
            world.Sound(8, 0x95, &t.place);
        if (t.fuse)
            t.fuse--;
        if (t.fuse == 0)
        {
            world.Effect(0x48, t.place);
            world.Sound(8, 0x96, &t.place);
            Vec3 at{t.place[0], t.place[1] + 1200.0f, t.place[2]};
            BombHitsPlayer(world, at, 5000.0f);
            world.Blast(at);
            t.kind = Thrown::Kind::Gone;
            return false;
        }
        t.before = t.place;
        t.speed[1] -= 15.0f;
        for (int k = 0; k < 3; k++)
            t.place[k] += t.speed[k];
        bool bounced = false;
        float floor;
        if (Below(world, t, floor))
        {
            t.place[1] = floor;
            t.speed[1] = -t.speed[1];
            bounced = true;
        }
        if (!world.LineClear(t.before, t.place))
        {
            t.place = {t.before[0], t.place[1], t.before[2]};
            t.speed[0] = -t.speed[0];
            t.speed[2] = -t.speed[2];
            bounced = true;
        }
        if (bounced)
        {
            for (float& v : t.speed)
                v *= 0.5f;
            t.bounced = true;      // (its first bounce's sound is the room bank's SndCall(5, 6): not in our banks)
        }
        float speed = std::min(200.0f, std::sqrt(t.speed[0] * t.speed[0] + t.speed[1] * t.speed[1] + t.speed[2] * t.speed[2]));
        if (t.place[0] != t.before[0] || t.place[2] != t.before[2])
            Tumble(t, speed * 0.005f * 0.62831855f);
        Placed(t.matrix, t.place);
        return true;
    }
    case Thrown::Kind::Fall:
    {
        t.before = t.place;
        t.speed[1] -= t.gravity;
        t.place[1] += t.speed[1];
        float floor;
        if (Below(world, t, floor))
            Lie(world, t, floor);
        else if (!world.FloorHeight({t.place[0], t.before[1], t.place[2]}, floor) && t.place[1] < t.before[1] - 5000.0f)
            t.kind = Thrown::Kind::Gone;       // no floor under it: lost
        Placed(t.matrix, t.place);
        return t.kind != Thrown::Kind::Gone;
    }
    case Thrown::Kind::Spit:
    {
        // obj08: its life out (the break set, em25's 8), the room struck (on a floor the landing set 7, else 8), or the player
        // (em25_poison_atk: 500 mm round, 800; the hit set 9 and the impact sound 8/0x1F). The Novistador's (em2dSetPoison's
        // SetObj08Est and SetObj08Se, em2d_poison_atk): EFF_EM2D's 0xB, 0xA and 0x1D, 500, its sound 0x18
        struct Poison
        {
            int owner, gone, floor, hit, power, sound;
        };
        const Poison poison = t.module == 0x2D ? Poison{37, 0xB, 0xA, 0x1D, 500, 0x18} : Poison{29, 8, 7, 9, 800, 0x1F};
        if (t.timer == 0 || --t.timer == 0)
        {
            world.EffectOf(poison.owner, poison.gone, t.place);
            return false;
        }
        t.before = t.place;
        t.speed[1] -= t.gravity;
        for (int k = 0; k < 3; k++)
            t.place[k] += t.speed[k];
        float floor;
        if (Below(world, t, floor) || !world.LineClear(t.before, t.place))
        {
            world.EffectOf(poison.owner, Below(world, t, floor) ? poison.floor : poison.gone, t.before);
            world.Sound(8, poison.sound, &t.before);
            return false;
        }
        Vec3 player = world.PlayerPlace();
        if (world.PlayerLife() > 0 && !world.PlayerHurtNow() && PlayerInSweep(t.before, t.place, 500.0f, player) &&
            world.LineClear({player[0], player[1] + 1000.0f, player[2]}, t.place))
        {
            LifeDown(world, poison.power, false);
            world.EffectOf(poison.owner, poison.hit, t.place);
            world.Sound(8, poison.sound, &t.place);
            return false;
        }
        Placed(t.matrix, t.place);
        return true;
    }
    case Thrown::Kind::Rest:
        if (t.timer)
            t.timer--;
        t.fade = std::min(1.0f, static_cast<float>(t.timer) / static_cast<float>(FadeFrames));
        if (t.timer == 0)
            t.kind = Thrown::Kind::Gone;
        return t.kind != Thrown::Kind::Gone;
    case Thrown::Kind::Gone:
        break;
    }
    return false;
}
}  // namespace re4
