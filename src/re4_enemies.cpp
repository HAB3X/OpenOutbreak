// Resident Evil 4's enemies in Outbreak (re4_enemies.h)
#include "re4_enemies.h"

#include "original.h"
#include "cheats.h"
#include "guest_weapons.h"
#include "re4_effects_game.h"
#include "re4_enemy_packs.h"
#include "re4_box.h"
#include "re4_ceilings.h"
#include "re4_ganado.h"
#include "re4_plaga.h"
#include "re4_objects_parts.h"
#include "re4_pack.h"
#include "re4_random_item.h"
#include "re4_sound.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <memory>
#include <string>
#include <vector>

namespace Re4Enemies
{
namespace
{
namespace Parts = Re4Objects::Parts;

// File 1's enemies' records (src/re4_objects.cpp's layout): in use at +0, the model at +0x34 whose first word points at its
// skeleton's node table (a pointer a node), the place at +0x38 (floats, centimetres), the facing at +0x92 (as a character's),
// the hit points at +0x544 (src/cheats.cpp), the movement's velocity at +0x4E4 (three floats in the enemy's own frame, turned
// by its facing and added to its place by the movement routine game_0062ca30), the action at +0x520 (tools/bh_motion.py).
// Outbreak's stage of the zombie at +8 (its routine table's index: 0 being made, 5 a scene's (waiting at the door, eating, lying
// as a corpse, rising: measured in the bar), 1 to 4 its own play (1 acting, 3 hit, 4 down)): an RE4 enemy is RE4's once a
// scene has let it go.
// A node (as the skeleton walk game_00192c00 reads it): its local matrix at +0x40 (rows: where its x, y and z axes point, then
// its place at +0x70), the skeleton's node count in the high half of +0xC0 (0x17 a zombie's 23), its index in the low half of
// +0xC4
constexpr uint32_t Enemies = 0x3FFCA0, EnemySize = 0xD90, EnemyCount = 50;
constexpr uint32_t Model = 0x34, Place = 0x38, Hp = 0x544, Velocity = 0x4E4, Action = 0x520, Stage = 8;
// a character's radius against the room's walls (centimetres, a float: 50 for every one measured in the bar)
constexpr uint32_t WallRadius = 0x1B8;
constexpr uint8_t StageMade = 0, StageScene = 5;
// The record's kind at +3 (1 a zombie) and class at +0xBBA (the placement's class byte, which picks the zombie's model: the
// bar's six live records matched their placements' classes, and no other byte did)
constexpr uint32_t Kind = 3, Class = 0xBBA;
constexpr uint8_t ZombieKind = 1;
constexpr uint32_t ZombieNodes = 23;
// Each kind's action table (pointers at 0x6F4B70 by kind; 12 byte entries, the lower body's motion id at +8: tools/bh_motion.py)
constexpr uint32_t ActionTables = 0x6F4B70, ActionEntry = 12, ActionMotionId = 8;
constexpr uint32_t NodeLocal = 0x40, NodeCount = 0xC0, NodeIndex = 0xC4;
// A hit (docs/research/re4-weapons.md): the damage at +0x138, the hit flag at +0x13F, the nearest of the enemy's hit spheres
// at +0x13E; the spheres a table of 20 byte entries at +0x1D8 (count at +0x1E0), each its node at +16
constexpr uint32_t HitDamage = 0x138, HitSphere = 0x13E, HitFlag = 0x13F, Spheres = 0x1D8, SpherePlaces = 0x1DC, SphereCount = 0x1E0;
constexpr uint32_t SphereSize = 20, SphereNode = 16;
// a character off the floor this frame (each frame routine sets it; 0 lets the floor pass after the frames, 0x606150, put it on
// the floor under it, +0x170)
constexpr uint32_t OffFloor = 0xBA5;
// the enemy's flags (FrameBefore keeps them as the zombie's routine does): 0x100 set aside, the partners' AI leaves it alone
// (src/partner_ai_world.cpp's SetAside); 1 untargetable, the aim's target finder skips it (src/modern_camera_game.cpp), but a
// shot fired ready forward (no target) hits it (measured in the bar: Kevin's .45 broke an untargetable barrel ahead)
constexpr uint32_t EnemyFlags = 0xC94, SetAsideFlag = 0x100, UntargetableFlag = 1;
constexpr int Hips = -2, WeaponNode = -3;     // nodes.txt's: the hips' place, the weapon in hand
// The character's hit points (the same offsets as an enemy's) and RE4's: Leon has 1200
constexpr uint32_t CharacterHp = 0x544, CharacterHpMax = 0x546, CharacterStage = 8, CharacterDoing = 9;
constexpr uint8_t StagePlaying = 1, StageHit = 3, StageHeld = 5, DoingRun = 6;
// A character's model (src/modern_camera_game.h's Model, +0x34 as an enemy's: its first word points at its skeleton's node table)
// and its head's node (src/first_person.cpp's NodeHead)
constexpr uint32_t PlayerModel = 0x34, PlayerHeadNode = 21;
constexpr float Re4Life = 1200.0f;
// em10BloodSet's near: the shot from within 6 m (squared, millimetres)
constexpr float SixMetres2 = 6000.0f * 6000.0f;
// the most RE4 doors or windows of a room the Ganado is shown at once
constexpr int MostObjects = 32;

bool Logging()
{
    static const bool on = std::getenv("BH_RE4_ENEMIES_LOG") != nullptr;
    return on;
}

float ReadFloat(uint32_t at) { return std::bit_cast<float>(rd32(at)); }
void WriteFloat(uint32_t at, float f) { wr32(at, std::bit_cast<uint32_t>(f)); }

// A hit noted at the damage (0x60F0C0) for the Ganado's next frame
struct PendingHit
{
    bool noted = false;
    uint32_t attacker = 0;
    uint8_t sphere = 0;
    int weapon = -1;           // RE4's weapon id when known here (a Ganado's dynamite: the grenade's 0x13), else the attacker's
};

// An RE4 enemy in an enemy record: its Ganado (once a scene has let it go) and its pose this frame
// What an enemy's body is: one of the pack's RE4 models, or a zombie's own (its 23 nodes laid out as the RE4 models' first 22)
enum class Body
{
    None,
    Re4,
    Zombie
};

struct Slot
{
    PendingHit hit;
    Body body = Body::None;
    bool re4Death = false;     // on Outbreak's brain, killed and handed to the Ganado's death routines
    uint32_t model = 0;
    Pack* pack = nullptr;              // its module's (the body's)
    std::unique_ptr<re4::Enemy> brain;
    std::vector<re4::Mat4> world;
    re4::MotionPlayer scene;   // in a scene's hands: the RE4 motion for what Outbreak has it doing
    int sceneMotion = -1;
    // A Plaga out of this dead host on the floor (its key, 0 none) takes the record as its body for the game's hits, aim and
    // collision: the record's place and life are the Plaga's meanwhile, the host drawn lying where it fell (`corpse...`)
    int rider = 0;
    re4::Vec3 corpsePlace{};
    float wallRadius = 0;      // the record's own radius against the walls while its brain sets another (WallRadius)
    bool wallRadiusSet = false;
    float corpseFacing = 0;
    // which of its body's model sets (1-31) its brain showed last frame (SetShown), for the log
    uint32_t setsShown = ~0u;
};

// An RE4 motion for what Outbreak has the enemy doing, when Outbreak's brain runs it (a scene's, or a body given Outbreak's
// brain): the action's motion in its kind's action table (table * 100 + pair) as tools/guest/re4_as_enemy.py's re4_motion_for
// maps them (seen in the bar: walking 110, standing 101, the lunge 113, coming in 411, hit 301, knocked back 319, lying 342,
// waiting 506, getting up 140; the rest by their table: 1 standing and moving, 3 hit and down, 4 coming in and grabbing) to the
// Ganado's (the decomp's numbers: the idle 5, the walk 8, the lunge 0x86, Dm_Small 0x26, Dm_Blow 0x3B, Die_Down 0x6B,
// DownWake 0x6D)
struct ActionMotion
{
    int motion;
    std::uint32_t flags;
};
ActionMotion ActionMotionFor(uint32_t record)
{
    constexpr int Idle = 5, Walk = 8, Grab = 0x86, Hit = 0x26, Blow = 0x3B, DieDown = 0x6B, Wake = 0x6D;
    uint32_t table = rd32(ActionTables + 4 * rd8(record + Kind));
    int id = table ? static_cast<int16_t>(rd16(table + ActionEntry * rd16(record + Action) + ActionMotionId)) : 101;
    int motion;
    switch (id)
    {
    case 110:
    case 411:
        motion = Walk;
        break;
    case 113:
        motion = Grab;
        break;
    case 301:
        motion = Hit;
        break;
    case 319:
        motion = Blow;
        break;
    case 342:
        motion = DieDown;
        break;
    case 140:
        motion = Wake;
        break;
    case 101:
    case 506:
        motion = Idle;
        break;
    default:
    {
        int group = id / 100, pair = id % 100;
        motion = group == 1   ? (pair >= 40 && pair < 50 ? Wake : pair >= 10 && pair < 40 ? Walk : Idle)
                 : group == 3 ? (pair < 27 ? Hit : DieDown)
                 : group == 4 ? (pair < 50 ? Grab : Idle)
                              : Idle;
        break;
    }
    }
    return {motion, motion == Idle || motion == Walk ? re4::Loop : 0u};
}

Slot g_slots[EnemyCount];
// the room's ctrl11 sound slots (World::RoomSound): the game frame each may play again from
constexpr int RoomSoundSlots = 16;
uint32_t g_roomSoundFrom[RoomSoundSlots] = {};

// The player held by a Ganado. Leon's side of the hold plays on Kevin (baked into his banks) and, as RE4's player routines
// (plem10_NeckHang, plem10_Backhold) move Leon by it, its root travel moves him; he is let go when it ends, after the Ganado has
// let go
struct Hold
{
    int by = -1;               // the enemy holding him
    Parts::PlayerMotion leon;
    uint16_t own[2] = {};      // his own motions before the hold
    int mash = 0;
    re4::MotionPlayer side;    // Leon's side, for its travel
    bool playing = false;
    uint32_t counter = 0;      // the game frame it was last moved on
    bool untouchable = false;  // whether the hold made him untouchable to Outbreak's enemies (and so lets it go again)
    bool headLost = false;     // a chainsaw took his head (em10PlHeadLost): his head drawn shrunk to nothing until he lives again
};
// A character's "enemies can't touch you" bit (src/cheats.cpp's Enemies Can't Touch You: Outbreak's enemies neither hit nor
// grab him while it's set): set while a Ganado holds the player, so Outbreak's zombies keep RE4's and Outbreak's one hold at a time
constexpr uint32_t CharacterUntouchable = 0xBA2;
constexpr uint8_t Untouchable = 0x20;
constexpr int LeonsSides = 0x297;            // em10's Leon's sides of the grabs, in HeldMotion's order
constexpr uint32_t FrameCounter = 0x23BA98;  // the game's frame counter (src/partner_ai.cpp)
Hold g_hold;
Ps2Cpu* g_cpu = nullptr;      // the frame being run (the world starts Kevin's motions with it)

uint32_t Player() { return Parts::Game().player; }
void EndHold(Ps2Cpu* c);

// The room's Ganados' shared waits (re4::World::GroupWait, em10's ctrl12 timers)
struct GroupWaits
{
    int left[static_cast<int>(re4::World::GroupWait::Count)] = {};
    uint32_t counted = 0;      // the game frame they were last counted down on
};
GroupWaits g_groupWaits;

class OutbreakWorld : public re4::World
{
public:
    // the world of enemy `self` (-1 none: the weapons out of the hands), its module's pack `pack` (its motions)
    OutbreakWorld(int self, Pack* pack) : m_self(self), m_pack(pack) {}

    re4::Vec3 PlayerPlace() override
    {
        uint32_t p = Player() + Place;
        return {ReadFloat(p) * 10.0f, ReadFloat(p + 4) * 10.0f, ReadFloat(p + 8) * 10.0f};
    }
    float PlayerFacing() override { return Parts::Facing(Player()); }
    int PlayerLife() override
    {
        int hp = static_cast<int16_t>(rd16(Player() + CharacterHp)), max = std::max<int>(1, rd16(Player() + CharacterHpMax));
        return static_cast<int>(std::lround(hp * Re4Life / static_cast<float>(max)));
    }
    // A character's stage at +8 and what it does at +9 (measured on Kevin in the bar: 1 and 0 standing, 1 and 3 walking, 1 and 6
    // running; stage 3 hit, 5 held and bitten by a zombie)
    bool PlayerHurtNow() override
    {
        uint8_t stage = rd8(Player() + CharacterStage);
        return stage == StageHit || stage == StageHeld;
    }
    bool PlayerRunning() override { return rd8(Player() + CharacterStage) == StagePlaying && rd8(Player() + CharacterDoing) == DoingRun; }
    bool PlayerFired() override { return GuestWeapons::PlayerFiredThisFrame(); }
    // nothing of the room's walls between (the walls file's triangles crossed at the height of `from`)
    bool LineClear(const re4::Vec3& from, const re4::Vec3& to) override
    {
        return !Parts::WallBetween(from[0] / 10.0f, from[2] / 10.0f, to[0] / 10.0f, to[2] / 10.0f, from[1] / 10.0f, 0, 0);
    }
    // the walls file, the ground file and the room's ceilings (src/re4_ceilings.h), the nearest
    bool SceneryHit(const re4::Vec3& from, const re4::Vec3& to, re4::Vec3& at, re4::Vec3& normal) override
    {
        const float a[3] = {from[0] / 10.0f, from[1] / 10.0f, from[2] / 10.0f}, b[3] = {to[0] / 10.0f, to[1] / 10.0f, to[2] / 10.0f};
        CollisionRay::Hit best, hit;
        if (Parts::WallHit(a, b, hit))
        {
            best = hit;
        }
        if (Parts::GroundHit(a, b, hit) && hit.along < best.along)
        {
            best = hit;
        }
        if (Re4Ceilings::Hit(a, b, hit) && hit.along < best.along)
        {
            best = hit;
        }
        if (best.along > 1.0f)
        {
            return false;
        }
        for (int k = 0; k < 3; k++)
        {
            at[static_cast<size_t>(k)] = best.at[k] * 10.0f;
            normal[static_cast<size_t>(k)] = best.normal[k];
        }
        return true;
    }
    std::uint32_t Random() override
    {
        m_seed = m_seed * 1103515245u + 12345u;
        return (m_seed >> 16) & 0x7FFF;
    }
    int GameLevel() override { return 5; }    // RE4's rank at the start of Normal
    bool OtherGanadoNear(const re4::Ganado& self, float distance) override
    {
        for (const Slot& s : g_slots)
        {
            if (s.brain && s.brain->AsGanado() && s.brain.get() != &self && s.brain->hp > 0)
            {
                float dx = s.brain->place[0] - self.place[0], dy = s.brain->place[1] - self.place[1], dz = s.brain->place[2] - self.place[2];
                if (dx * dx + dy * dy + dz * dz < distance * distance)
                {
                    return true;
                }
            }
        }
        return false;
    }
    int OtherGanadosNearPlayer(const re4::Ganado& self, float distance) override
    {
        re4::Vec3 player = PlayerPlace();
        int count = 0;
        for (const Slot& s : g_slots)
        {
            if (s.brain && s.brain->AsGanado() && s.brain.get() != &self && s.brain->hp > 0)
            {
                float dx = s.brain->place[0] - player[0], dz = s.brain->place[2] - player[2];
                count += dx * dx + dz * dz < distance * distance;
            }
        }
        return count;
    }
    bool OtherGanadoFinding(const re4::Ganado& self) override
    {
        for (const Slot& s : g_slots)
        {
            if (s.brain && s.brain->AsGanado() && s.brain.get() != &self && s.brain->hp > 0 && s.brain->routine == 0x0D)
            {
                return true;
            }
        }
        return false;
    }
    const re4::Motion* MotionOf(int number) override { return m_pack ? m_pack->MotionOf(number) : nullptr; }
    const re4::Sequence* SequenceOf(int number) override { return m_pack ? m_pack->SequenceOf(number) : nullptr; }
    const std::vector<re4::Bone>* ObjectBones(int entry) override
    {
        auto found = m_pack ? m_pack->objects.find(entry) : decltype(m_pack->objects)::iterator{};
        return m_pack && found != m_pack->objects.end() ? &found->second.bones : nullptr;
    }
    void HoldPlayer(HeldMotion motion) override
    {
        uint32_t player = Player();
        // the character's own side of the hold: Leon's on the men, Ada's on the women (tools/guest/re4_player_motion.py's
        // GRAB_MOTIONS, the same ids in every character's banks)
        // the holds' and the chainsaw's (Parts::ChainsawMotionId: struggling, breaking free, the overhead decapitation, the
        // failed struggle's death) in every character's banks
        uint32_t who = Parts::Character(player);
        // a Colmillo's attacks (Parts::DogMotionId, em22.dat's player motions), a Novistador's (em2d.dat's) and an Armadura's
        const bool armadura = motion == HeldMotion::ArmaduraKnocked;
        const bool novi = !armadura && motion >= HeldMotion::NoviGrabbed;
        const bool dog = !novi && motion >= HeldMotion::DogPinned;
        uint16_t id = motion <= HeldMotion::BreakFree
                          ? Parts::HeldMotionId(who, static_cast<int>(motion))
                      : armadura ? Parts::ArmaduraMotionId(who)
                      : novi ? Parts::NovistadorMotionId(who, static_cast<int>(motion) - static_cast<int>(HeldMotion::NoviGrabbed))
                      : dog  ? Parts::DogMotionId(who, static_cast<int>(motion) - static_cast<int>(HeldMotion::DogPinned))
                             : Parts::ChainsawMotionId(who, static_cast<int>(motion) - static_cast<int>(HeldMotion::SawStruggle));
        if (g_hold.by != m_self)
        {
            for (uint32_t half = 0; half < 2; half++)
            {
                g_hold.own[half] = rd16(player + Parts::Game().motionIds + 32 * half);
            }
            g_hold.by = m_self;
            g_hold.mash = 0;
            uint8_t flags = rd8(player + CharacterUntouchable);
            g_hold.untouchable = !(flags & Untouchable);
            wr8(player + CharacterUntouchable, flags | Untouchable);
        }
        // its travel: em10's Leon's side (0x297 on for the holds, 0x101 on for the chainsaw; the failed struggle's death is the
        // player's own pack's, not em10's: no travel taken from it)
        static const int SawSides[] = {0x101, 0x102, 0x103, 0};
        static const int DogSides[] = {0x35, 0x36, 0x37, 0x38, 0x4D};     // em22's (plem22_JumpAtkHit, plem22_ParaAtkHit)
        static const int NoviSides[] = {0x5F, 0x63, 0x61, 0x62, 0x64, 0x66};   // em2d's (plem2d_JumpAtkHit, plem2d_JumpKickHit)
        constexpr int ArmaduraSide = 0x61;   // em3c's (plemDmMStar)
        int side = motion <= HeldMotion::BreakFree ? LeonsSides + static_cast<int>(motion)
                   : armadura ? ArmaduraSide
                   : novi ? NoviSides[static_cast<int>(motion) - static_cast<int>(HeldMotion::NoviGrabbed)]
                   : dog  ? DogSides[static_cast<int>(motion) - static_cast<int>(HeldMotion::DogPinned)]
                          : SawSides[static_cast<int>(motion) - static_cast<int>(HeldMotion::SawStruggle)];
        // Leon's sides are em10's motions, a Colmillo's attacks em22's, a Novistador's em2d's
        Pack* sides = PackOf(armadura ? "em3c" : novi ? "em2d" : dog ? "em22" : "em10");
        g_hold.side.Set(side && sides ? sides->MotionOf(side) : nullptr, nullptr, 0, re4::MoveByRoot, 0);
        g_hold.playing = true;
        g_hold.counter = rd32(FrameCounter);
        if (rd8(player + Parts::Game().id) == Parts::Kevin)    // the player's slot (whoever he is: every character's banks hold the holds)
        {
            g_hold.leon.Start(g_cpu, player, id);
            g_hold.leon.saved[0] = g_hold.own[0];   // let go: his own motions again, not the hold's last
            g_hold.leon.saved[1] = g_hold.own[1];
        }
        if (Logging())
        {
            fprintf(stderr, "re4 enemies: enemy %d holds the player (his or her side of it: motion %u)\n", m_self, id);
        }
    }
    void MovePlayer(const re4::Vec3& by, float facing) override
    {
        uint32_t p = Player() + Place;
        WriteFloat(p, ReadFloat(p) + by[0] / 10.0f);
        WriteFloat(p + 8, ReadFloat(p + 8) + by[2] / 10.0f);
        Parts::SetFacing(Player(), facing);
    }
    void ReleasePlayer() override
    {
        if (g_hold.by == m_self)
        {
            g_hold.by = -1;      // his side plays on to its end (MoveLeonsSide)
            if (Logging())
            {
                fprintf(stderr, "re4 enemies: enemy %d lets the player go (mash %d)\n", m_self, g_hold.mash);
            }
        }
    }
    // by a Ganado, or by one of Outbreak's zombies (RE4's STA_PL_CATCHED: one hold at a time)
    void BreakHold() override
    {
        if (g_hold.by == m_self)
        {
            g_hold.by = -1;
            EndHold(g_cpu);
            if (Logging())
            {
                fprintf(stderr, "re4 enemies: enemy %d was hit and let the player go\n", m_self);
            }
        }
    }
    void SetPlayerLife(int points) override
    {
        uint32_t player = Player();
        int max = rd16(player + CharacterHpMax);
        int hp = points <= 0 ? 0 : std::max(1, static_cast<int>(std::lround(points * static_cast<float>(max) / Re4Life)));
        if (Cheats::PlayerSpared() && hp < static_cast<int16_t>(rd16(player + CharacterHp)))
        {
            return;     // (the cheats spare him RE4's blows as the game's own: its holds still play)
        }
        wr16(player + CharacterHp, static_cast<uint16_t>(hp));
    }
    void PlayerHeadLost() override
    {
        g_hold.headLost = true;
        if (Logging())
        {
            fprintf(stderr, "re4 enemies: enemy %d took the player's head\n", m_self);
        }
    }
    // RE4's banks in the pack's sound/ folder: the Ganado's own (em10.snd, block 8) and a village room's for the chainsaw
    // (r101.snd's block 6 has the chainsaw's 0x3D, 0x4F, 0x50, 0x54; r100's leaves them out), heard by r101's distance curves
    std::uint32_t RoomSound(int slot, int wait, int number, const re4::Vec3* at) override
    {
        // the room's ctrl11 slots: the game frame each may play again from (reset with the room)
        uint32_t frame = rd32(FrameCounter);
        if (slot < 0 || slot >= RoomSoundSlots || static_cast<int32_t>(frame - g_roomSoundFrom[slot]) < 0)
        {
            return 0;
        }
        g_roomSoundFrom[slot] = frame + static_cast<uint32_t>(std::max(wait, 0));
        return Sound(8, number, at);
    }
    std::uint32_t Sound(int block, int number, const re4::Vec3* at) override
    {
        // block 8 its module's own bank (emNN.snd; em10's when it has no pack: a weapon out of the hand)
        static const Re4Sound::Bank Room{"r101.snd", 6, "r101.stb"};
        static std::map<std::string, std::string> files;     // (the banks' names kept: a Bank holds the name's characters)
        std::string& file = files[m_pack ? m_pack->module : "em10"];
        if (file.empty())
        {
            file = (m_pack ? m_pack->module : std::string("em10")) + ".snd";
        }
        const Re4Sound::Bank Own{file.c_str(), 8};
        float place[3];
        if (at)
        {
            place[0] = (*at)[0] / 10.0f, place[1] = (*at)[1] / 10.0f, place[2] = (*at)[2] / 10.0f;
        }
        static const Re4Sound::Bank Player{"pl00.snd", 1};      // block 1: the player's bank (a box breaking)
        std::uint32_t id = Re4Sound::Play(block == 8 ? Own : block == 1 ? Player : Room, static_cast<uint16_t>(number), at ? place : nullptr);
        if (Logging())
        {
            fprintf(stderr, "re4 enemies: enemy %d sound %d/%#x -> %u\n", m_self, block, number, id);
        }
        return id;
    }
    void StopSound(std::uint32_t id) override
    {
        if (id)
        {
            Re4Sound::Stop(id);
        }
    }
    bool PlayerIsAda() override { return Parts::IsWoman(Parts::Character(Player())); }   // the women are held as RE4 holds Ada
    // The RE4 doors and windows the Studio put in the room (src/re4_objects.h), in millimetres
    int Doors(re4::GanadoDoor* out, int most) override
    {
        Re4Objects::Doors::DoorView views[MostObjects];
        int count = Re4Objects::Doors::RoomDoors(views, std::min(most, MostObjects));
        for (int i = 0; i < count; i++)
        {
            const Re4Objects::Doors::DoorView& v = views[i];
            out[i] = {.object = v.object, .hinge = {v.hingeX * 10.0f, v.hingeY * 10.0f, v.hingeZ * 10.0f}, .facing = v.facing,
                      .closed = v.state == 0};
        }
        return count;
    }
    int Windows(re4::GanadoWindow* out, int most) override
    {
        Re4Objects::Windows::WindowView views[MostObjects];
        int count = Re4Objects::Windows::RoomWindows(views, std::min(most, MostObjects));
        for (int i = 0; i < count; i++)
        {
            const Re4Objects::Windows::WindowView& v = views[i];
            out[i] = {.object = v.object, .middle = {v.x * 10.0f, v.y * 10.0f, v.z * 10.0f}, .facing = v.facing, .passable = v.passable};
        }
        return count;
    }
    void OpenDoor(int object, const re4::Vec3& from) override
    {
        bool opened = Re4Objects::Doors::KickOpen(object, from[0] / 10.0f, from[2] / 10.0f);
        if (Logging())
        {
            fprintf(stderr, "re4 enemies: enemy %d opens door %d%s\n", m_self, object, opened ? "" : " (it wasn't closed)");
        }
    }
    void ShockDoor(int object, const re4::Vec3& from) override
    {
        bool shocked = Re4Objects::Doors::Shock(object, from[0] / 10.0f, from[2] / 10.0f);
        if (Logging())
        {
            fprintf(stderr, "re4 enemies: enemy %d bashes door %d%s\n", m_self, object, shocked ? "" : " (it wasn't closed)");
        }
    }
    // the room's ground (Re4Objects::GroundHeight: the highest at most 600 mm over the point)
    bool FloorHeight(const re4::Vec3& at, float& height) override
    {
        float h;
        if (!Re4Objects::GroundHeight(at[0] / 10.0f, at[1] / 10.0f, at[2] / 10.0f, 60.0f, h))
        {
            return false;
        }
        height = h * 10.0f;
        return true;
    }
    void ThroughWindow(int object) override { Re4Objects::Windows::EnemyThrough(object); }
    bool OtherGanadoBashing(const re4::Ganado& self) override
    {
        constexpr int DoorAttack = 0x3D, WindowAttack = 0x3F;
        for (const Slot& s : g_slots)
        {
            if (s.brain && s.brain->AsGanado() && s.brain.get() != &self && s.brain->hp > 0 && s.brain->group == 1 &&
                (s.brain->routine == DoorAttack || s.brain->routine == WindowAttack))
            {
                return true;
            }
        }
        return false;
    }
    bool PlayerHeld() override { return g_hold.by >= 0 || g_hold.playing || rd8(Player() + CharacterStage) == StageHeld; }
    int MashCount() override { return g_hold.mash; }
    void HurtPlayer(int points) override
    {
        if (Cheats::PlayerSpared())
        {
            return;
        }
        uint32_t player = Player();
        int max = rd16(player + CharacterHpMax);
        int hp = static_cast<int16_t>(rd16(player + CharacterHp));
        int before = hp;
        hp -= std::max(1, static_cast<int>(std::lround(points * static_cast<float>(max) / Re4Life)));
        wr16(player + CharacterHp, static_cast<uint16_t>(std::max(hp, 0)));
        if (Logging() && points > 10)    // (not each frame of a strangle's or a burn's 10)
        {
            fprintf(stderr, "re4 enemies: enemy %d hurts the player %d (RE4's points): hp %d -> %d\n", m_self, points, before, std::max(hp, 0));
        }
    }

    // the room's ctrl12 timers: each counted down once a game frame (by the frame counter: every Ganado's frame reads them)
    int GroupWaitLeft(GroupWait wait) override
    {
        CountGroupWaits();
        return g_groupWaits.left[static_cast<int>(wait)];
    }
    void SetGroupWait(GroupWait wait, int frames) override
    {
        CountGroupWaits();
        g_groupWaits.left[static_cast<int>(wait)] = frames;
    }
    void Effect(int set, const re4::Vec3& at) override
    {
        float place[3] = {at[0] / 10.0f, at[1] / 10.0f, at[2] / 10.0f};
        Re4Effects::Spawn(Em10Effects, set, 0, -1, place, nullptr);
    }
    void Release(const re4::Thrown& thrown) override;
    void EffectOf(int owner, int set, const re4::Vec3& at) override
    {
        float place[3] = {at[0] / 10.0f, at[1] / 10.0f, at[2] / 10.0f};
        Re4Effects::Spawn(owner, set, 0, -1, place, nullptr);
    }
    int GrowParasite(const re4::Enemy& host) override;
    re4::Plaga* ParasiteOf(int key) override;
    int RoomCountOf(RoomCount which) override;
    void AddRoomCount(RoomCount which, int by) override;
    int Kin(const re4::Enemy& self, const re4::Enemy** out, int most) override;
    int Near(const re4::Enemy& self, float distance, re4::Enemy** out, int most) override;
    void DropItem(int item, int count, const re4::Vec3& at) override;
    // No Infrared Scope on the weapons side yet: BH_RE4_THERMAL_SCOPE=1 stands for it (to try em36's weak points)
    bool ThermalScope() override
    {
        static const bool on = std::getenv("BH_RE4_THERMAL_SCOPE") != nullptr;
        return on;
    }
    void Blast(const re4::Vec3& at) override;
    void EffectOn(int set, bool onPlayer) override
    {
        if (!onPlayer && m_self < 0)
        {
            return;
        }
        Re4Effects::Spawn(Em10Effects, set, onPlayer ? Player() : Enemies + EnemySize * static_cast<uint32_t>(m_self), -1, nullptr, nullptr);
    }

private:
    static constexpr int Em10Effects = 16;     // EFF_EM10
    static void CountGroupWaits()
    {
        uint32_t frame = rd32(FrameCounter);
        uint32_t frames = frame - g_groupWaits.counted;
        g_groupWaits.counted = frame;
        for (int& left : g_groupWaits.left)
        {
            left = frames >= static_cast<uint32_t>(left) ? 0 : left - static_cast<int>(frames);
        }
    }
    int m_self;
    Pack* m_pack;
    static inline std::uint32_t m_seed = 0x12345678u;
};

// The Ganados' weapons out of their hands (re4_thrown.h), moved once a game frame (ThrownFrame) and drawn as RE4's models
// (Re4Effects::ShowModel, the pack's em10/weapons.efm: model 0x1000 + its Wep_type, tools/guest/re4_costumes.py's
// WEAPON_MODEL_BASE)
constexpr int WeaponModelBase = 0x1000;
struct Out
{
    re4::Thrown thrown;
    uint32_t key = 0;
};
std::vector<Out> g_out;

// The Plagas out of the Ganados' necks (em25: re4_plaga.h), moved and drawn here (no Outbreak record of their own): each its key
// (the Ganado's handle on it) and its host's enemy record (the world it runs in: the player's hold is the host's)
constexpr int Em25Model = 0x2525;     // tools/guest/re4_as_enemy.py's DRAWN_MODEL_BASE + 0x25
struct Out25
{
    std::unique_ptr<re4::Plaga> plaga;
    int key = 0;
    int host = -1;
};
std::vector<Out25> g_plagas;
int g_plagaKeys = 0;
int g_roomCounts[static_cast<int>(re4::World::RoomCount::Count)] = {};   // this room's (World::RoomCountOf)

Out25* PlagaOfKey(int key)
{
    for (Out25& out : g_plagas)
    {
        if (key != 0 && out.key == key)
        {
            return &out;
        }
    }
    return nullptr;
}

// A host's brain gone (its record's enemy made anew): its Plaga, if still on it, back out of play (pEm_oya no longer alive)
void ForgetHost(const re4::Enemy* host)
{
    for (Out25& out : g_plagas)
    {
        if (host != nullptr && out.plaga->Host() == host)
        {
            out.plaga->HostGone();
        }
    }
}
uint32_t g_outKeys = 0, g_outFrame = 0, g_outRoom = 0;
constexpr uint32_t AreaList = 0x23BD90;    // the room's trigger areas (Re4Objects' room change test): a new room, none kept

void OutbreakWorld::Release(const re4::Thrown& thrown)
{
    g_out.push_back({thrown, ++g_outKeys});
    if (Logging())
    {
        fprintf(stderr, "re4 enemies: enemy %d lets its weapon %d go (%s)\n", m_self, thrown.type,
                thrown.kind == re4::Thrown::Kind::Throw ? "thrown" : thrown.kind == re4::Thrown::Kind::Bomb ? "dynamite thrown" : "dropped");
    }
}

int OutbreakWorld::GrowParasite(const re4::Enemy& host)
{
    Pack* em25 = PackOf("em25");
    if (em25 == nullptr)
    {
        return 0;
    }
    auto plaga = std::make_unique<re4::Plaga>(0, 0);
    constexpr int Neck = 3;      // em10SearchParasite's setParent(em, 3, ...)
    plaga->SetParent(host, Neck);
    g_plagas.push_back({std::move(plaga), ++g_plagaKeys, m_self});
    AddRoomCount(RoomCount::Parasites, 1);
    if (Logging())
    {
        fprintf(stderr, "re4 enemies: enemy %d grows a Plaga (em25 %d)\n", m_self, g_plagaKeys);
    }
    return g_plagaKeys;
}

re4::Plaga* OutbreakWorld::ParasiteOf(int key)
{
    Out25* out = PlagaOfKey(key);
    return out != nullptr ? out->plaga.get() : nullptr;
}

int OutbreakWorld::RoomCountOf(RoomCount which) { return g_roomCounts[static_cast<int>(which)]; }
void OutbreakWorld::AddRoomCount(RoomCount which, int by) { g_roomCounts[static_cast<int>(which)] += by; }

int OutbreakWorld::Near(const re4::Enemy& self, float distance, re4::Enemy** out, int most)
{
    int count = 0;
    for (uint32_t n = 0; n < EnemyCount && count < most; n++)
    {
        Slot& slot = g_slots[n];
        if (slot.brain && slot.brain.get() != &self && slot.brain->hp > 0 && rd8(Enemies + EnemySize * n) &&
            slot.model == rd32(Enemies + EnemySize * n + Model))
        {
            float dx = slot.brain->place[0] - self.place[0], dz = slot.brain->place[2] - self.place[2];
            if (dx * dx + dz * dz <= distance * distance)
            {
                out[count++] = slot.brain.get();
            }
        }
    }
    return count;
}

void OutbreakWorld::DropItem(int item, int count, const re4::Vec3& at)
{
    // SceAtCheckSystemItemSet's random items (0x1001, 0x1002: RandomItemCk(0x10, 0 or 1)) rolled by what the player carries, then
    // laid on the floor as the game lays its items
    const int asked = item;
    if (item == 0x1001 || item == 0x1002)
    {
        Re4RandomItem::Player player{GuestWeapons::Re4ItemNum, GuestWeapons::Re4BulletNumTotal, GuestWeapons::Re4PlayerLife(),
                                     GameLevel(), [this] { return Random() & 0xFF; }};
        if (!Re4RandomItem::Roll(item == 0x1002 ? 1 : 0, player, item, count))
        {
            if (Logging())
            {
                fprintf(stderr, "re4 enemies: enemy %d drops RE4 item %#x: nothing this time\n", m_self, asked);
            }
            return;
        }
    }
    bool laid = GuestWeapons::DropItem(item, count, at[0] / 10.0f, at[1] / 10.0f, at[2] / 10.0f);
    if (Logging())
    {
        fprintf(stderr, "re4 enemies: enemy %d drops RE4 item %#x (asked %#x) x%d at %.0f %.0f %.0f: %s\n", m_self, item, asked, count,
                at[0], at[1], at[2], laid ? "laid" : "refused");
    }
}

int OutbreakWorld::Kin(const re4::Enemy& self, const re4::Enemy** out, int most)
{
    int count = 0;
    for (uint32_t n = 0; n < EnemyCount && count < most; n++)
    {
        const Slot& slot = g_slots[n];
        if (slot.brain && slot.brain.get() != &self && slot.pack == m_pack && rd8(Enemies + EnemySize * n) &&
            slot.model == rd32(Enemies + EnemySize * n + Model))
        {
            out[count++] = slot.brain.get();
        }
    }
    return count;
}

void OutbreakWorld::Blast(const re4::Vec3& at)
{
    // the grenade's blast (PlWepHitCheck2 0x13: emSphereAtCk within 2000 mm for it) on each Ganado run here: 2500 off its life
    // (Dmg_tbl_em10[0x2D], docs/research/re4-weapons.md), the hit its reaction's next frame. Not yet: Outbreak's own enemies
    constexpr float Reach = 2000.0f;
    constexpr int Damage = 2500, Grenade = 0x13;
    for (uint32_t n = 0; n < EnemyCount; n++)
    {
        Slot& slot = g_slots[n];
        uint32_t e = Enemies + EnemySize * n;
        if (slot.brain == nullptr || slot.brain->AsGanado() == nullptr || !rd8(e) || slot.brain->hp <= 0)
        {
            continue;
        }
        float d2 = 0;
        for (uint32_t k = 0; k < 3; k++)
        {
            float d = ReadFloat(e + Place + 4 * k) * 10.0f + (k == 1 ? 1000.0f : 0.0f) - at[k];
            d2 += d * d;
        }
        if (d2 > Reach * Reach)
        {
            continue;
        }
        int hp = static_cast<int16_t>(rd16(e + Hp)) - Damage;
        wr16(e + Hp, static_cast<uint16_t>(std::max(hp, -1)));
        slot.hit = {true, 0, 0, Grenade};
        if (Logging())
        {
            fprintf(stderr, "re4 enemies: a blast hits enemy %u (hp %d)\n", n, hp);
        }
    }
}

// The player his own again: his own motions started again, his pad given back, touchable again
void EndHold(Ps2Cpu* c)
{
    uint32_t player = Player();
    g_hold.playing = false;
    g_hold.leon.Finish(c, player);
    if (g_hold.untouchable)
    {
        wr8(player + CharacterUntouchable, rd8(player + CharacterUntouchable) & ~Untouchable);
        g_hold.untouchable = false;
    }
}

// A game frame of Leon's side of a hold: its root travel, turned by the player's facing, moves him; at its end he is his own
// again (his own motions started again, his pad given back)
void MoveLeonsSide(Ps2Cpu* c)
{
    uint32_t counter = rd32(FrameCounter);
    if (!g_hold.playing || counter == g_hold.counter)
    {
        return;
    }
    g_hold.counter = counter;
    re4::Vec3 travel;
    float turn;
    uint16_t state = g_hold.side.Move(travel, turn);
    uint32_t player = Player();
    float facing = Parts::Facing(player);
    float cs = std::cos(facing), sn = std::sin(facing);
    WriteFloat(player + Place, ReadFloat(player + Place) + (cs * travel[0] + sn * travel[2]) / 10.0f);
    WriteFloat(player + Place + 8, ReadFloat(player + Place + 8) + (-sn * travel[0] + cs * travel[2]) / 10.0f);
    Parts::SetFacing(player, facing + turn);
    if ((state & re4::Ended) && g_hold.by < 0)
    {
        EndHold(c);
    }
}

// The RE4 hit of a noted one: the RE4 part of the sphere hit (the sphere's node's RE4 bone + 1: RE4's YARARE part numbers are
// its bones' + 1, the head 5), where it came from and how far
re4::Hit HitOf(uint32_t enemy, const PendingHit& noted, const Pack& pack, re4::World& world)
{
    re4::Hit hit;
    // RE4's weapon id of what the attacker holds (src/guest_weapons.h; 0 bare hands: a tackle, a partner's shove); a bullet
    // when it can't be told
    int weapon = noted.weapon >= 0 ? noted.weapon : noted.attacker ? GuestWeapons::Re4WeaponOf(noted.attacker) : -1;
    hit.weapon = weapon >= 0 ? weapon : 2;
    uint32_t table = rd32(enemy + Spheres);
    if (table && noted.sphere < rd8(enemy + SphereCount))
    {
        uint8_t node = rd8(table + SphereSize * noted.sphere + SphereNode);
        int bone = node < pack.nodeBone.size() ? pack.nodeBone[node] : -1;
        // the zombie's three spheres are the head (RE4's 4), the chest (1) and the hips (0): a hit on the hips is taken as a
        // thigh's, either side (RE4 tells them apart by its own parts, which an Outbreak model doesn't have yet)
        hit.part = bone == 0 ? ((world.Random() & 1) ? 0x13 : 0x17) : bone >= 0 ? bone + 1 : 0;
    }
    if (noted.attacker)
    {
        uint32_t a = noted.attacker + Place;
        hit.from = {ReadFloat(a) * 10.0f, ReadFloat(a + 4) * 10.0f, ReadFloat(a + 8) * 10.0f};
        float d2 = 0;
        for (uint32_t k = 0; k < 3; k++)
        {
            float d = (ReadFloat(a + 4 * k) - ReadFloat(enemy + Place + 4 * k)) * 10.0f;
            d2 += d * d;
        }
        hit.distance2 = d2;
        // its aim: its facing, and its gun's elevation (+0xBC8: 65536 a turn, up positive)
        constexpr uint32_t ElevationAt = 0xBC8;
        float f = Parts::Facing(noted.attacker);
        float up = static_cast<float>(static_cast<int16_t>(rd16(noted.attacker + ElevationAt))) * (2.0f * re4::Pi / 65536.0f);
        hit.direction = {std::sin(f) * std::cos(up), std::sin(up), std::cos(f) * std::cos(up)};
    }
    return hit;
}

// The module whose body and brain the record's class has (brains.txt; em10's when it names the class not)
std::string ModuleOf(uint32_t record)
{
    const ClassChoice* chosen = ChoiceOf(rd8(record + Class));
    return chosen ? chosen->module : "em10";
}

// The Plaga a record carries for its dead host (Slot::rider), or null
const Out25* RiderOf(uint32_t record)
{
    uint32_t n = (record - Enemies) / EnemySize;
    if (record < Enemies || n >= EnemyCount || (record - Enemies) % EnemySize != 0)
    {
        return nullptr;
    }
    return g_slots[n].rider ? PlagaOfKey(g_slots[n].rider) : nullptr;
}

// A hit on a record its host's Plaga has (Slot::rider): em25DmCk's, its life taken as em25SetDmVal takes it (twice the weapon's,
// the game having taken it once; the flash's 9999), the reaction the Plaga's
void RiderHit(uint32_t e, Slot& slot, re4::World& world)
{
    Out25* out = PlagaOfKey(slot.rider);
    if (out == nullptr)
    {
        return;
    }
    re4::Plaga& plaga = *out->plaga;
    re4::Hit hit = HitOf(e, slot.hit, *slot.pack, world);
    int before = plaga.hp, now = static_cast<int16_t>(rd16(e + Hp));
    plaga.hp = before - 2 * std::max(before - now, 0);
    if (hit.weapon == 0x17 || hit.weapon == 0x2A)
    {
        plaga.hp = 0;
    }
    OutbreakWorld its(out->host, PackOf("em25"));
    plaga.Hit(its, hit);
    wr16(e + Hp, static_cast<uint16_t>(std::max(plaga.hp, -1)));
    if (Logging())
    {
        fprintf(stderr, "re4 enemies: plaga %d hit (weapon %d, hp %d -> %d) -> %d %#x\n", out->key, hit.weapon, before, plaga.hp,
                plaga.group, plaga.routine);
    }
}

// A ridden record's hit spheres (their places this frame, +0x1DC: the game's from its nodes, which are the host's lying apart)
// put on the Plaga's body: its head (bone 3), its middle (1) and its tail's root (26), in centimetres
void RiderSpheres(uint32_t e, const Slot& slot)
{
    Out25* out = PlagaOfKey(slot.rider);
    uint32_t places = rd32(e + SpherePlaces);
    if (out == nullptr || places == 0 || out->plaga->pose.empty())
    {
        return;
    }
    const re4::Plaga& plaga = *out->plaga;
    re4::effects::Mtx frame = plaga.Frame();
    static const int Parts[] = {3, 1, 26};
    for (uint32_t k = 0; k < rd8(e + SphereCount) && k < 3; k++)
    {
        size_t bone = std::min<size_t>(static_cast<size_t>(Parts[k]), plaga.pose.size() - 1);
        re4::Vec3 at = re4::effects::Apply(frame, {plaga.pose[bone][0][3], plaga.pose[bone][1][3], plaga.pose[bone][2][3]});
        for (uint32_t i = 0; i < 3; i++)
        {
            WriteFloat(places + 12 * k + 4 * i, at[i] / 10.0f);
        }
    }
}

// The objects a brain hangs on its body (Enemy::Objects: em3c's parasite and its tentacles), drawn as RE4's own models
// (Re4Effects::ShowPosed, the pack's objects.efm loaded on first use)
void DrawObjects(uint32_t n, const Slot& slot)
{
    if (slot.pack == nullptr || slot.pack->objects.empty() || !slot.brain)
    {
        return;
    }
    static std::set<std::string> loaded;
    if (loaded.insert(slot.pack->module).second)
    {
        Re4Effects::LoadModels(slot.pack->folder / "objects.efm");
    }
    std::vector<re4::Enemy::DrawnObject> objects;
    slot.brain->Objects(objects);
    for (size_t i = 0; i < objects.size(); i++)
    {
        auto found = slot.pack->objects.find(objects[i].entry);
        if (found == slot.pack->objects.end() || objects[i].bones.size() != found->second.bones.size())
        {
            continue;
        }
        std::vector<float> bones(12 * objects[i].bones.size());
        for (size_t b = 0; b < objects[i].bones.size(); b++)
        {
            for (int r = 0; r < 3; r++)
            {
                for (int k = 0; k < 4; k++)
                {
                    bones[12 * b + 4 * static_cast<size_t>(r) + static_cast<size_t>(k)] = objects[i].bones[b][static_cast<size_t>(r)][static_cast<size_t>(k)];
                }
            }
        }
        Re4Effects::ShowPosed(0x3C000000u | (n << 8) | static_cast<uint32_t>(i), found->second.model, bones.data(),
                              static_cast<int>(objects[i].bones.size()), objects[i].fade);
    }
}

// The record's body: one of its module's RE4 models (its node count the module pack's), a zombie's own, or neither
Body BodyOf(uint32_t record, Pack* pack)
{
    uint32_t model = rd32(record + Model);
    uint32_t table = model ? rd32(model) : 0;
    uint32_t root = table ? rd32(table) : 0;
    if (pack == nullptr || root == 0)
    {
        return Body::None;
    }
    uint32_t nodes = rd32(root + NodeCount) >> 16;
    if (nodes == pack->nodeBone.size())
    {
        return Body::Re4;
    }
    return rd8(record + Kind) == ZombieKind && nodes == ZombieNodes ? Body::Zombie : Body::None;
}

// Whether RE4's Ganado is its brain: as the Studio's build chose for its class (brains.txt), else an RE4 body's own
// Whether an enemy on Outbreak's brain dies as RE4's Ganado does (a killing hit hands it to the Ganado's death routines: the
// head shot off, blown down, collapsing as RE4's do): as the Studio's build chose for its class, else so
bool Re4Deaths(uint32_t record)
{
    const ClassChoice* chosen = ChoiceOf(rd8(record + Class));
    return chosen ? chosen->re4Deaths : true;
}

bool Re4Brain(uint32_t record, Body body)
{
    const ClassChoice* chosen = ChoiceOf(rd8(record + Class));
    return chosen ? chosen->re4Brain : body == Body::Re4;
}

void Call(Ps2Cpu* c, uint32_t at, uint32_t a0, uint32_t a1 = 0, uint32_t a2 = 0)
{
    c->r[4].sd[0] = static_cast<int32_t>(a0);
    c->r[5].sd[0] = static_cast<int32_t>(a1);
    c->r[6].sd[0] = static_cast<int32_t>(a2);
    ps2_call(c, at);
}

// The skeleton's nodes' local matrices for the pose (RE4's world matrices of its bones, model space, millimetres): a node's
// turn and place relative to its parent node, places in Outbreak's centimetres
void WriteLocals(const Pack& pack, uint32_t table, const std::vector<re4::Mat4>& world, bool headLost, bool weaponShown, Body body,
                 const re4::Enemy* brain, const re4::Mat4* corpse = nullptr)
{
    // A zombie's own body: its first 22 nodes are laid out as the RE4 models' (tools/guest/outbreak_enemy.py's LAYOUT, and its
    // AHI's parents read in the bar), its own bone lengths kept: only the turns are RE4's, and the hips' place RE4's scaled
    // from the RE4 pelvis's height to the zombie's hips (110 cm: tools/bh_motion.py)
    const bool zombie = body == Body::Zombie;
    constexpr size_t ZombieLaidOut = 22;
    constexpr float ZombieHips = 110.0f;
    const float hipsScale = zombie ? ZombieHips / std::max(1.0f, pack.bones[0].rest[1] / 10.0f) : 1.0f;
    // a lost head (em10LostHead): the head bone (RE4's 4) and everything on it drawn shrunk to nothing
    constexpr int HeadBone = 4;
    auto onHead = [&](int bone) {
        for (int b = bone; b >= 0; b = pack.bones[static_cast<size_t>(b)].parent)
        {
            if (b == HeadBone)
            {
                return true;
            }
        }
        return false;
    };
    size_t count = pack.nodeBone.size();
    std::vector<re4::Mat4> node(count);
    for (size_t i = 0; i < count; i++)
    {
        re4::Mat4& m = node[i];
        m = {};
        m[0][0] = m[1][1] = m[2][2] = m[3][3] = 1.0f;
        int bone = pack.nodeBone[i];
        if (bone == Hips)
        {
            for (int r = 0; r < 3; r++)
            {
                m[r][3] = world[0][r][3] / 10.0f * hipsScale;
            }
        }
        else if (bone == WeaponNode && pack.nodeParent[i] >= 0)
        {
            m = node[static_cast<size_t>(pack.nodeParent[i])];     // on its hand's node as it was bound (re4_as_enemy's enemy_nodes)
        }
        else if (bone >= 0 && static_cast<size_t>(bone) < world.size())
        {
            m = world[static_cast<size_t>(bone)];
            for (int r = 0; r < 3; r++)
            {
                m[r][3] /= 10.0f;
            }
        }
    }
    if (corpse != nullptr)
    {
        // a host lying where it fell while its Plaga has the record: its model space moved by the record's place and facing against
        // the corpse's (centimetres)
        for (size_t i = 0; i < count; i++)
        {
            if (pack.nodeBone[i] == -1)
            {
                continue;
            }
            re4::Mat4 m = node[i];
            for (int r = 0; r < 3; r++)
            {
                for (int k = 0; k < 4; k++)
                {
                    node[i][r][k] = (*corpse)[r][0] * m[0][k] + (*corpse)[r][1] * m[1][k] + (*corpse)[r][2] * m[2][k] + (k == 3 ? (*corpse)[r][3] : 0.0f);
                }
            }
        }
    }
    re4::Mat4 turn;
    if (brain != nullptr && brain->BodyTurn(turn))
    {
        // its body turned beyond its facing (on a wall, on a ceiling): every bone turned about its feet
        for (size_t i = 0; i < count; i++)
        {
            if (pack.nodeBone[i] == -1)
            {
                continue;
            }
            re4::Mat4 m = node[i];
            for (int r = 0; r < 3; r++)
            {
                for (int k = 0; k < 4; k++)
                {
                    node[i][r][k] = turn[r][0] * m[0][k] + turn[r][1] * m[1][k] + turn[r][2] * m[2][k];
                }
            }
        }
    }
    size_t last = zombie ? std::min(count, ZombieLaidOut) : count;
    for (size_t i = 2; i < last; i++)    // nodes 0 and 1, the roots, stay where the game has them
    {
        const re4::Mat4& p = node[static_cast<size_t>(pack.nodeParent[i])];
        const re4::Mat4& m = node[i];
        float r[3][3], t[3];
        for (int a = 0; a < 3; a++)
        {
            for (int b = 0; b < 3; b++)
            {
                r[a][b] = p[0][a] * m[0][b] + p[1][a] * m[1][b] + p[2][a] * m[2][b];   // the parent's turn transposed times the node's
            }
            t[a] = p[0][a] * (m[0][3] - p[0][3]) + p[1][a] * (m[1][3] - p[1][3]) + p[2][a] * (m[2][3] - p[2][3]);
        }
        uint32_t at = rd32(table + 4 * static_cast<uint32_t>(i)) + NodeLocal;
        int bone = pack.nodeBone[i];
        // a lost head (and what hangs on it), and a weapon out of the hand (thrown, dropped), drawn shrunk to nothing
        // ... and a set's copies while its model isn't shown
        int set = i < pack.nodeSet.size() ? pack.nodeSet[i] : 0;
        float size = (headLost && bone >= 0 && onHead(bone)) || (bone == WeaponNode && !weaponShown) ||
                             (set != 0 && brain && !brain->SetShown(set)) || (brain && brain->Hidden())
                         ? 0.001f
                         : 1.0f;
        // its size (cEm::scale) on the hips' node, so on everything under it
        const float scale = bone == Hips && brain ? brain->Scale() : 1.0f;
        size *= scale;
        const re4::Vec3 own = bone >= 0 && brain ? brain->BoneScale(bone) : re4::Vec3{1.0f, 1.0f, 1.0f};
        for (int row = 0; row < 3; row++)
        {
            for (int k = 0; k < 3; k++)
            {
                wr32(at + 16 * row + 4 * k, std::bit_cast<uint32_t>(r[k][row] * size * own[static_cast<size_t>(row)]));     // a row: where an axis points
            }
        }
        if (zombie && bone != Hips)
        {
            continue;     // its own bone's length
        }
        for (int k = 0; k < 3; k++)
        {
            wr32(at + 0x30 + 4 * k, std::bit_cast<uint32_t>(t[k] * scale));
        }
    }
}

// Outbreak's zombie frame up to its routine (game_00664290, as recompiled): last frame's place and turn kept, its hit taken
// (and the reaction Outbreak would start for it not started: the Ganado has its own), whether it stands in the room, its flags
void FrameBefore(Ps2Cpu* c, uint32_t e)
{
    for (uint32_t k = 0; k < 3; k++)
    {
        wr32(e + 68 + 4 * k, rd32(e + 56 + 4 * k));
    }
    for (uint32_t k = 0; k < 4; k++)
    {
        wr16(e + 160 + 2 * k, rd16(e + 144 + 2 * k));
    }
    wr16(e + 1354, 16);
    wr8(e + OffFloor, 0);
    wr8(e + 3202, 0);
    wr8(e + 50, 0);
    wr8(e + 3126, 0);
    Call(c, 0x579A40, e, rd32(e + 36));
    Call(c, 0x60EB00, e);
    if (rd8(e + 319))
    {
        Call(c, 0x678750, e, 0);
        if (c->r[2].uw[0] != 0)
        {
            Call(c, 0x6782F0, e);
        }
    }
    // in the room: the place 200 above it looked up (129 the answer)
    uint32_t sp = c->r[29].uw[0] - 64;
    c->r[29].sd[0] = static_cast<int32_t>(sp);
    WriteFloat(sp + 32, ReadFloat(e + 56));
    WriteFloat(sp + 36, ReadFloat(e + 60) + 200.0f);
    WriteFloat(sp + 40, ReadFloat(e + 64));
    Call(c, 0x5E5B40, sp + 32, sp + 47, 129);
    wr8(e + 3453, rd8(sp + 47) == 129 ? 1 : 0);
    c->r[29].sd[0] = static_cast<int32_t>(sp + 64);
    Call(c, 0x67A960, e);
    wr8(e + 3113, rd8(e + 2979));
    uint32_t flags = rd32(e + 3220);
    int16_t hp = static_cast<int16_t>(rd16(e + 1348));
    if (hp <= 0 || ((rd8(e + 2971) & 1) && rd8(e + 2990)))
    {
        flags |= 1;
        flags = hp > 0 ? flags & ~0x200u : flags | 0x200u;
    }
    else
    {
        flags &= ~1u & ~0x200u;
    }
    flags &= ~2312u;
    if (rd8(e + 4) == 6)
    {
        flags |= 0x10;
    }
    wr32(e + 3220, flags);
}

// ... and after it: its movement (the velocity left 0: the Ganado has moved it already), its collision and the rest
void FrameAfter(Ps2Cpu* c, uint32_t e)
{
    if (static_cast<int8_t>(rd8(e + 1)) == 1)
    {
        Call(c, 0x5516D0, e);
    }
    if (rd8(e + 3202) == 0)
    {
        Call(c, 0x62CA30, e);
    }
    Call(c, 0x6031B0, e);
    Call(c, 0x577870, e, 0x6E4C78, e + 3356);
    Call(c, 0x6798F0, e);
    Call(c, 0x576690, e, static_cast<uint32_t>(static_cast<int8_t>(rd8(e + 3126))));
    Call(c, 0x664570, e);
}
}

void EnemyFrame(Ps2Cpu* c, Ps2Function original)
{
    uint32_t e = c->r[4].uw[0];
    uint32_t n = (e - Enemies) / EnemySize;
    Slot* taken = n < EnemyCount && (e - Enemies) % EnemySize == 0 ? &g_slots[n] : nullptr;
    uint8_t stage = rd8(e + Stage);
    // (no RE4 brain is taken in network play, nor in a scenario played as the untouched game: the enemy is the game's own)
    bool single = taken && rd8(Parts::Game().playMode) == 0 && !Mods::Original();
    std::string module = single ? ModuleOf(e) : std::string();
    Pack* pack = single ? PackOf(module) : nullptr;
    Body body = pack ? BodyOf(e, pack) : Body::None;
    if (body == Body::None)
    {
        original(c);
        return;
    }
    taken->body = body;
    taken->pack = pack;
    if (taken->brain == nullptr || taken->model != rd32(e + Model))
    {
        taken->re4Death = false;
    }
    // (a module whose bodies have no motions isn't a scene's to run, RE4's boxes: its brain runs from the game's first frame of
    // it on, whatever the record it was copied from: the bar's dead customers wait in their scene until they rise. That first
    // frame is the game's own: the record isn't drawn without it)
    const bool sceneFree = re4::SceneIdle(module) == re4::NoSceneMotion;
    if (!taken->re4Death && (!Re4Brain(e, body) || (taken->brain == nullptr && (stage == StageMade || (stage == StageScene && !sceneFree)))))
    {
        // Outbreak's brain (its own, or a scene's for now): Outbreak runs it; an RE4 body shows the RE4 motion for what it does
        original(c);
        if (taken->hit.noted && static_cast<int16_t>(rd16(e + Hp)) <= 0 && Re4Deaths(e) && stage != StageScene)
        {
            // killed: from now on it dies as RE4's Ganado does (the hit is its reaction's, on the frame after)
            taken->re4Death = true;
            taken->model = rd32(e + Model);
            ForgetHost(taken->brain.get());
            taken->brain = std::make_unique<re4::Ganado>(0, static_cast<int16_t>(rd16(e + Hp)), n);
            taken->brain->facing = Parts::Facing(e);
            if (taken->world.empty() || body == Body::Zombie)
            {
                // posed by the Ganado from here: start its motion blend from the zombie's own pose (RE4's MotionSetCore
                // blends from the pose there is) by a still frame of the idle
                taken->brain->motion.Set(pack->MotionOf(5), nullptr, 0, 0, 0);
            }
            if (Logging())
            {
                fprintf(stderr, "re4 enemies: enemy %u killed on Outbreak's brain: it dies as RE4's Ganado does\n", n);
            }
            return;
        }
        taken->hit.noted = false;
        taken->world.clear();
        if (body == Body::Re4)
        {
            // the motion for what Outbreak has it doing (em10's), else its module's idle
            int idle = re4::SceneIdle(ModuleOf(e));
            if (idle == re4::NoSceneMotion)
            {
                return;
            }
            ActionMotion wanted = idle < 0 ? ActionMotionFor(e) : ActionMotion{idle, re4::Loop};
            if (wanted.motion != taken->sceneMotion)
            {
                taken->scene.Set(pack->MotionOf(wanted.motion), nullptr, 10, wanted.flags, 0);
                taken->sceneMotion = wanted.motion;
            }
            re4::Vec3 travel;
            float turn;
            taken->scene.Move(travel, turn);
            taken->model = rd32(e + Model);
            taken->scene.Pose(pack->bones, pack->flip, taken->world);
        }
        return;
    }
    Slot& slot = g_slots[n];
    uint32_t model = rd32(e + Model);
    if ((slot.model != model || slot.brain == nullptr) && !slot.re4Death)
    {
        ForgetHost(slot.brain.get());
        const ClassChoice* choice = ChoiceOf(rd8(e + Class));
        slot.brain = re4::MakeEnemy(module, choice ? choice->type : 0, static_cast<int16_t>(rd16(e + Hp)), n);
        if (slot.brain == nullptr)
        {
            static bool told = false;
            if (!told)
            {
                fprintf(stderr, "re4 enemies: %s has no brain here yet: its enemies stay Outbreak's\n", module.c_str());
                told = true;
            }
            original(c);
            return;
        }
        slot.model = model;
        slot.brain->facing = Parts::Facing(e);
        if (const ClassChoice* chosen = choice)
        {
            slot.brain->set = chosen->set;
            slot.brain->flag = chosen->flag;
            slot.brain->item = chosen->item;
            slot.brain->itemCount = chosen->itemCount;
        }
        if (re4::Ganado* ganado = slot.brain->AsGanado(); ganado && body == Body::Re4)
        {
            // an RE4 body holds its class's weapon, or the pack's for a class brains.txt leaves out (a zombie's body holds none)
            const ClassChoice* chosen = ChoiceOf(rd8(e + Class));
            ganado->weapon = chosen ? chosen->weapon : pack->weapon;
            ganado->parasiteCarrier = chosen && chosen->parasite == "em25";
        }
        if (Logging())
        {
            if (slot.brain->AsGanado())
            {
                fprintf(stderr, "re4 enemies: enemy %u is a Ganado (%s body, class %u)\n", n, body == Body::Re4 ? "an RE4" : "a zombie's",
                        rd8(e + Class));
            }
            else
            {
                fprintf(stderr, "re4 enemies: enemy %u is RE4's %s (class %u)\n", n, module.c_str(), rd8(e + Class));
            }
        }
    }
    re4::Enemy& ganado = *slot.brain;
    g_cpu = c;
    FrameBefore(c, e);
    // the Ganado's frame: from where Outbreak has it (after its collision last frame) and with the hit points it has
    ganado.place = {ReadFloat(e + Place) * 10.0f, ReadFloat(e + Place + 4) * 10.0f, ReadFloat(e + Place + 8) * 10.0f};
    int hpBefore = static_cast<int16_t>(rd16(e + Hp));
    const int hpLast = ganado.hp;     // as its last frame left it: the game's weapon damage since is what it took
    ganado.hp = hpBefore;
    int routine = ganado.routine, group = ganado.group;
    OutbreakWorld world(static_cast<int>(n), pack);
    if (slot.rider)
    {
        // its Plaga has the record: the host lies where it fell, dead; the record's hits are the Plaga's
        ganado.place = slot.corpsePlace;
        ganado.hp = std::min(ganado.hp, -1);
        if (slot.hit.noted)
        {
            slot.hit.noted = false;
            RiderHit(e, slot, world);
        }
    }
    else if (slot.hit.noted)
    {
        slot.hit.noted = false;
        bool hadHead = !ganado.headLost;
        re4::Hit hit = HitOf(e, slot.hit, *pack, world);
        hit.taken = std::max(hpLast - hpBefore, 0);
        ganado.Hit(world, hit);
        // RE4's effects of the hit, as em10DmCk leaves them: em10LostHead's bursts when this hit took the head, else
        // em10BloodSet's blood where it landed (PlaysHitEffects: these hits' effects are played here, not by the weapons)
        Re4Effects::EnemyHit(e, slot.hit.sphere, hit.weapon, hit.from.data(), hit.distance2 < SixMetres2, hadHead && ganado.headLost);
        if (Logging())
        {
            fprintf(stderr, "re4 enemies: enemy %u hit (sphere %u, weapon %d, hp %d) -> %d %#x%s\n", n, slot.hit.sphere, hit.weapon,
                    hpBefore, ganado.group, ganado.routine, ganado.headLost ? ", its head lost" : "");
        }
    }
    re4::Vec3 travel;
    ganado.Step(world, travel);
    if (Logging())
    {
        uint32_t shown = 0;
        for (int set = 1; set < 32; set++)
        {
            shown |= ganado.SetShown(set) ? 1u << set : 0u;
        }
        if (shown != slot.setsShown && slot.setsShown != ~0u)
        {
            fprintf(stderr, "re4 enemies: enemy %u shows its model sets %#x (was %#x)\n", n, shown, slot.setsShown);
        }
        slot.setsShown = shown;
    }
    if (slot.rider)
    {
        // (the record's place, facing and life are the Plaga's: PlagasFrame's)
        for (uint32_t k = 0; k < 3; k++)
        {
            WriteFloat(e + Velocity + 4 * k, 0.0f);
        }
    }
    else
    {
        if (ganado.hp != hpBefore)
        {
            wr16(e + Hp, static_cast<uint16_t>(std::max(ganado.hp, -1)));
        }
        for (uint32_t k = 0; k < 3; k++)
        {
            WriteFloat(e + Place + 4 * k, ReadFloat(e + Place + 4 * k) + travel[k] / 10.0f);
            WriteFloat(e + Velocity + 4 * k, 0.0f);
        }
        Parts::SetFacing(e, ganado.facing);
    }
    wr8(e + OffFloor, ganado.Airborne() ? 1 : 0);
    // its radius against the walls (+0x1B8, centimetres: measured, 50 for every character; a Novistador kept 17 cm off a wall with
    // it at 2, 65 cm with it as it was) by its brain's mode, the game's own kept to put back
    const float radius = ganado.WallRadius();
    if (radius >= 0.0f)
    {
        if (!slot.wallRadiusSet)
        {
            slot.wallRadius = ReadFloat(e + WallRadius);
            slot.wallRadiusSet = true;
        }
        WriteFloat(e + WallRadius, radius / 10.0f);
    }
    else if (slot.wallRadiusSet)
    {
        WriteFloat(e + WallRadius, slot.wallRadius);
        slot.wallRadiusSet = false;
    }
    if (ganado.SetAside() || ganado.Untargetable())
    {
        wr32(e + EnemyFlags, rd32(e + EnemyFlags) | (ganado.SetAside() ? SetAsideFlag : 0u) | (ganado.Untargetable() ? UntargetableFlag : 0u));
    }
    ganado.motion.Pose(pack->bones, pack->flip, slot.world);
    if (slot.world.empty())
    {
        // a body without motions (RE4's boxes): its bones at rest
        slot.world.assign(pack->bones.size(), re4::Mat4{});
        for (size_t i = 0; i < pack->bones.size(); i++)
        {
            re4::Mat4& m = slot.world[i];
            m[0][0] = m[1][1] = m[2][2] = m[3][3] = 1.0f;
            const re4::Bone& b = pack->bones[i];
            for (int r = 0; r < 3; r++)
            {
                m[r][3] = b.rest[r] + (b.parent >= 0 ? slot.world[static_cast<size_t>(b.parent)][r][3] : 0.0f);
            }
        }
    }
    ganado.Repose(slot.world);
    ganado.pose = slot.world;
    MoveLeonsSide(c);
    if (Logging() && (ganado.routine != routine || ganado.group != group))
    {
        fprintf(stderr, "re4 enemies: enemy %u routine %d %#x -> %d %#x\n", n, group, routine, ganado.group, ganado.routine);
    }
    FrameAfter(c, e);
}

bool IsBox(uint32_t record)
{
    uint32_t n = (record - Enemies) / EnemySize;
    if (record < Enemies || n >= EnemyCount || (record - Enemies) % EnemySize != 0)
    {
        return false;
    }
    const Slot& slot = g_slots[n];
    return slot.brain && slot.model == rd32(record + Model) && slot.brain->hp > 0 && dynamic_cast<const re4::Box*>(slot.brain.get());
}

bool PartnersLeave(uint32_t record)
{
    uint32_t n = (record - Enemies) / EnemySize;
    if (record < Enemies || n >= EnemyCount || (record - Enemies) % EnemySize != 0)
    {
        return false;
    }
    const Slot& slot = g_slots[n];
    if (slot.brain && slot.model == rd32(record + Model))
    {
        return IsBox(record) || slot.brain->SetAside();
    }
    // before its brain's first frame (the partners look from the room's first): by its class's choice, a box or a snake in its
    // closed box (em24's set 0, its flag's bit 0 clear)
    const ClassChoice* chosen = ChoiceOf(rd8(record + Class));
    return chosen && chosen->re4Brain &&
           (chosen->module.rfind("et", 0) == 0 || (chosen->module == "em24" && chosen->set == 0 && !(chosen->flag & 1)));
}

void AimTarget(Ps2Cpu* c, Ps2Function original)
{
    constexpr uint32_t AimTargetAt = 0x24;
    const uint32_t character = c->r[4].uw[0];
    uint32_t hidden[EnemyCount];
    int count = 0;
    for (uint32_t n = 0; n < EnemyCount; n++)
    {
        uint32_t e = Enemies + EnemySize * n;
        if (rd8(e) && IsBox(e) && !(rd32(e + EnemyFlags) & UntargetableFlag))
        {
            wr32(e + EnemyFlags, rd32(e + EnemyFlags) | UntargetableFlag);
            hidden[count++] = e;
        }
    }
    if (count == 0)
    {
        original(c);
        return;
    }
    const uint64_t args[4] = {c->r[4].ud[0], c->r[5].ud[0], c->r[6].ud[0], c->r[7].ud[0]};
    original(c);
    for (int i = 0; i < count; i++)
    {
        wr32(hidden[i] + EnemyFlags, rd32(hidden[i] + EnemyFlags) & ~UntargetableFlag);
    }
    if (rd32(character + AimTargetAt) == 0 && character == Player())     // (the partners never aim at a box)
    {
        for (int k = 0; k < 4; k++)
        {
            c->r[4 + k].ud[0] = args[k];
        }
        original(c);
    }
}

// A record's node's place in the room (centimetres): its model's (+0x34) nodes from +0x820, a pointer each, the node's world place
// at +0x30 (as the game's 0x346E40 reads them); false for a record without them
bool NodePlace(uint32_t record, uint32_t node, float (&out)[3])
{
    uint32_t model = rd32(record + Model);
    uint32_t at = model && rd32(model + 0x820) ? rd32(model + 0x820 + 4 * node) : 0;
    if (at == 0)
    {
        return false;
    }
    for (uint32_t k = 0; k < 3; k++)
    {
        out[k] = ReadFloat(at + 0x30 + 4 * k);
    }
    return true;
}

void GunElevation(Ps2Cpu* c, Ps2Function original)
{
    // The game tilts a partner's gun at its target (0x346E40: from its node 0xB, the hand, to the target's aim node +0x551) and the
    // player's only by his pad: aimed at an RE4 enemy that sits low (a crate, a snake, a Colmillo, a Plaga on the floor) his
    // level shots go over it. So, his target an RE4 record whose aimed point is under his hand, his gun is tilted down at it as
    // the partners' are. The aimed point is the aim node's, or for a Plaga riding its host's record (whose nodes are the host's,
    // lying apart) the Plaga's middle
    constexpr uint32_t AimTargetAt = 0x24, Elevation = 0xBC8, AimPart = 0x551, Hand = 0xB;
    constexpr int16_t Most = 0x2000;
    const uint32_t character = c->r[4].uw[0];
    original(c);
    const uint32_t target = rd32(character + AimTargetAt);
    uint32_t n = (target - Enemies) / EnemySize;
    if (character != Player() || target < Enemies || n >= EnemyCount || (target - Enemies) % EnemySize != 0)
    {
        return;
    }
    const Slot& slot = g_slots[n];
    float at[3], hand[3];
    if (const Out25* plaga = RiderOf(target))
    {
        for (uint32_t k = 0; k < 3; k++)
        {
            at[k] = plaga->plaga->place[k] / 10.0f;
        }
        at[1] += 15.0f;
    }
    else if (!slot.brain || slot.model != rd32(target + Model) || !NodePlace(target, rd8(target + AimPart), at))
    {
        return;
    }
    if (!NodePlace(character, Hand, hand) || at[1] >= hand[1])
    {
        return;
    }
    float dx = at[0] - hand[0], dz = at[2] - hand[2];
    float turns = std::atan2(at[1] - hand[1], std::sqrt(dx * dx + dz * dz)) / (2.0f * re4::Pi);
    wr16(character + Elevation, static_cast<uint16_t>(std::clamp<int>(static_cast<int>(turns * 65536.0f), -Most, Most)));
}

void EnemySpheres(Ps2Cpu* c, Ps2Function original)
{
    uint32_t e = c->r[4].uw[0];
    original(c);
    uint32_t n = (e - Enemies) / EnemySize;
    if (e < Enemies || n >= EnemyCount || (e - Enemies) % EnemySize != 0)
    {
        return;
    }
    const Slot& slot = g_slots[n];
    if (slot.brain && slot.model == rd32(e + Model) && slot.brain->HitSpheres() < rd8(e + SphereCount))
    {
        wr8(e + SphereCount, static_cast<uint8_t>(slot.brain->HitSpheres()));
    }
    if (slot.rider)
    {
        // (after the game's own places, which are the lying host's nodes)
        RiderSpheres(e, slot);
    }
}

// A frame of each Plaga: its routine (in its host's world: the player's hold is the host's), on the floor its travel kept out of
// the walls and on the floor, posed, drawn; gone once it is back out of play off any host
void PlagasFrame()
{
    Pack* em25 = PackOf("em25");
    for (size_t i = 0; em25 && i < g_plagas.size();)
    {
        Out25& out = g_plagas[i];
        re4::Plaga& plaga = *out.plaga;
        if (plaga.Host() == nullptr && plaga.group == 1 && plaga.routine == 0 && plaga.step == 1)
        {
            g_plagas.erase(g_plagas.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        OutbreakWorld world(out.host, em25);
        int routine = plaga.routine, group = plaga.group;
        Slot* host = out.host >= 0 ? &g_slots[out.host] : nullptr;
        uint32_t record = Enemies + EnemySize * static_cast<uint32_t>(std::max(out.host, 0));
        bool alive = plaga.hp > 0 && plaga.group != 3;
        if (host && plaga.mode == 0 && alive && host->rider == 0 && host->brain && host->brain->group == 3 && rd8(record))
        {
            // out on the floor off its dead host: the host's record is its body for the game (its hits, the player's aim, the
            // room's collision), the host left lying where it fell
            host->rider = out.key;
            host->corpsePlace = host->brain->place;
            host->corpseFacing = host->brain->facing;
            for (uint32_t k = 0; k < 3; k++)
            {
                WriteFloat(record + Place + 4 * k, plaga.place[k] / 10.0f);
            }
            if (Logging())
            {
                fprintf(stderr, "re4 enemies: plaga %d takes enemy %d's record\n", out.key, out.host);
            }
        }
        bool riding = host && host->rider == out.key;
        if (riding)
        {
            // where the room's collision has left it
            plaga.place = {ReadFloat(record + Place) * 10.0f, ReadFloat(record + Place + 4) * 10.0f, ReadFloat(record + Place + 8) * 10.0f};
        }
        re4::Vec3 travel;
        plaga.Step(world, travel);
        re4::Vec3 to = {plaga.place[0] + travel[0], plaga.place[1] + travel[1], plaga.place[2] + travel[2]};
        if (riding || world.LineClear({plaga.place[0], plaga.place[1] + 300.0f, plaga.place[2]}, {to[0], plaga.place[1] + 300.0f, to[2]}))
        {
            plaga.place[0] = to[0], plaga.place[2] = to[2];      // (riding, the record's collision keeps it out of the walls)
        }
        plaga.place[1] = to[1];
        float floor;
        if (plaga.mode == 0 && world.FloorHeight(plaga.place, floor) && (plaga.place[1] < floor || plaga.group != 3))
        {
            plaga.place[1] = floor;      // (dying, it may sink below it)
        }
        if (Logging() && (plaga.routine != routine || plaga.group != group))
        {
            fprintf(stderr, "re4 enemies: plaga %d routine %d %#x -> %d %#x (at %.0f %.0f %.0f mm, facing %.2f)\n", out.key, group, routine,
                    plaga.group, plaga.routine, plaga.place[0], plaga.place[1], plaga.place[2], plaga.facing);
        }
        if (riding && plaga.hp > 0 && plaga.group != 3)
        {
            // the record is the Plaga's meanwhile: its place (the game's collision takes it on from there), facing and life
            for (uint32_t k = 0; k < 3; k++)
            {
                WriteFloat(record + Place + 4 * k, plaga.place[k] / 10.0f);
            }
            Parts::SetFacing(record, plaga.facing);
            wr16(record + Hp, static_cast<uint16_t>(plaga.hp));
        }
        else if (riding)
        {
            // dying (or gone): the record the host's corpse's again, where it lies
            for (uint32_t k = 0; k < 3; k++)
            {
                WriteFloat(record + Place + 4 * k, host->corpsePlace[k] / 10.0f);
            }
            Parts::SetFacing(record, host->corpseFacing);
            wr16(record + Hp, static_cast<uint16_t>(-1));
            host->rider = 0;
            if (Logging())
            {
                fprintf(stderr, "re4 enemies: plaga %d gives enemy %d's record back\n", out.key, out.host);
            }
        }
        plaga.motion.Pose(em25->bones, em25->flip, plaga.pose);
        if (plaga.shown && !plaga.pose.empty())
        {
            // each bone: the Plaga's frame times its posed matrix, squashed upright by Compress_y (em25ScaleCompress)
            re4::effects::Mtx frame = plaga.Frame();
            std::vector<float> bones(12 * plaga.pose.size());
            for (size_t b = 0; b < plaga.pose.size(); b++)
            {
                re4::effects::Mtx m{};
                for (int r = 0; r < 3; r++)
                {
                    for (int k = 0; k < 4; k++)
                    {
                        m[static_cast<size_t>(r)][static_cast<size_t>(k)] = plaga.pose[b][static_cast<size_t>(r)][static_cast<size_t>(k)];
                    }
                }
                m = re4::effects::Concat(frame, m);
                for (int r = 0; r < 3; r++)
                {
                    for (int k = 0; k < 4; k++)
                    {
                        bones[12 * b + 4 * static_cast<size_t>(r) + static_cast<size_t>(k)] =
                            m[static_cast<size_t>(r)][static_cast<size_t>(k)] * (r == 1 && k < 3 ? plaga.compressY : 1.0f);
                    }
                }
            }
            Re4Effects::ShowPosed(0x25000000u | static_cast<uint32_t>(out.key), Em25Model, bones.data(), static_cast<int>(plaga.pose.size()),
                                  plaga.fade);
        }
        i++;
    }
}

void ThrownFrame(Ps2Cpu*)
{
    if (!AnyPack())
    {
        return;
    }
    uint32_t frame = rd32(FrameCounter), room = rd32(AreaList);
    if (room != g_outRoom)
    {
        g_out.clear();
        g_plagas.clear();
        for (int& count : g_roomCounts)
        {
            count = 0;
        }
        for (uint32_t& from : g_roomSoundFrom)
        {
            from = 0;
        }
        g_outRoom = room;
    }
    if (frame == g_outFrame)
    {
        return;
    }
    g_outFrame = frame;
    for (size_t i = 0; i < g_out.size();)
    {
        Out& out = g_out[i];
        char module[8];
        snprintf(module, sizeof(module), "em%02x", out.thrown.module);
        OutbreakWorld world(-1, PackOf(module));
        if (!re4::Step(out.thrown, world))
        {
            g_out.erase(g_out.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        float m[3][4];
        for (int r = 0; r < 3; r++)
        {
            for (int k = 0; k < 4; k++)
            {
                m[r][k] = out.thrown.matrix[static_cast<size_t>(r)][static_cast<size_t>(k)];
            }
        }
        if (out.thrown.type != re4::Spat)
        {
            Re4Effects::ShowModel(out.key, WeaponModelBase + out.thrown.type, m, out.thrown.fade);
        }
        i++;
    }
    PlagasFrame();
}

void SkeletonWalk(Ps2Cpu* c, Ps2Function original)
{
    uint32_t root = c->r[4].uw[0];
    if (g_hold.headLost && (rd32(root + NodeIndex) & 0xFFFF) == 0)
    {
        uint32_t player = Player();
        if (static_cast<int16_t>(rd16(player + CharacterHp)) > 0)
        {
            g_hold.headLost = false;     // alive again (a new game, a continue)
        }
        else
        {
            uint32_t model = rd32(player + PlayerModel);
            uint32_t table = model ? rd32(model) : 0;
            if (table && rd32(table) == root)
            {
                // his head (node 21 of every character's skeleton: src/first_person.cpp's NodeHead) and what hangs on it
                // shrunk to nothing, its local turn scaled before the game walks it
                uint32_t head = rd32(table + 4 * PlayerHeadNode) + NodeLocal;
                for (uint32_t k = 0; k < 12; k++)
                {
                    if (k % 4 != 3)
                    {
                        wr32(head + 4 * k, std::bit_cast<uint32_t>(ReadFloat(head + 4 * k) * 0.001f));
                    }
                }
            }
        }
    }
    if ((rd32(root + NodeIndex) & 0xFFFF) == 0 && AnyPack())
    {
        for (uint32_t n = 0; n < EnemyCount; n++)
        {
            Slot& slot = g_slots[n];
            uint32_t record = Enemies + EnemySize * n;
            if (!slot.world.empty() && slot.pack && rd8(record) && rd32(record + Model) == slot.model && slot.model &&
                rd32(rd32(slot.model)) == root)
            {
                re4::Mat4 lying{};
                if (slot.rider)
                {
                    // the record is the Plaga's: the host drawn where it lies, its model space moved from the record's (cm)
                    float rf = Parts::Facing(record), cf = slot.corpseFacing;
                    float c = std::cos(cf - rf), s = std::sin(cf - rf), cr = std::cos(-rf), sr = std::sin(-rf);
                    float dx = slot.corpsePlace[0] / 10.0f - ReadFloat(record + Place), dz = slot.corpsePlace[2] / 10.0f - ReadFloat(record + Place + 8);
                    lying = {{{c, 0, s, cr * dx + sr * dz}, {0, 1, 0, slot.corpsePlace[1] / 10.0f - ReadFloat(record + Place + 4)},
                              {-s, 0, c, -sr * dx + cr * dz}, {0, 0, 0, 1}}};
                }
                DrawObjects(n, slot);
                WriteLocals(*slot.pack, rd32(slot.model), slot.world, slot.brain && slot.brain->headLost,
                            slot.brain == nullptr || slot.brain->WeaponShown(), slot.body, slot.brain.get(), slot.rider ? &lying : nullptr);
                break;
            }
        }
    }
    original(c);
}

void ControlStep(Ps2Cpu* c, Ps2Function next)
{
    uint32_t record = c->r[4].uw[0];
    if ((g_hold.by >= 0 || g_hold.playing) && record == Player())
    {
        // RE4's PlGachaMove: every new press counts (a direction, a button)
        uint32_t pressed = rd32(record + Parts::Game().pressed);
        g_hold.mash += std::min(3, std::popcount(pressed));
        wr32(record + Parts::Game().pressed, 0);
        wr32(record + Parts::Game().held, 0);
        for (uint32_t stick = 0; stick < 2; stick++)
        {
            wr32(record + Parts::Game().sticks + 8 * stick, 0xC0000000u);
            wr32(record + Parts::Game().sticks + 8 * stick + 4, 0);
        }
    }
    next(c);
}

void EnemyDamage(Ps2Cpu* c, Ps2Function next)
{
    uint32_t enemy = c->r[4].uw[0];
    uint32_t n = (enemy - Enemies) / EnemySize;
    if (n < EnemyCount && (enemy - Enemies) % EnemySize == 0 && g_slots[n].body != Body::None &&
        (static_cast<int16_t>(rd16(enemy + HitDamage)) > 0 || rd8(enemy + HitFlag)))
    {
        Slot& slot = g_slots[n];
        // (a record its host's Plaga has: the hit the Plaga's, RiderHit's)
        if (slot.brain && !slot.rider && (slot.re4Death || Re4Brain(enemy, slot.body)) && slot.brain->IgnoresHits())
        {
            // RE4 ignores the hit outright (its damage held off): the game takes none of the life it would
            wr16(enemy + HitDamage, 0);
            wr8(enemy + HitFlag, 0);
            if (Logging())
            {
                fprintf(stderr, "re4 enemies: enemy %u ignores a hit (%d %#x)\n", n, slot.brain->group, slot.brain->routine);
            }
        }
        else
        {
            slot.hit = {true, c->r[5].uw[0], rd8(enemy + HitSphere)};
        }
    }
    next(c);
}

bool InFire(uint32_t record)
{
    uint32_t n = (record - Enemies) / EnemySize;
    if (!AnyPack() || record < Enemies || n >= EnemyCount || (record - Enemies) % EnemySize != 0)
        return false;
    Slot& slot = g_slots[n];
    re4::Ganado* ganado = slot.brain ? slot.brain->AsGanado() : nullptr;
    if (ganado == nullptr || slot.pack == nullptr || !(slot.re4Death || Re4Brain(record, slot.body)))
        return false;
    // the fire's own hit, noted on its way here by EnemyDamage, is this fire: not a weapon's hit as well
    slot.hit.noted = false;
    // its life the record's (as its frame takes it), the fire's taken off it there
    ganado->hp = static_cast<int16_t>(rd16(record + Hp));
    OutbreakWorld world(static_cast<int>(n), slot.pack);
    bool took = ganado->InFire(world);
    wr16(record + Hp, static_cast<uint16_t>(std::max(ganado->hp, -1)));
    if (Logging() && took)
    {
        fprintf(stderr, "re4 enemies: enemy %u in fire -> %d %#x (hp %d)\n", n, ganado->group, ganado->routine, ganado->hp);
    }
    return true;
}

bool PlaysHitEffects(uint32_t record, bool killing)
{
    uint32_t n = (record - Enemies) / EnemySize;
    if (!AnyPack() || record < Enemies || n >= EnemyCount || (record - Enemies) % EnemySize != 0)
        return false;
    const Slot& slot = g_slots[n];
    if (slot.body == Body::None)
        return false;
    // run by the Ganado (its brain, or dying as it does), or about to be: a killing hit on Outbreak's brain with RE4's deaths
    return slot.re4Death || Re4Brain(record, slot.body) || (killing && Re4Deaths(record));
}

bool PartWorld(uint32_t record, int bone, float world[3][4])
{
    uint32_t n = (record - Enemies) / EnemySize;
    if (record < Enemies || n >= EnemyCount || (record - Enemies) % EnemySize != 0)
        return false;
    const Slot& slot = g_slots[n];
    if (slot.body == Body::None || bone < 0 || static_cast<std::size_t>(bone) >= slot.world.size())
        return false;
    // the bone's model-space matrix turned by the enemy's facing (re4_ganado's Turned: RotMatrix of ang.y) and moved to its place
    const re4::Mat4& m = slot.world[static_cast<std::size_t>(bone)];
    float facing = Parts::Facing(record), c = std::cos(facing), s = std::sin(facing);
    float place[3] = {ReadFloat(record + Place) * 10.0f, ReadFloat(record + Place + 4) * 10.0f, ReadFloat(record + Place + 8) * 10.0f};
    for (int col = 0; col < 4; col++)
    {
        world[0][col] = c * m[0][col] + s * m[2][col];
        world[1][col] = m[1][col];
        world[2][col] = -s * m[0][col] + c * m[2][col];
    }
    for (int row = 0; row < 3; row++)
        world[row][3] += place[row];
    return true;
}
}
