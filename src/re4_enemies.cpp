// Resident Evil 4's enemies in Outbreak (re4_enemies.h)
#include "re4_enemies.h"

#include "guest_weapons.h"
#include "re4_effects_game.h"
#include "re4_ganado.h"
#include "re4_objects_parts.h"
#include "re4_pack.h"
#include "re4_sound.h"

#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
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
constexpr uint32_t HitDamage = 0x138, HitSphere = 0x13E, HitFlag = 0x13F, Spheres = 0x1D8, SphereCount = 0x1E0;
constexpr uint32_t SphereSize = 20, SphereNode = 16;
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

// An enemy's pack (tools/guest/re4_as_enemy.py's write_pack): its RE4 skeleton, the bone each of its model's nodes is (and the
// node's parent), its module's motions and sequences by their number in the module's archive (the decomp's: entry + 4)
struct Pack
{
    std::filesystem::path folder;
    std::vector<re4::Bone> bones;
    std::vector<int> flip;     // each bone's partner on the other side (-1 itself), for mirrored motions
    std::vector<int> nodeBone, nodeParent;
    std::map<int, std::unique_ptr<re4::Motion>> motions;
    std::map<int, std::unique_ptr<re4::Sequence>> sequences;
    std::map<int, bool> ganadoBrain;   // brains.txt: an enemy class's brain, RE4's Ganado's (true) or Outbreak's own (false)
    std::map<int, bool> re4Deaths;     // ... and for Outbreak's brain whether it dies as RE4's Ganado does (on unless "no-re4-deaths")
    std::map<int, re4::GanadoWeapon> classWeapon;   // ... and what an RE4 body of that class holds (none unless "weapon ...")
    re4::GanadoWeapon weapon;          // weapon.txt: what an RE4 body of a class brains.txt leaves out holds
};

// A weapon as weapon.txt and brains.txt write it: its type (em10's Wep_type), its hand bone, its offset and its turn
std::istream& operator>>(std::istream& in, re4::GanadoWeapon& weapon)
{
    return in >> weapon.type >> weapon.bone >> weapon.offset[0] >> weapon.offset[1] >> weapon.offset[2] >> weapon.turn[0] >>
           weapon.turn[1] >> weapon.turn[2];
}

Pack* g_pack = nullptr;

// Each bone's partner on the other side of the body: the bone whose bind place is its own mirrored in x
std::vector<int> FlipTable(const std::vector<re4::Bone>& bones)
{
    size_t count = bones.size();
    std::vector<re4::Vec3> bind(count, re4::Vec3{});
    for (size_t i = 0; i < count; i++)
    {
        for (int b = static_cast<int>(i); b >= 0; b = bones[static_cast<size_t>(b)].parent)
        {
            for (int k = 0; k < 3; k++)
            {
                bind[i][k] += bones[static_cast<size_t>(b)].rest[k];
            }
        }
    }
    std::vector<int> flip(count, -1);
    for (size_t i = 0; i < count; i++)
    {
        if (std::fabs(bind[i][0]) < 1.0f)
        {
            continue;
        }
        for (size_t j = 0; j < count; j++)
        {
            if (j != i && std::fabs(bind[j][0] + bind[i][0]) < 1.0f && std::fabs(bind[j][1] - bind[i][1]) < 1.0f &&
                std::fabs(bind[j][2] - bind[i][2]) < 1.0f)
            {
                flip[i] = static_cast<int>(j);
            }
        }
    }
    return flip;
}

Pack* LoadPack()
{
    static bool tried = false;
    if (tried)
    {
        return g_pack;
    }
    tried = true;
    if (Re4Pack::Folder().empty())
    {
        return nullptr;
    }
    auto pack = std::make_unique<Pack>();
    pack->folder = Re4Pack::Folder() / "em10";
    std::string folder = pack->folder.string();
    std::ifstream bones(pack->folder / "bones.txt"), nodes(pack->folder / "nodes.txt");
    re4::Bone b;
    while (bones >> b.parent >> b.rest[0] >> b.rest[1] >> b.rest[2])
    {
        pack->bones.push_back(b);
    }
    int bone, parent;
    while (nodes >> bone >> parent)
    {
        pack->nodeBone.push_back(bone);
        pack->nodeParent.push_back(parent);
    }
    if (pack->bones.empty() || pack->nodeBone.empty())
    {
        fprintf(stderr, "re4 enemies: %s has no bones.txt or nodes.txt (tools/guest/re4_as_enemy.py writes them)\n", folder.c_str());
        return nullptr;
    }
    pack->flip = FlipTable(pack->bones);
    std::ifstream weapon(pack->folder / "weapon.txt");
    weapon >> pack->weapon;
    // brains.txt (written by the Studio's build): a line a class, "CLASS ganado" or "CLASS outbreak", then optionally
    // "no-re4-deaths" (for Outbreak's brain: it dies as Outbreak's zombie does, not as RE4's Ganado) and "weapon ..." (what its
    // RE4 body holds, as weapon.txt writes it)
    std::ifstream brains(pack->folder / "brains.txt");
    std::string line;
    while (std::getline(brains, line))
    {
        std::istringstream words(line);
        int cls;
        std::string brain;
        if (words >> cls >> brain)
        {
            pack->ganadoBrain[cls] = brain == "ganado";
            pack->re4Deaths[cls] = true;
            re4::GanadoWeapon& held = pack->classWeapon[cls];
            std::string word;
            while (words >> word)
            {
                if (word == "no-re4-deaths")
                {
                    pack->re4Deaths[cls] = false;
                }
                else if (word != "weapon" || !(words >> held))
                {
                    fprintf(stderr, "re4 enemies: brains.txt: class %d: \"%s\" is not a choice, line left out\n", cls, word.c_str());
                    pack->ganadoBrain.erase(cls), pack->re4Deaths.erase(cls), pack->classWeapon.erase(cls);
                    break;
                }
            }
        }
    }
    fprintf(stderr, "re4 enemies: %zu bones, %zu nodes from %s\n", pack->bones.size(), pack->nodeBone.size(), folder.c_str());
    g_pack = pack.release();
    return g_pack;
}

std::vector<std::uint8_t> ReadEntry(const Pack& pack, int number, const char* extension)
{
    char name[24];
    snprintf(name, sizeof(name), "%03d.%s", number - 4, extension);
    std::ifstream in(pack.folder / "motions" / name, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

const re4::Motion* MotionOf(Pack& pack, int number)
{
    auto& slot = pack.motions[number];
    if (slot == nullptr)
    {
        auto bytes = ReadEntry(pack, number, "fcv");
        auto motion = std::make_unique<re4::Motion>();
        std::string error;
        if (bytes.empty() || !motion->Parse(bytes, error))
        {
            fprintf(stderr, "re4 enemies: motion %#x: %s\n", number, bytes.empty() ? "not in the pack" : error.c_str());
            return nullptr;
        }
        slot = std::move(motion);
    }
    return slot.get();
}

const re4::Sequence* SequenceOf(Pack& pack, int number)
{
    auto& slot = pack.sequences[number];
    if (slot == nullptr)
    {
        auto bytes = ReadEntry(pack, number, "seq");
        auto sequence = std::make_unique<re4::Sequence>();
        std::string error;
        if (bytes.empty() || !sequence->Parse(bytes, error))
        {
            fprintf(stderr, "re4 enemies: sequence %#x: %s\n", number, bytes.empty() ? "not in the pack" : error.c_str());
            return nullptr;
        }
        slot = std::move(sequence);
    }
    return slot.get();
}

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
    std::unique_ptr<re4::Ganado> ganado;
    std::vector<re4::Mat4> world;
    re4::MotionPlayer scene;   // in a scene's hands: the RE4 motion for what Outbreak has it doing
    int sceneMotion = -1;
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
    explicit OutbreakWorld(int self) : m_self(self) {}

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
    // nothing of the room's walls between (the walls file's triangles crossed at the height of `from`)
    bool LineClear(const re4::Vec3& from, const re4::Vec3& to) override
    {
        return !Parts::WallBetween(from[0] / 10.0f, from[2] / 10.0f, to[0] / 10.0f, to[2] / 10.0f, from[1] / 10.0f, 0, 0);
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
            if (s.ganado && s.ganado.get() != &self && s.ganado->hp > 0)
            {
                float dx = s.ganado->place[0] - self.place[0], dy = s.ganado->place[1] - self.place[1], dz = s.ganado->place[2] - self.place[2];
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
            if (s.ganado && s.ganado.get() != &self && s.ganado->hp > 0)
            {
                float dx = s.ganado->place[0] - player[0], dz = s.ganado->place[2] - player[2];
                count += dx * dx + dz * dz < distance * distance;
            }
        }
        return count;
    }
    bool OtherGanadoFinding(const re4::Ganado& self) override
    {
        for (const Slot& s : g_slots)
        {
            if (s.ganado && s.ganado.get() != &self && s.ganado->hp > 0 && s.ganado->routine == 0x0D)
            {
                return true;
            }
        }
        return false;
    }
    const re4::Motion* MotionOf(int number) override { return Re4Enemies::MotionOf(*g_pack, number); }
    const re4::Sequence* SequenceOf(int number) override { return Re4Enemies::SequenceOf(*g_pack, number); }
    void HoldPlayer(HeldMotion motion) override
    {
        uint32_t player = Player();
        // the character's own side of the hold: Leon's on the men, Ada's on the women (tools/guest/re4_player_motion.py's
        // GRAB_MOTIONS, the same ids in every character's banks)
        // the holds' and the chainsaw's (Parts::ChainsawMotionId: struggling, breaking free, the overhead decapitation, the
        // failed struggle's death) in every character's banks
        uint32_t who = Parts::Character(player);
        uint16_t id = motion <= HeldMotion::BreakFree
                          ? Parts::HeldMotionId(who, static_cast<int>(motion))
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
        int side = motion <= HeldMotion::BreakFree ? LeonsSides + static_cast<int>(motion)
                                                   : SawSides[static_cast<int>(motion) - static_cast<int>(HeldMotion::SawStruggle)];
        g_hold.side.Set(side ? Re4Enemies::MotionOf(*g_pack, side) : nullptr, nullptr, 0, re4::MoveByRoot, 0);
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
    std::uint32_t Sound(int block, int number, const re4::Vec3* at) override
    {
        static const Re4Sound::Bank Own{"em10.snd", 8}, Room{"r101.snd", 6, "r101.stb"};
        float place[3];
        if (at)
        {
            place[0] = (*at)[0] / 10.0f, place[1] = (*at)[1] / 10.0f, place[2] = (*at)[2] / 10.0f;
        }
        std::uint32_t id = Re4Sound::Play(block == 8 ? Own : Room, static_cast<uint16_t>(number), at ? place : nullptr);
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
            if (s.ganado && s.ganado.get() != &self && s.ganado->hp > 0 && s.ganado->group == 1 &&
                (s.ganado->routine == DoorAttack || s.ganado->routine == WindowAttack))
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
        if (slot.ganado == nullptr || !rd8(e) || slot.ganado->hp <= 0)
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
re4::Hit HitOf(uint32_t enemy, const PendingHit& noted, re4::World& world)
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
        int bone = node < g_pack->nodeBone.size() ? g_pack->nodeBone[node] : -1;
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
    }
    return hit;
}

// The record's body: one of the pack's RE4 models (its node count the pack's), a zombie's own, or neither
Body BodyOf(uint32_t record)
{
    Pack* pack = LoadPack();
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
    auto chosen = g_pack->re4Deaths.find(rd8(record + Class));
    return chosen != g_pack->re4Deaths.end() ? chosen->second : true;
}

bool GanadoBrain(uint32_t record, Body body)
{
    auto chosen = g_pack->ganadoBrain.find(rd8(record + Class));
    return chosen != g_pack->ganadoBrain.end() ? chosen->second : body == Body::Re4;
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
void WriteLocals(const Pack& pack, uint32_t table, const std::vector<re4::Mat4>& world, bool headLost, bool weaponShown, Body body)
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
        float size = (headLost && bone >= 0 && onHead(bone)) || (bone == WeaponNode && !weaponShown) ? 0.001f : 1.0f;
        for (int row = 0; row < 3; row++)
        {
            for (int k = 0; k < 3; k++)
            {
                wr32(at + 16 * row + 4 * k, std::bit_cast<uint32_t>(r[k][row] * size));     // a row: where an axis points
            }
        }
        if (zombie && bone != Hips)
        {
            continue;     // its own bone's length
        }
        for (int k = 0; k < 3; k++)
        {
            wr32(at + 0x30 + 4 * k, std::bit_cast<uint32_t>(t[k]));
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
    wr8(e + 2981, 0);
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
    Body body = taken && rd8(Parts::Game().playMode) == 0 ? BodyOf(e) : Body::None;
    if (body == Body::None)
    {
        original(c);
        return;
    }
    taken->body = body;
    if (taken->ganado == nullptr || taken->model != rd32(e + Model))
    {
        taken->re4Death = false;
    }
    if (!taken->re4Death && (!GanadoBrain(e, body) || (taken->ganado == nullptr && (stage == StageMade || stage == StageScene))))
    {
        // Outbreak's brain (its own, or a scene's for now): Outbreak runs it; an RE4 body shows the RE4 motion for what it does
        original(c);
        if (taken->hit.noted && static_cast<int16_t>(rd16(e + Hp)) <= 0 && Re4Deaths(e) && stage != StageScene)
        {
            // killed: from now on it dies as RE4's Ganado does (the hit is its reaction's, on the frame after)
            taken->re4Death = true;
            taken->model = rd32(e + Model);
            taken->ganado = std::make_unique<re4::Ganado>(0, static_cast<int16_t>(rd16(e + Hp)), n);
            taken->ganado->facing = Parts::Facing(e);
            if (taken->world.empty() || body == Body::Zombie)
            {
                // posed by the Ganado from here: start its motion blend from the zombie's own pose (RE4's MotionSetCore
                // blends from the pose there is) by a still frame of the idle
                taken->ganado->motion.Set(MotionOf(*g_pack, 5), nullptr, 0, 0, 0);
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
            ActionMotion wanted = ActionMotionFor(e);
            if (wanted.motion != taken->sceneMotion)
            {
                taken->scene.Set(MotionOf(*g_pack, wanted.motion), nullptr, 10, wanted.flags, 0);
                taken->sceneMotion = wanted.motion;
            }
            re4::Vec3 travel;
            float turn;
            taken->scene.Move(travel, turn);
            taken->model = rd32(e + Model);
            taken->scene.Pose(g_pack->bones, g_pack->flip, taken->world);
        }
        return;
    }
    Slot& slot = g_slots[n];
    uint32_t model = rd32(e + Model);
    if ((slot.model != model || slot.ganado == nullptr) && !slot.re4Death)
    {
        slot.model = model;
        slot.ganado = std::make_unique<re4::Ganado>(0, static_cast<int16_t>(rd16(e + Hp)), n);
        slot.ganado->facing = Parts::Facing(e);
        if (body == Body::Re4)
        {
            // an RE4 body holds its class's weapon, or the pack's for a class brains.txt leaves out (a zombie's body holds none)
            auto chosen = g_pack->classWeapon.find(rd8(e + Class));
            slot.ganado->weapon = chosen != g_pack->classWeapon.end() ? chosen->second : g_pack->weapon;
        }
        if (Logging())
        {
            fprintf(stderr, "re4 enemies: enemy %u is a Ganado (%s body, class %u)\n", n, body == Body::Re4 ? "an RE4" : "a zombie's",
                    rd8(e + Class));
        }
    }
    re4::Ganado& ganado = *slot.ganado;
    g_cpu = c;
    FrameBefore(c, e);
    // the Ganado's frame: from where Outbreak has it (after its collision last frame) and with the hit points it has
    ganado.place = {ReadFloat(e + Place) * 10.0f, ReadFloat(e + Place + 4) * 10.0f, ReadFloat(e + Place + 8) * 10.0f};
    int hpBefore = static_cast<int16_t>(rd16(e + Hp));
    ganado.hp = hpBefore;
    int routine = ganado.routine, group = ganado.group;
    OutbreakWorld world(static_cast<int>(n));
    if (slot.hit.noted)
    {
        slot.hit.noted = false;
        bool hadHead = !ganado.headLost;
        re4::Hit hit = HitOf(e, slot.hit, world);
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
    ganado.motion.Pose(g_pack->bones, g_pack->flip, slot.world);
    ganado.pose = slot.world;
    MoveLeonsSide(c);
    if (Logging() && (ganado.routine != routine || ganado.group != group))
    {
        fprintf(stderr, "re4 enemies: enemy %u routine %d %#x -> %d %#x\n", n, group, routine, ganado.group, ganado.routine);
    }
    FrameAfter(c, e);
}

void ThrownFrame(Ps2Cpu*)
{
    if (g_pack == nullptr)
    {
        return;
    }
    uint32_t frame = rd32(FrameCounter), room = rd32(AreaList);
    if (room != g_outRoom)
    {
        g_out.clear();
        g_outRoom = room;
    }
    if (frame == g_outFrame)
    {
        return;
    }
    g_outFrame = frame;
    OutbreakWorld world(-1);
    for (size_t i = 0; i < g_out.size();)
    {
        Out& out = g_out[i];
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
        Re4Effects::ShowModel(out.key, WeaponModelBase + out.thrown.type, m, out.thrown.fade);
        i++;
    }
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
    if ((rd32(root + NodeIndex) & 0xFFFF) == 0 && g_pack != nullptr)
    {
        for (uint32_t n = 0; n < EnemyCount; n++)
        {
            Slot& slot = g_slots[n];
            uint32_t record = Enemies + EnemySize * n;
            if (!slot.world.empty() && rd8(record) && rd32(record + Model) == slot.model && slot.model &&
                rd32(rd32(slot.model)) == root)
            {
                WriteLocals(*g_pack, rd32(slot.model), slot.world, slot.ganado && slot.ganado->headLost,
                            slot.ganado == nullptr || slot.ganado->weapon.type != 0, slot.body);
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
        g_slots[n].hit = {true, c->r[5].uw[0], rd8(enemy + HitSphere)};
    }
    next(c);
}

bool PlaysHitEffects(uint32_t record, bool killing)
{
    uint32_t n = (record - Enemies) / EnemySize;
    if (g_pack == nullptr || record < Enemies || n >= EnemyCount || (record - Enemies) % EnemySize != 0)
        return false;
    const Slot& slot = g_slots[n];
    if (slot.body == Body::None)
        return false;
    // run by the Ganado (its brain, or dying as it does), or about to be: a killing hit on Outbreak's brain with RE4's deaths
    return slot.re4Death || GanadoBrain(record, slot.body) || (killing && Re4Deaths(record));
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
