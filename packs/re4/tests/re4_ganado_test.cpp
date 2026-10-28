// The RE4 pack's Ganado (packs/re4/re4_ganado.h): the geometry of its door and window checks against em10.cpp's numbers, and
// the sequence keys its routines read (packs/re4/re4_motion_player.h) as the PS2's em10.dat lays them out
#include "../re4_ganado.h"
#include "../re4_regenerador.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
int g_failures = 0;

void Check(bool ok, const char* what)
{
    if (!ok)
    {
        std::printf("FAIL: %s\n", what);
        g_failures++;
    }
}

constexpr float Pi = 3.14159265f, HalfPi = 1.5707964f;

void SequenceKeys()
{
    // em10.dat's 0x87 (the grab), its key 24: the free bits (2, the catch frame), the sound (1: number 0), the frame (24 in 64ths)
    std::vector<std::uint8_t> bytes = {1, 0, 0, 0, 2, 1, 0x00, 0x06};
    re4::Sequence sequence;
    std::string error;
    Check(sequence.Parse(bytes, error), "a one-key sequence parses");
    Check(sequence.keys.size() == 1 && sequence.keys[0].free == 2, "the key's free bits are its first byte");
    Check(sequence.keys.size() == 1 && sequence.keys[0].sound == 1, "the key's sound is its second byte");
    Check(sequence.keys.size() == 1 && sequence.keys[0].frame == 24 * 64, "the key's frame is its last two bytes");
}

void DoorAhead()
{
    // a door hinged at the origin, facing +z: its leaf runs to x -1300, its middle (base_mat) at x -650
    re4::GanadoDoor door{.object = 1, .hinge = {0, 0, 0}, .facing = 0, .closed = true};
    Check(re4::DoorAhead({-650, 0, -500}, 0, door), "in front of its middle on its -z side, facing along it: at the door");
    Check(re4::DoorAhead({-650, 0, 500}, Pi, door), "the same on its +z side facing back");
    Check(!re4::DoorAhead({-650, 0, 500}, 0, door), "past it, facing away: not at it");
    Check(!re4::DoorAhead({-650, 0, -900}, 0, door), "more than 800 mm in front: not at it");
    Check(!re4::DoorAhead({300, 0, -500}, 0, door), "beyond its hinge's end of the leaf by more than its half width: not at it");
    Check(re4::DoorAhead({-1250, 0, -500}, 0, door), "near its far end: at it");
    Check(!re4::DoorAhead({-650, 0, -500}, HalfPi, door), "facing across it: not at it");
    Check(re4::DoorAhead({-650, 0, -500}, 0.7f, door), "facing within 45 degrees of its axis: at it");
    Check(!re4::DoorAhead({-650, 600, -500}, 0, door), "600 mm above it: not at it");
}

void DoorBlows()
{
    re4::GanadoDoor door{.object = 1, .hinge = {0, 0, 0}, .facing = 0, .closed = true};
    Check(re4::DoorInBlow({-650, 0, -700}, 0, door), "the leaf 700 mm ahead: the blow lands");
    Check(!re4::DoorInBlow({-650, 0, -700}, Pi, door), "the leaf behind it: the blow misses");
    Check(!re4::DoorInBlow({-650, 0, -1600}, 0, door), "the leaf 1600 mm ahead: the blow misses");
    Check(re4::DoorStillBefore({-650, 0, -500}, 0, door), "a closed door before it still stands");
    door.closed = false;
    Check(!re4::DoorStillBefore({-650, 0, -500}, 0, door), "an open one doesn't");
}

void Windows()
{
    // a window 1000 mm up at the origin, facing +z
    re4::GanadoWindow window{.object = 2, .middle = {0, 1000, 0}, .facing = 0, .passable = true};
    float across = -1;
    Check(re4::WindowAhead({0, 0, -400}, 0, window, across) && across == 0, "400 mm before it, facing it: through it along +z");
    Check(re4::WindowAhead({0, 0, 400}, Pi, window, across) && std::fabs(std::fabs(across) - Pi) < 1e-4f,
          "the same from its +z side: through it along -z");
    Check(!re4::WindowAhead({0, 0, -1500}, 0, window, across), "1500 mm before it: the point ahead hasn't crossed it");
    Check(!re4::WindowAhead({700, 0, -400}, 0, window, across), "700 mm to its side: the point ahead is out of its field");
    Check(!re4::WindowAhead({0, 0, -400}, Pi, window, across), "facing away from it: not through it");
}
void PlayerSweep()
{
    // the player at the origin: his body from 200 to 1700 mm up, 250 mm round
    Check(re4::PlayerInSweep({600, 1000, -500}, {600, 1000, 500}, 400, {0, 0, 0}), "a 400 mm sphere passing 600 mm off his middle: met");
    Check(!re4::PlayerInSweep({700, 1000, -500}, {700, 1000, 500}, 400, {0, 0, 0}), "the same 700 mm off: missed");
    Check(!re4::PlayerInSweep({0, -800, 0}, {0, -400, 0}, 250, {0, 0, 0}), "600 mm under his body's low end: missed");
    Check(re4::PlayerInSweep({0, 1900, 0}, {0, 1900, 0}, 250, {0, 0, 0}), "a still sphere just over his head: met");
}
// A room with a floor at 0 and no walls, the player standing at `player` with `life` (RE4's points), rank 5; what's done noted
class Room : public re4::World
{
public:
    re4::Vec3 player{0, 0, 0};
    int life = 1200, blasts = 0;
    re4::Vec3 PlayerPlace() override { return player; }
    float PlayerFacing() override { return 0; }
    int PlayerLife() override { return life; }
    bool PlayerHurtNow() override { return false; }
    bool PlayerRunning() override { return false; }
    bool PlayerFired() override { return false; }
    bool LineClear(const re4::Vec3&, const re4::Vec3&) override { return true; }
    bool SceneryHit(const re4::Vec3&, const re4::Vec3&, re4::Vec3&, re4::Vec3&) override { return false; }
    std::uint32_t Random() override { return 1; }
    int GameLevel() override { return 5; }
    bool OtherGanadoNear(const re4::Ganado&, float) override { return false; }
    bool OtherGanadoFinding(const re4::Ganado&) override { return false; }
    int OtherGanadosNearPlayer(const re4::Ganado&, float) override { return 0; }
    const re4::Motion* MotionOf(int) override { return nullptr; }
    const re4::Sequence* SequenceOf(int) override { return nullptr; }
    const std::vector<re4::Bone>* ObjectBones(int) override { return nullptr; }
    void HoldPlayer(HeldMotion) override {}
    void MovePlayer(const re4::Vec3&, float) override {}
    void ReleasePlayer() override {}
    void BreakHold() override {}
    bool PlayerHeld() override { return false; }
    bool PlayerIsAda() override { return false; }
    int MashCount() override { return 0; }
    void HurtPlayer(int points) override { life -= points; }
    void SetPlayerLife(int points) override { life = points; }
    void PlayerHeadLost() override {}
    std::uint32_t Sound(int, int, const re4::Vec3*) override { return 0; }
    void StopSound(std::uint32_t) override {}
    std::uint32_t RoomSound(int, int, int, const re4::Vec3*) override { return 0; }
    int Doors(re4::GanadoDoor*, int) override { return 0; }
    int Windows(re4::GanadoWindow*, int) override { return 0; }
    void OpenDoor(int, const re4::Vec3&) override {}
    void ShockDoor(int, const re4::Vec3&) override {}
    bool FloorHeight(const re4::Vec3&, float& height) override
    {
        height = 0;
        return true;
    }
    bool OtherGanadoBashing(const re4::Ganado&) override { return false; }
    void ThroughWindow(int) override {}
    int GroupWaitLeft(GroupWait) override { return 0; }
    void SetGroupWait(GroupWait, int) override {}
    void Effect(int, const re4::Vec3&) override {}
    void EffectOn(int, bool) override {}
    void Release(const re4::Thrown&) override {}
    void Blast(const re4::Vec3&) override { blasts++; }
    void EffectOf(int, int, const re4::Vec3&) override {}
    int GrowParasite(const re4::Enemy&) override { return 0; }
    re4::Plaga* ParasiteOf(int) override { return nullptr; }
    bool ThermalScope() override { return false; }
    int RoomCountOf(RoomCount) override { return 0; }
    void AddRoomCount(RoomCount, int) override {}
    int Kin(const re4::Enemy&, const re4::Enemy**, int) override { return 0; }
    int Near(const re4::Enemy&, float, re4::Enemy**, int) override { return 0; }
    void DropItem(int, int, const re4::Vec3&) override {}
};

re4::effects::Mtx HeldAt(float x, float y, float z)
{
    re4::effects::Mtx m = re4::effects::Identity();
    m[0][3] = x, m[1][3] = y, m[2][3] = z;
    return m;
}

void Thrown()
{
    // a hatchet thrown along +z at 1500 mm up, 350 a frame, falling 15 a frame: it reaches the player 3 m off and hurts him 380
    {
        Room room;
        room.player = {0, 0, 3000};
        re4::Thrown t = re4::ThrowOf(2, HeldAt(0, 1500, 0), {0, 75, 350}, 15.0f);
        for (int f = 0; f < 30 && t.kind == re4::Thrown::Kind::Throw; f++)
            re4::Step(t, room);
        Check(room.life == 1200 - 380, "a thrown hatchet meeting the player takes 380 of his life (rank 5)");
        Check(t.kind == re4::Thrown::Kind::Fall, "and drops");
    }
    // the same with nobody in its way: it comes down on the floor, lies there, fades and is gone
    {
        Room room;
        room.player = {5000, 0, 0};
        re4::Thrown t = re4::ThrowOf(2, HeldAt(0, 1500, 0), {0, 75, 350}, 15.0f);
        int frames = 0;
        while (re4::Step(t, room) && frames < 1000)
            frames++;
        Check(room.life == 1200, "a throw meeting nobody hurts nobody");
        Check(t.kind == re4::Thrown::Kind::Gone && frames > 90 && frames < 300, "it lands, lies its 90 frames, fades and is gone");
    }
    // a stick of dynamite: it bounces, goes off when its fuse is out, and hurts the player within 2.5 m (1200, leaving him 1
    // when he had 501 or more)
    {
        Room room;
        room.player = {0, 0, 1500};
        re4::Thrown t = re4::BombOf(HeldAt(0, 1500, 0), {0, 50, 60}, 50);
        int frames = 0;
        while (re4::Step(t, room))
            frames++;
        Check(frames == 49 && room.blasts == 1, "the dynamite goes off as its 50-frame fuse runs out, its blast once");
        Check(room.life == 1, "its blast near the player leaves him 1 of his 1200");
    }
    {
        Room room;
        room.player = {6000, 0, 0};
        re4::Thrown t = re4::BombOf(HeldAt(0, 1500, 0), {0, 50, 0}, 10);
        while (re4::Step(t, room))
        {
        }
        Check(room.life == 1200, "6 m off, the blast doesn't hurt him");
    }
}

void FlashStuns()
{
    // em10DmSetWep23: the flash (RE4's weapon 0x17) stuns a living Ganado (Dm_Flash, 0xD) and leaves a killed one dying
    Room room;
    re4::Ganado living(0, 300, 0);
    living.Hit(room, re4::Hit{.weapon = 0x17});
    Check(living.group == 2 && living.routine == 0xD, "a flash on a living Ganado: Dm_Flash");
    re4::Ganado killed(0, 0, 0);
    killed.Hit(room, re4::Hit{.weapon = 0x17});
    Check(killed.group == 3, "a flash on a killed one: it dies");
}

void HitsIgnored()
{
    // em10DmCk's damage held off: a dying Ganado takes no hit (and the game none of its life: Re4Enemies::EnemyDamage)
    Room room;
    re4::Ganado ganado(0, 300, 0);
    Check(!ganado.IgnoresHits(), "a walking Ganado takes hits");
    ganado.Hit(room, re4::Hit{.weapon = 0x17});      // (stunned)
    re4::Ganado dead(0, 0, 0);
    dead.Hit(room, re4::Hit{});                      // killed: dying
    Check(dead.group == 3 && dead.IgnoresHits(), "a dying one ignores them");
}

void FireBurns()
{
    // em10DmCk's fire: a standing Ganado burns (Dm_Frame, 0xB); not again for 120 frames; a downed one loses 500
    Room room;
    re4::Ganado standing(0, 700, 0);
    Check(standing.InFire(room) && standing.group == 2 && standing.routine == 0xB, "in a fire: Dm_Frame");
    Check(!standing.InFire(room), "and not again at once");
}

void PlagaOnHost()
{
    // em25 grown out of a host: coming out (P_Appear 8) and able to attack only once out; the host gone, it is back out of play
    Room room;
    re4::Ganado host(0, 500, 0);
    re4::Plaga plaga(0, 0);
    plaga.SetParent(host, 3);
    Check(plaga.group == 1 && plaga.routine == 8 && plaga.mode == 1 && plaga.Host() == &host, "grown: coming out of its host's neck");
    Check(!plaga.AttackEnabled(), "not attacking while it comes out");
    plaga.GoOut(true);
    Check(plaga.group == 2 && plaga.routine == 1 && plaga.sub == 1, "its host dying: going out (Dm_P_GoOut), landing as knocked down");
    plaga.HostGone();
    Check(plaga.group == 1 && plaga.routine == 0 && plaga.Host() == nullptr, "its host gone: back out of play (Hide)");
}

void DashWaitIsRe4s()
{
    // em10's init: Dash_wait = Rnd() % 450 + 150, Rnd a byte (rnd.cpp's u8): at most 405 frames, not the 599 a wider random gives.
    // Every draw 0x7FFF (its byte 255): it runs at the player (5 m off, facing it, him looking at it) 405 frames on (its motions
    // a frame long, so its walk checks for the dash every frame)
    struct Draws : Room
    {
        re4::Motion frame;
        std::uint32_t Random() override { return 0x7FFF; }
        const re4::Motion* MotionOf(int) override { return &frame; }
    } room;
    room.frame.last = 1;
    re4::Ganado ganado(0, 300, 0);
    ganado.place = {0, 0, 5000};
    ganado.facing = Pi;
    re4::Vec3 travel;
    int frame = 0;
    while (frame < 700 && ganado.routine != 0x11)
    {
        ganado.Step(room, travel);
        frame++;
    }
    Check(frame >= 400 && frame <= 410, "it waits RE4's 405 frames before it runs");
}

void TurnNotCarriedOver()
{
    // a quarter turn by its root (0x40 keys), then a motion with no root keys (em25's idle): that one turns it not at all (once it
    // took back the turn before, the floor Plaga swinging between its idle and its quarter turn)
    re4::Axis still{{0}, {0.0f}, {0.0f}, {0.0f}}, turning{{0, 10}, {0.0f, -HalfPi}, {0.0f, 0.0f}, {0.0f, 0.0f}};
    re4::Motion turn, idle;
    turn.last = 10;
    turn.joints.push_back({0x40, 0, 0, {still, turning, still}});
    idle.last = 10;
    re4::MotionPlayer player;
    re4::Vec3 travel;
    float turnY = 0, turned = 0;
    player.Set(&turn, nullptr, 0, re4::MoveByRoot, 0);
    for (int i = 0; i < 12 && !(player.Move(travel, turnY) & re4::Ended); i++)
        turned += turnY;
    turned += turnY;
    Check(std::fabs(turned + HalfPi) < 0.01f, "the quarter turn turns it a quarter");
    player.Set(&idle, nullptr, 5, re4::MoveByRoot | re4::Loop, 0);
    player.Move(travel, turnY);
    Check(std::fabs(turnY) < 1e-4f, "the idle after it, with no root keys, turns it not at all");
}

void RegeneradorWeakPoints()
{
    // em36WeakInit and em36SetDmVal: its life the sum of its Plagas (every draw 1: the second and the fifth left out, 3000); a rifle
    // shot through the thermal scope that meets one kills it (1000), and the last one kills the Regenerador; without the scope the
    // same shot is the body's
    struct Thermal : Room
    {
        bool scope = true;
        bool ThermalScope() override { return scope; }
    } room;
    re4::Regenerador regen(0, 100);
    re4::Vec3 travel;
    regen.Step(room, travel);
    Check(regen.hp == 3001 || regen.hp == 3000, "its life its three Plagas' (3000)");
    regen.pose.assign(48, re4::Mat4{});
    for (re4::Mat4& m : regen.pose)
    {
        m[0][0] = m[1][1] = m[2][2] = m[3][3] = 1.0f;
        m[1][3] = 1300.0f;
    }
    // the shots from 3 m in front (its +z), level at each Plaga's height (the shooter's hand 1200 mm over his feet)
    auto shot = [&](float x, float y) {
        re4::Hit hit;
        hit.weapon = 9;
        hit.from = {x, y - 1200.0f, 3000.0f};
        hit.direction = {0.0f, 0.0f, -1.0f};
        hit.distance2 = 9000000.0f;
        return hit;
    };
    room.scope = false;
    regen.hp = 3000;
    regen.Hit(room, shot(-129.0f, 1241.0f));
    Check(regen.hp == 3000 && regen.weakLife[0] == 1000, "no scope: the Plaga on its neck unhurt");
    room.scope = true;
    regen.Hit(room, shot(-129.0f, 1241.0f));    // em36_weak_pos[0] on part 3
    Check(regen.weakLife[0] == 0 && regen.hp == 2000, "through the scope: that Plaga dead, 1000 off");
    regen.Hit(room, shot(-130.0f, 1343.0f));    // [2] on part 0x2D
    Check(regen.weakLife[2] == 0 && regen.hp == 1000 && regen.group != 3, "the second: 1000 more, alive");
    regen.Hit(room, shot(138.0f, 1235.0f));     // [3] on part 0
    Check(regen.weakLife[3] == 0 && regen.hp <= 0 && regen.group == 3, "the last: it dies");
}
}  // namespace

int main()
{
    SequenceKeys();
    DoorAhead();
    DoorBlows();
    Windows();
    PlayerSweep();
    Thrown();
    PlagaOnHost();
    FlashStuns();
    FireBurns();
    HitsIgnored();
    DashWaitIsRe4s();
    TurnNotCarriedOver();
    RegeneradorWeakPoints();
    if (g_failures)
    {
        std::printf("%d failed\n", g_failures);
        return 1;
    }
    std::printf("re4_ganado_test: all passed\n");
    return 0;
}
