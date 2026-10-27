// Resident Evil 4's weapons' own rules in Outbreak (guest_weapons.h)
#include "guest_weapons.h"

#include "re4_effects_game.h"
#include "re4_enemies.h"
#include "re4_sound.h"

#include "ps2/iop.h"

#include <algorithm>
#include <array>
#include <bit>
#include <random>
#include <vector>
#include <cstdlib>

namespace GuestWeapons
{
// File 1 (SLPM-65428), each found in the running game (docs/research/re4-weapons.md, "Outbreak's weapons"): the frame
// counter (+62 in 2.07 s), the in-hand item (+0xC7C, set by Equip) and weapon number (+0xCA8: 7 with Kevin's .45, 8 with the
// Red9), the motion byte (+0x54F, 0x1C while reloading), the pad's new presses (+0xF78; the aim step 0x555210 starts an
// attack on 0x20 there) and held buttons (+0xF80), the items (0x3967D0) and their classes (0x716980, from the scenario's item0NN.dat)
extern "C" void game_005a9960(Ps2Cpu* c);
extern "C" void game_00551e30(Ps2Cpu* c);
extern "C" void game_00680260(Ps2Cpu* c);
extern "C" void f_001b8c60(Ps2Cpu* c);
extern "C" void game_00560e80(Ps2Cpu* c);
extern "C" void game_005609f0(Ps2Cpu* c);
extern "C" void game_00555f80(Ps2Cpu* c);

const Layout File1 = {.playMode = 0x3065C2,
                      .frame = 0x23BA98,
                      .characters = 0x476DD0,
                      .characterSize = 0x10E0,
                      .characterCount = 4,
                      .items = 0x3967D0,
                      .classes = 0x716980,
                      .combinations = 0x7177A0,
                      .packSlotOf = game_00555f80,
                      .field = {.inHand = 0xC7C, .number = 0xCA8, .motion = 0x54F, .pressed = 0xF78, .held = 0xF80},
                      .attackButton = 0x20,
                      .reloadMotion = 0x1C,
                      .icons = 0x720AA0,
                      .mineNumber = 0x2F,
                      .mineBlast = 0x6C,
                      .makeAttack = game_005a9960,
                      .newShot = game_00551e30,
                      .blastEffect = game_00680260,
                      .shotSound = f_001b8c60,
                      .dartKind = 0x108,
                      .makeObject = game_00560e80,
                      .freeObject = game_005609f0,
                      .idle = 0x6A59F0,
                      .messagesFromGp = -0x5CB0,
                      .categories = 0x6FE4E0,
                      .entryRanges = 0x6FE508,
                      .loadRoomAt = 0x3065D8,
                      .loadRoomSize = 0x5C0000,
                      .loadBufferAt = 0x3065DC,
                      .textureScratch = 0x180000};

namespace
{
// An RE4 weapon's rules, by the Outbreak weapon number tools/guest/re4_weapons_outbreak.py gives it (its WEAPON_NUMBER), in
// frames at 30 a second: the fire motion's shot frame and the reload's frames at the weapon's first level, the PS2's own
// tables (tools/guest/re4_weapons.json: PlShotFrameTbl at 0x3BF7D8, PlReloadSpeedTbl at 0x3BF338 of SLUS_211.34)
// A head hit's rules (decomp em10.cpp:25919-25978, em10SetDmVal; the GameCube code, the PS2's not compared): x1.2, the
// rifles x5; then a 1 in 12 chance of x10 for every weapon but the knife, mine thrower and grenades; the shotguns within 6 m
// a 1 in 3 chance of x10 instead
enum class Head : uint8_t
{
    Handgun,     // x1.2, 1 in 12 x10
    Rifle,       // x5, 1 in 12 x10
    Shotgun,     // x1.2, 1 in 12 x10; within 6 m 1 in 3 x10
    Plain,       // x1.2 (the rocket: no critical rule applies to a blast, but its 9999 kills anyway)
};

struct Rules
{
    uint16_t number;
    uint16_t shotFrames;
    uint16_t reloadFrames;   // 0: never reloaded (the rocket launcher)
    bool automatic;          // fires while the attack is held (RE4's TMP and Chicago Typewriter); the others a shot a press
    Head head;
    uint8_t re4;             // RE4's weapon number (WEP_INFO's, its item's in tools/guest/re4_weapons.json): an enemy's dmWep
};
constexpr std::array<Rules, 17> Weapons = {{
    {8, 16, 71, false, Head::Handgun, 0x3},     // the Red9 (RE4 item 0x25, weapon 3)
    {0x13, 46, 91, false, Head::Shotgun, 0x7},  // the Shotgun (0x2C, weapon 7)
    {0xE, 21, 110, false, Head::Handgun, 0x5},  // the Broken Butterfly (0x29, weapon 5)
    {0x11, 14, 52, false, Head::Handgun, 0x11},  // the Matilda (0x03, weapon 0x11; a press fires its burst)
    {0x15, 3, 71, true, Head::Handgun, 0xb},    // the TMP (0x30, weapon 0xB)
    {0x12, 14, 51, false, Head::Handgun, 0x1},  // the Punisher (0x21, weapon 1)
    {0x10, 21, 55, false, Head::Handgun, 0x6},  // the Killer7 (0x2A, weapon 6)
    {0x17, 72, 0, false, Head::Plain, 0xd},     // the Rocket Launcher (0x35, weapon 0xD: RE4's is fired once, never reloaded)
    {0x19, 82, 120, false, Head::Rifle, 0x9},   // the Rifle (0x2E, weapon 9)
    {0xA, 14, 51, false, Head::Handgun, 0x4},   // the Blacktail (0x27, weapon 4; item kind 9 of its own)
    {3, 33, 90, false, Head::Shotgun, 0x8},     // the Striker (0x2D, weapon 8; kind 0xC)
    {6, 46, 91, false, Head::Shotgun, 0x21},     // the Riot Gun (0x94, weapon 0x21; kind 0xF)
    {0xD, 55, 70, false, Head::Rifle, 0xa},     // the semi-auto Rifle (0x2F, weapon 0xA; kind 0x10)
    {0x26, 35, 110, false, Head::Handgun, 0xf}, // the Handcannon (0x37, weapon 0xF; kind 0x11)
    {0x28, 3, 85, true, Head::Handgun, 0xc},    // the Chicago Typewriter (0x34, weapon 0xC; kind 0x12)
    {0x2D, 31, 0, false, Head::Plain, 0x10},     // the Combat Knife (0x38, weapon 0x10; melee kind 120)
    {0x2F, 40, 103, false, Head::Plain, 0xE},     // the Mine Thrower (0x36, weapon 0xE; its dart's hit, its blast 0x2D)
}};

// Outbreak's own weapons as the nearest RE4 kind, by the weapon number a character holds (+0xCA8: the class's +0xE for the
// player, its +0xF for a partner; File 1's classes of every scenario and the attack records' +0x12 type, 0x6E7C90: 3 a
// firearm, 1 melee, 6 an explosion, 0 a push). RE4's numbers: WEP_INFO's (tools/guest/re4_weapons.json's weapon_number:
// Punisher 1, Handgun 2, Red9 3, Blacktail 4, Broken Butterfly 5, Killer7 6, Shotgun 7, Striker 8, Rifle 9, semi-auto
// Rifle 0xA, TMP 0xB, Chicago Typewriter 0xC, Rocket Launcher 0xD, Handcannon 0xF, Knife 0x10, Matilda 0x11, Hand Grenade
// 0x13, Incendiary Grenade 0x16, Flash Grenade 0x17, Riot Gun 0x21); the decomp's em10.cpp names the others: 0, 0x14 and
// 0x22-0x25 the hand-to-hand blows (em10DmSetWep00, 0x25 the palm strike), 0x12/0x13 the grenade blasts and 0x2D the mine
// (the heavy weapons' reaction, em10.cpp:1644), 0x17 the flash (em10.cpp:1843)
struct OutbreakWeapon
{
    uint16_t number;
    int8_t re4;
};
constexpr std::array<OutbreakWeapon, 36> OutbreakWeapons = {{
    {0x01, 0x02},  // the HANDGUN (Beretta-like, 140 a hit): RE4's Handgun
    {0x33, 0x02},  // Mark's handgun as a partner holds it
    {0x02, 0x02},  // the Handgun SG: a 9 mm handgun
    {0x07, 0x03},  // Kevin's .45 (450 a hit, three times the HANDGUN): the strongest of RE4's 1-4, the Red9
    {0x09, 0x11},  // the Burst Handgun: RE4's burst handgun, the Matilda
    {0x04, 0x06},  // the Magnum Handgun (an automatic magnum): the Killer7
    {0x05, 0x05},  // the Magnum Revolver: the Broken Butterfly
    {0x0B, 0x0B},  // the submachine gun: the TMP
    {0x0C, 0x07},  // the Shotgun
    {0x0F, 0x0A},  // the Assault Rifle: the nearest of RE4's rifles to an automatic one, the semi-auto Rifle
    {0x14, 0x0D},  // the Rocket Launcher (attack type 6)
    {0x16, 0x13},  // the grenade launcher's explosive round (type 6): a grenade's blast
    {0x18, 0x13},  // its acid round (type 6): a blast
    {0x1A, 0x17},  // its gas round (type 6): it stuns, as the flash does
    {0x1D, 0x16},  // the Molotov Cocktail (type 6): the Incendiary Grenade
    {0x1C, 0x16},  // the Flame Spray: fire, the Incendiary Grenade's
    {0x1E, 0x02},  // the Nail Gun (a firearm, light): a handgun's hit
    {0x1F, 0x10},  // the knives (Survival, Folding, Kitchen) as the player holds them: the Knife
    {0x20, 0x10},  // the Folding Knife as a partner holds it
    {0x21, 0x10},  // the Kitchen Knife as a partner holds it (0x21 is also the player's poles: below, by +0xE)
    {0x22, 0x14},  // the Iron Pipe (a partner's): a blunt blow, RE4's 0x14
    {0x23, 0x14},  // the Bent Iron Pipe (a partner's)
    {0x24, 0x14},  // the Broken Iron Pipe (a partner's)
    {0x25, 0x14},  // the Long Pole (a partner's)
    {0x29, 0x14},  // the Deck Brush (a partner's)
    {0x2A, 0x14},  // the Wooden Pole (a partner's)
    {0x2B, 0x14},  // the Stick (a partner's)
    {0x2C, 0x10},  // the Spear (a partner's): a blade, the Knife's
    {0x32, 0x14},  // the Spanner (a partner's)
    {0x35, 0x24},  // the Hammer (a partner's): the heaviest blow of 0x22-0x25 short of the palm strike's flight, 0x24
    {0x36, 0x14},  // the Crutches (a partner's)
    {0x37, 0x14},  // the Stun Rod (a partner's)
    {0x38, 0x24},  // the Concrete Chunk (a partner's)
    {0x3E, 0x14},  // the Broken Crutch (a partner's)
    {0x27, 0x14},  // the Spanner (the player's)
    {0x2A, 0x14},  // the Stun Rod (the player's)
}};
// The player's numbers (+0xE) that are also partners' numbers (+0xF) of other weapons: told apart by the character being
// the player (slot 0)
constexpr std::array<OutbreakWeapon, 7> PlayerMelee = {{
    {0x20, 0x14},  // the Iron Pipes
    {0x21, 0x14},  // the Long Pole, the Crutches
    {0x23, 0x14},  // the Deck Brush, Wooden Pole, Stick
    {0x24, 0x10},  // the Spear: a blade
    {0x29, 0x24},  // the Hammer and the Concrete Chunk: the heaviest blow of 0x22-0x25 short of the palm strike's flight
    {0x2B, 0x13},  // the Medicine Bottle (Gray), thrown: an explosive liquid, a grenade's blast
    {0x2C, -1},    // the Medicine Bottle (Yellow), thrown: acid, nothing like it in RE4
}};

// An enemy's hit spheres: a table of 20 byte entries (offset x, y, z and radius floats, then the bone) at +0x1D8, their
// count at +0x1E0; the hit routines (0x54A040's loop and its copies) keep the sphere hit nearest the shot and store its
// number at +0x13E; the damage (+0x138, s16) is taken off the hit points later in the enemy's update (0x60F0C0, the
// attacker in a1). A zombie's (kind 1) three spheres: on bone 0x15 (radius 25, 137 up: the head), 10 (the chest) and 3 (the
// legs)
constexpr uint32_t Spheres = 0x1D8, SphereCount = 0x1E0, SphereSize = 20, SphereBone = 16, HitSphere = 0x13E, Damage = 0x138;
constexpr uint32_t Position = 0x38, Kind = 3, EnemyHitPoints = 0x544;
constexpr uint8_t ZombieKind = 1, ZombieHead = 0x15;
constexpr float SixMetres = 600.0f;   // Outbreak's units are centimetres (0x578300's distance bands: 200, 600)

const Layout* g_layout = nullptr;

struct State
{
    uint32_t gateUntil = 0;     // no attack let through before this frame
    uint8_t lastMotion = 0;
    bool latched = false;       // a weapon that isn't automatic has had its press: the attack hidden until it's let go
};
std::array<State, 8> g_state;

bool Logging()
{
    static const bool on = std::getenv("BH_WEAPONS_LOG") != nullptr;
    return on;
}

bool Single() { return g_layout != nullptr && rd8(g_layout->playMode) == 0; }

uint32_t Record(uint32_t n) { return g_layout->characters + n * g_layout->characterSize; }

const Rules* RulesFor(uint16_t number)
{
    for (const Rules& r : Weapons)
    {
        if (r.number == number)
        {
            return &r;
        }
    }
    return nullptr;
}

// The rules of the weapon a character holds, or none
const Rules* Held(uint32_t record)
{
    if (rd8(record + g_layout->field.inHand) == 0)
    {
        return nullptr;
    }
    return RulesFor(rd16(record + g_layout->field.number));
}

// The character's number of a record (its slot), or -1
int Slot(uint32_t record)
{
    if (record < g_layout->characters)
    {
        return -1;
    }
    uint32_t n = (record - g_layout->characters) / g_layout->characterSize;
    if (n >= g_layout->characterCount || (record - g_layout->characters) % g_layout->characterSize != 0)
    {
        return -1;
    }
    return static_cast<int>(n);
}

// Signed frames from a to b, the counter allowed to wrap
int32_t Since(uint32_t from, uint32_t now) { return static_cast<int32_t>(now - from); }
}

void Use(const Layout& layout) { g_layout = &layout; }

int MineBlastOf(uint32_t attacker, uint32_t enemy);

void MinesFrame(Ps2Cpu* c);

void CharactersUpdate(Ps2Cpu* c, Ps2Function original)
{
    original(c);
    if (g_layout != nullptr && g_layout->mineNumber != 0)
    {
        MinesFrame(c);
    }
    if (!Single())
    {
        return;
    }
    uint32_t now = rd32(g_layout->frame);
    for (uint32_t n = 0; n < g_layout->characterCount; n++)
    {
        uint32_t record = Record(n);
        State& s = g_state[n];
        uint8_t motion = rd8(record + g_layout->field.motion);
        const Rules* rules = Held(record);
        if (rules != nullptr && rules->reloadFrames != 0 && motion == g_layout->reloadMotion && s.lastMotion != g_layout->reloadMotion)
        {
            // RE4's reload: nothing fired until its frames from the reload's start
            s.gateUntil = now + rules->reloadFrames;
            if (Logging())
            {
                Ps2::Log("guest weapons: character %u, weapon %u: reload from frame %u, fire from %u", n, rules->number, now,
                         s.gateUntil);
            }
        }
        s.lastMotion = motion;
    }
}

void ControlStep(Ps2Cpu* c, Ps2Function original)
{
    uint32_t record = c->r[4].uw[0];
    int slot = Single() ? Slot(record) : -1;
    const Rules* rules = slot >= 0 ? Held(record) : nullptr;
    if (rules == nullptr)
    {
        original(c);
        return;
    }
    // The pad was just copied into the record (0x1AFC60, before this step in the characters' update): the attack is let
    // through only when RE4's gate is open. A weapon that isn't automatic fires once a press: after a press (let through or
    // held back) the attack is hidden until it's let go. Hiding it only while held isn't enough: the game takes the held
    // attack coming back as a new press (the Red9 fired 4 rounds in 75 frames held), and Outbreak's automatic weapons fire
    // while it's held (an RE4 rifle on the assault rifle's data did)
    const uint32_t bit = g_layout->attackButton;
    State& s = g_state[static_cast<size_t>(slot)];
    uint32_t pressed = rd32(record + g_layout->field.pressed), held = rd32(record + g_layout->field.held);
    uint32_t now = rd32(g_layout->frame);
    bool hide = false;
    if (!rules->automatic && s.latched)
    {
        if ((held & bit) != 0)
        {
            hide = true;
        }
        else
        {
            s.latched = false;
        }
    }
    else if (((pressed | held) & bit) != 0)
    {
        if (Since(s.gateUntil, now) < 0)
        {
            hide = true;
            if (Logging())
            {
                Ps2::Log("guest weapons: character %d, weapon %u: attack at frame %u held back", slot, rules->number, now);
            }
        }
        else
        {
            s.gateUntil = now + rules->shotFrames;
            if (Logging())
            {
                Ps2::Log("guest weapons: character %d, weapon %u: attack at frame %u, the next from %u", slot, rules->number,
                         now, s.gateUntil);
            }
        }
        s.latched = !rules->automatic;
    }
    if (hide)
    {
        wr32(record + g_layout->field.pressed, pressed & ~bit);
        wr32(record + g_layout->field.held, held & ~bit);
    }
    original(c);
}

void EnemyDamage(Ps2Cpu* c, Ps2Function original)
{
    uint32_t enemy = c->r[4].uw[0], attacker = c->r[5].uw[0];
    int slot = Single() ? Slot(attacker) : -1;
    const Rules* rules = slot >= 0 ? Held(attacker) : nullptr;
    int16_t damage = static_cast<int16_t>(rd16(enemy + Damage));
    if (Logging())
    {
        Ps2::Log("guest weapons: %08x (character %d, weapon %u, RE4's %d) hit enemy %08x kind %u (sphere %u), damage %d", attacker,
                 slot, slot >= 0 ? rd16(attacker + g_layout->field.number) : 0, Re4WeaponOf(attacker, enemy), enemy, rd8(enemy + Kind),
                 rd8(enemy + HitSphere), damage);
    }
    // (a mine's blast has no head rule: RE4's blast, PlWepHitCheck2, hits no part)
    if (rules == nullptr || damage <= 0 || rd8(enemy + Kind) != ZombieKind || MineBlastOf(attacker, enemy) >= 0)
    {
        original(c);
        return;
    }
    uint8_t sphere = rd8(enemy + HitSphere);
    uint32_t table = rd32(enemy + Spheres);
    // RE4's effects of the hit (src/re4_effects_game.h: nothing in the original game): where it came from, in millimetres
    float from[3], d2 = 0;
    for (uint32_t k = 0; k < 3; k++)
    {
        float a = std::bit_cast<float>(rd32(enemy + Position + 4 * k)), b = std::bit_cast<float>(rd32(attacker + Position + 4 * k));
        from[k] = b * 10.0f;
        d2 += (a - b) * (a - b);
    }
    const int re4Weapon = Re4WeaponOf(attacker, enemy);
    const bool near = d2 < SixMetres * SixMetres;
    // an enemy the Ganado runs, or a hit that hands it to RE4's death, has its effects played by src/re4_enemies.cpp, after
    // the Ganado decides whether its head comes off
    const int hpNow = static_cast<int16_t>(rd16(enemy + EnemyHitPoints));
    if (table == 0 || sphere >= rd8(enemy + SphereCount) || rd8(table + SphereSize * sphere + SphereBone) != ZombieHead)
    {
        if (!Re4Enemies::PlaysHitEffects(enemy, hpNow - damage <= 0))
        {
            Re4Effects::EnemyHit(enemy, sphere, re4Weapon, from, near, false);
        }
        original(c);
        return;
    }
    // RE4's head hit in place of the damage the game worked out for the body's rate
    float rate = rules->head == Head::Rifle ? 5.0f : 1.2f;
    static std::mt19937 random(1);   // its own, seeded: runs stay the same for the same input
    auto chance = [](int in) { return std::uniform_int_distribution<int>(0, in - 1)(random) == 0; };
    bool critical = false;
    if (rules->head != Head::Plain)
    {
        critical = chance(12);
        if (rules->head == Head::Shotgun)
        {
            float d = 0;
            for (uint32_t k = 0; k < 3; k++)
            {
                float a = std::bit_cast<float>(rd32(enemy + Position + 4 * k)),
                      b = std::bit_cast<float>(rd32(attacker + Position + 4 * k));
                d += (a - b) * (a - b);
            }
            if (d < SixMetres * SixMetres && chance(3))
            {
                critical = true;
            }
        }
    }
    if (critical)
    {
        rate = 10.0f;
    }
    int32_t head = static_cast<int32_t>(static_cast<float>(damage) * rate);
    wr16(enemy + Damage, static_cast<uint16_t>(head > 0x7FFF ? 0x7FFF : head));
    const bool killed = hpNow - head <= 0;
    if (!Re4Enemies::PlaysHitEffects(enemy, killed))
    {
        if (killed)
        {
            Re4Effects::HeadKept(enemy);    // (dying as Outbreak's zombie does, its head on: RE4's burst for that)
            if (Logging())
            {
                Ps2::Log("guest weapons: enemy %08x killed by a head shot: RE4's burst", enemy);
            }
        }
        else
        {
            Re4Effects::EnemyHit(enemy, sphere, re4Weapon, from, near, false);
        }
    }
    if (Logging())
    {
        Ps2::Log("guest weapons: character %d, weapon %u: head hit, %d becomes %d%s", slot, rules->number, damage,
                 static_cast<int>(rd16(enemy + Damage)), critical ? " (critical)" : "");
    }
    original(c);
}

void LoadRounds(Ps2Cpu* c, Ps2Function original)
{
    uint32_t weapon = c->r[4].uw[0];
    uint8_t cls = rd8(weapon + 0x2B);
    const Rules* rules = Single() ? RulesFor(rd8(g_layout->classes + 0x18u * cls + 0xE)) : nullptr;
    if (rules != nullptr)
    {
        // RE4 loads a magazine, not a round: as many as there's room for (the game's own code takes the least of this, the
        // room and the ammunition)
        c->r[6].sd[0] = 0x7FFF;
    }
    original(c);
}

void MagazineSwap(Ps2Cpu* c, Ps2Function original)
{
    const uint32_t weapon = c->r[4].uw[0], magazine = c->r[5].uw[0];
    const uint32_t row = g_layout->classes + 0x18u * rd8(weapon + 0x2B);
    const Rules* rules = Single() && rd8(weapon + 0x2B) != 0xFF ? RulesFor(rd8(row + 0xE)) : nullptr;
    const int room = static_cast<int16_t>(rd16(row + 8)) - static_cast<int16_t>(rd16(weapon + 0x24));
    const int held = static_cast<int16_t>(rd16(magazine + 0x24));
    if (rules == nullptr || held <= room)
    {
        original(c);   // (the game's swap: the whole magazine fits)
        return;
    }
    if (room <= 0)
    {
        c->r[2].ud[0] = 0;
        return;
    }
    wr16(weapon + 0x24, static_cast<uint16_t>(rd16(weapon + 0x24) + room));
    wr16(magazine + 0x24, static_cast<uint16_t>(held - room));
    c->r[2].ud[0] = 1;
}

// The icons after the game's: where they start and how many (none until an itemicon.img with them is set up). The game's
// setup (0x6A5CB0, a1 the file as loaded) reads its 117 icons and two palettes and writes the palettes' GS packets right
// after them (0x5D00 bytes in the bar), returning the end of those, where file.img is loaded next: so the icons that follow
// the palettes in the file are kept aside before it runs and laid at that end after, and the end moved past them
static uint32_t g_moreIcons = 0, g_moreCount = 0;
static std::vector<uint8_t> g_moreBytes;   // the icons kept aside, from the file loaded at g_moreFile
static uint32_t g_moreFile = 0;
constexpr uint32_t MoreIconsMagic = 0x49344552;   // "RE4I"
constexpr uint32_t MoreIconsHead = 0x40;
constexpr uint32_t GameIcons = 117, IconBytes = 0x900, PaletteBytes = 2 * 0x400;

void IconSetup(Ps2Cpu* c, Ps2Function original)
{
    uint32_t file = c->r[5].uw[0];
    uint32_t after = file + GameIcons * IconBytes + PaletteBytes;
    if (g_layout != nullptr && rd32(after) == MoreIconsMagic)
    {
        uint32_t more = rd32(after + 4);
        g_moreBytes.resize(more * IconBytes);
        for (uint32_t i = 0; i < more * IconBytes; i++)
        {
            g_moreBytes[i] = rd8(after + MoreIconsHead + i);
        }
        g_moreFile = file;
    }
    else if (file != g_moreFile)
    {
        g_moreBytes.clear();
    }
    // (set up again without loading the file again, as the status screen does when opened again (0x49C00C says it is
    // loaded): the packets the first setup wrote are where the head was, and the icons kept aside are laid again)
    uint32_t count = static_cast<uint32_t>(g_moreBytes.size() / IconBytes);
    original(c);
    g_moreIcons = 0;
    g_moreCount = 0;
    if (count == 0)
    {
        return;
    }
    uint32_t end = (c->r[2].uw[0] + 63) & ~63u;
    for (uint32_t i = 0; i < count * IconBytes; i++)
    {
        wr8(end + i, g_moreBytes[i]);
    }
    g_moreIcons = end;
    g_moreCount = count;
    c->r[2].ud[0] = (end + count * IconBytes + 63) & ~63u;
    if (Logging())
    {
        Ps2::Log("guest weapons: %u more icons at %08x, the next file from %08x", count, g_moreIcons, c->r[2].uw[0]);
    }
}

void IconAddress(Ps2Cpu* c, Ps2Function original)
{
    uint32_t table = c->r[4].uw[0], icon = c->r[5].uw[0];
    if (g_layout == nullptr || table != g_layout->icons || g_moreCount == 0)
    {
        original(c);
        return;
    }
    uint32_t count = rd32(table + 0xC);
    if (icon < count || icon >= count + g_moreCount)
    {
        original(c);
        return;
    }
    c->r[2].ud[0] = g_moreIcons + (icon - count) * rd32(table + 0x10);
}

int Re4WeaponOf(uint32_t attacker, uint32_t enemy)
{
    if (g_layout == nullptr)
    {
        return -1;
    }
    int slot = Slot(attacker);
    if (slot < 0)
    {
        return -1;
    }
    if (int blast = MineBlastOf(attacker, enemy); blast >= 0)
    {
        return blast;
    }
    if (rd8(attacker + g_layout->field.inHand) == 0)
    {
        return 0;   // nothing in hand: a tackle, a partner's shove
    }
    uint16_t number = rd16(attacker + g_layout->field.number);
    if (const Rules* rules = RulesFor(number))
    {
        return rules->re4;
    }
    if (slot == 0)
    {
        for (const OutbreakWeapon& w : PlayerMelee)
        {
            if (w.number == number)
            {
                return w.re4;
            }
        }
    }
    for (const OutbreakWeapon& w : OutbreakWeapons)
    {
        if (w.number == number)
        {
            return w.re4;
        }
    }
    return -1;
}

// ---- The Mine Thrower's dart (RE4's cEmMine, game/emmine.cpp; Outbreak's shot objects, 0x5521B0 makes them)
// A shot (0x551E30's pool): +4 its kind (0xF a launcher's round: the dispatcher 0x552940 runs 0x553FD0 for it), +5 its weapon
// number, +8 its state (0 new, 1 flying, 2 hit, 3 done: 0x553FD0's), +0xC its frames left in flight (s16), +0x12 its life
// (s16, given back at 0; -1 none), +0x28 its owner (a character), +0x38 its place, +0x44 the place before, +0xF0 its speed
// (a float), +0x116 set when it hit something (+0x114: +3 2 an enemy, 0xFF the room)
namespace
{
constexpr uint32_t ShotNumber = 5, ShotState = 8, ShotFlight = 0xC, ShotLife = 0x12, ShotOwner = 0x28, ShotPlace = 0x38,
                   ShotBefore = 0x44, ShotSpeed = 0xF0, ShotHit = 0x114, ShotHitFlag = 0x116;
constexpr uint8_t Flying = 1, Hit = 2, Over = 3;
// RE4's numbers (emmine.cpp; RE4's millimetres are a tenth of Outbreak's centimetres): 1500 a frame in flight (150 here); in
// flight it goes off after 210 frames (emMine_R1_Shot's Bomb_wait), stuck after 150 (R1_Set / R1_Parent); it beeps first a
// frame after sticking, then each 17 frames, one less each time, 5 at least. A blast sets off the other mines in its reach
// (emMineDmCk: every weapon's hit but the knife's 0x14, the fire's 0x16 and the flash's 0x17 / 0x2A; a mine's blast is a
// grenade's, PlWepHitCheck2 type 0x13); its reach at the first firepower level, the one RE4's weapons have here, is 2000
// (200 here: Outbreak's grenade blast's, the attack shape 0x14 of the table at 0x6EBFA0, whose radius is 200)
constexpr float MineSpeed = 150.0f, BlastReach = 200.0f;
constexpr int16_t MineFlight = 210;
constexpr int MineFuse = 150, FirstBeep = 1, BeepStart = 17, BeepLeast = 5;
constexpr uint8_t BlastSound = 0x0C;   // the launchers' rounds' hit (0x6D5610's table: shot 0x16, blast 0x64, 0x0C)
// The enemies (0x3FFCA0, 0xD90 bytes, 50): +0 alive, +0x38 the place, +0x92 the facing (a turn is 0x10000), +0x544 the hit
// points (s16). A dart sticks to the enemy whose middle is nearest it (within 80) when it hit one (+0x114's +3 2)
constexpr uint32_t Enemies = 0x3FFCA0, EnemySize = 0xD90, EnemyCount = 50, EnemyFacing = 0x92, EnemyHp = 0x544;
constexpr float RideReach = 80.0f;
// RE4's own sounds (the RE4 pack's sound/ folder, src/re4_sound.h): the beep SndCall(1, 5) and the blast SndCall(1, 0x14),
// pl00.snd's block 1; the dart striking SndCall(2, 0x14), the Mine Thrower's bank wep14.snd, block 2
const Re4Sound::Bank MineBeep{"pl00.snd", 1}, MineStrike{"wep14.snd", 2};

// A stuck mine is ours alone: its shot is given back when it sticks (the launcher's fire code makes no new shot while its
// last is alive: a second dart fired while the first was stuck made none, in the bar; RE4 lets any number of mines be out), a
// copy of the shot kept, and a fresh shot from the pool (0x551E30) made of the copy when it goes off, to make its blast
constexpr uint32_t ShotSize = 0x1F0, ShotLinks = 0x1C, ShotIndex = 6;
struct Mine
{
    bool on = false;
    uint32_t id = 0;             // its key among the darts drawn (a shot's while it flies)
    uint32_t enemy = 0;          // the enemy it rides on (0: the room)
    float place[3] = {};
    float offset[3] = {};        // its place against the enemy's, turned back by the enemy's facing when it stuck
    int fuse = 0, beep = 0, interval = 0;
    float heading = 0, pitch = 0;  // the way it flew (its tip's), turned back by the enemy's facing when it rides one
    std::array<uint8_t, ShotSize> shot{};
};
std::array<Mine, 16> g_mines;
uint32_t g_mineIds = 0;
// The floor under a dart in flight: its owner's height when it was fired (Outbreak's rounds' own collision, the hit flag,
// finds the walls and the enemies but not the floor: a dart fired along the bar went down through it). A dart going below it
// sticks to it where it crossed (RE4's EatMgr.hitCheck finds every surface)
struct Flight
{
    uint32_t shot = 0;
    float floor = 0;
};
std::array<Flight, 16> g_flights;

Flight* FlightOf(uint32_t shot)
{
    for (Flight& f : g_flights)
    {
        if (f.shot == shot)
        {
            return &f;
        }
    }
    return nullptr;
}
uint32_t g_blastFrame = 0xFFFFFFFF, g_blastOwner = 0;   // the last mine blast: its frame and its owner (for Re4WeaponOf)

float F(uint32_t at) { return std::bit_cast<float>(rd32(at)); }
void SetF(uint32_t at, float v) { wr32(at, std::bit_cast<uint32_t>(v)); }

// Calls a routine of the game with these arguments, keeping the caller's argument registers; its v0
uint32_t CallGame(Ps2Cpu* c, Ps2Function f, uint32_t a0, uint32_t a1 = 0, uint32_t a2 = 0)
{
    uint64_t keep[5] = {c->r[4].ud[0], c->r[5].ud[0], c->r[6].ud[0], c->r[7].ud[0], c->r[2].ud[0]};
    c->r[4].ud[0] = a0;
    c->r[5].ud[0] = a1;
    c->r[6].ud[0] = a2;
    f(c);
    uint32_t v0 = c->r[2].uw[0];
    for (int i = 0; i < 4; i++)
    {
        c->r[4 + i].ud[0] = keep[i];
    }
    c->r[2].ud[0] = keep[4];
    return v0;
}

// ---- the dart drawn (RE4 draws the mine itself, cEmMine's model; here an object as a floor item's, of the Mine-Darts kind)
constexpr uint32_t ObjectUpdate = 0x14, ObjectTurn = 0x1C0, ObjectPlace = 0x200;
struct Dart
{
    uint32_t key = 0, object = 0;
};
std::array<Dart, 16> g_darts;

Dart* DartOf(uint32_t key)
{
    for (Dart& d : g_darts)
    {
        if (d.key == key)
        {
            return &d;
        }
    }
    return nullptr;
}

// The dart `key` at `place`, its tip along `heading` (from +z toward +x) and `pitch` (up): the model's +z (RE4's dart lies
// along it, its tip at +z) turned so: the matrix Ry(heading) Rx(pitch) as the floor items keep theirs
void PlaceDart(Ps2Cpu* c, uint32_t key, const float* place, float heading, float pitch)
{
    Dart* d = DartOf(key);
    if (d == nullptr)
    {
        d = DartOf(0);
        if (d == nullptr || g_layout->dartKind == 0)
        {
            return;
        }
        uint32_t object = CallGame(c, g_layout->makeObject, g_layout->dartKind, 0);
        if (object == 0)
        {
            return;     // (the objects' pool is full)
        }
        wr32(object + ObjectUpdate, g_layout->idle);
        *d = Dart{key, object};
    }
    float ch = std::cos(heading), sh = std::sin(heading), cp = std::cos(pitch), sp = std::sin(pitch);
    const float m[16] = {ch, -sh * sp, sh * cp, 0, 0, cp, sp, 0, -sh, -ch * sp, ch * cp, 0, 0, 0, 0, 1};
    for (uint32_t k = 0; k < 16; k++)
    {
        SetF(d->object + ObjectTurn + 4 * k, m[k]);
    }
    for (uint32_t k = 0; k < 3; k++)
    {
        SetF(d->object + ObjectPlace + 4 * k, place[k]);
    }
}

void DropDart(Ps2Cpu* c, uint32_t key)
{
    if (Dart* d = DartOf(key))
    {
        CallGame(c, g_layout->freeObject, d->object);
        *d = Dart{};
    }
}

void ShotPlaceOf(uint32_t shot, float* place)
{
    for (uint32_t k = 0; k < 3; k++)
    {
        place[k] = F(shot + ShotPlace + 4 * k);
    }
}

// The way a shot flew this frame (its place against the one before): (heading, pitch)
void FlightWay(uint32_t shot, float& heading, float& pitch)
{
    float dx = F(shot + ShotPlace) - F(shot + ShotBefore), dy = F(shot + ShotPlace + 4) - F(shot + ShotBefore + 4),
          dz = F(shot + ShotPlace + 8) - F(shot + ShotBefore + 8);
    if (dx == 0 && dy == 0 && dz == 0)
    {
        return;
    }
    heading = std::atan2(dx, dz);
    pitch = std::atan2(dy, std::sqrt(dx * dx + dz * dz));
}

// A blast at `place` sets off the stuck mines in its reach (on their next frame: their fuse run out)
void ChainFrom(const float* place)
{
    for (Mine& m : g_mines)
    {
        if (!m.on)
        {
            continue;
        }
        float d = 0;
        for (uint32_t k = 0; k < 3; k++)
        {
            float e = m.place[k] - place[k];
            d += e * e;
        }
        if (d <= BlastReach * BlastReach)
        {
            m.fuse = std::min(m.fuse, 1);
        }
    }
}

// The blast of `shot` (alive, at the blast's place): Outbreak's grenade blast (an attack of the mine's blast number, made by
// the shot as the launchers' rounds make theirs: its reach, the enemies' percentages) with RE4's damage, the rocket's
// explosion effect and the rounds' hit sound; the shot left to its routine to give back (state 3)
void Blast(Ps2Cpu* c, uint32_t shot)
{
    g_blastFrame = rd32(g_layout->frame);
    g_blastOwner = rd32(shot + ShotOwner);
    CallGame(c, g_layout->makeAttack, shot, g_layout->mineBlast, 0);
    CallGame(c, g_layout->blastEffect, shot + ShotPlace);
    CallGame(c, g_layout->shotSound, shot, BlastSound);
    float place[3];
    ShotPlaceOf(shot, place);
    if (Logging())
    {
        Ps2::Log("guest weapons: mine %08x goes off at %.0f %.0f %.0f, frame %u", shot, place[0], place[1], place[2],
                 rd32(g_layout->frame));
    }
    ChainFrom(place);
}

// A stuck mine goes off: a shot made of its copy, at its place, blasts
void Explode(Ps2Cpu* c, Mine& m)
{
    DropDart(c, m.id);
    Mine was = m;
    m = Mine{};
    uint32_t shot = CallGame(c, g_layout->newShot, 1);
    if (shot == 0)
    {
        Ps2::Log("guest weapons: mine %08x: no shot free for its blast", was.id);
        return;
    }
    for (uint32_t k = 0; k < ShotSize; k++)
    {
        if (k != ShotIndex && (k < ShotLinks || k >= ShotLinks + 8))
        {
            wr8(shot + k, was.shot[k]);
        }
    }
    for (uint32_t k = 0; k < 3; k++)
    {
        SetF(shot + ShotPlace + 4 * k, was.place[k]);
        SetF(shot + ShotBefore + 4 * k, was.place[k]);
    }
    wr8(shot + ShotState, Hit);
    wr8(shot + ShotHitFlag, 0);
    wr16(shot + ShotLife, 2);
    Blast(c, shot);
}

uint32_t NearestEnemy(const float* place)
{
    uint32_t best = 0;
    float bestD = RideReach * RideReach;
    for (uint32_t n = 0; n < EnemyCount; n++)
    {
        uint32_t e = Enemies + n * EnemySize;
        if (rd8(e) == 0 || static_cast<int16_t>(rd16(e + EnemyHp)) <= 0)
        {
            continue;
        }
        float dx = F(e + ShotPlace) - place[0], dz = F(e + ShotPlace + 8) - place[2];
        float d = dx * dx + dz * dz;
        if (d < bestD)
        {
            best = e;
            bestD = d;
        }
    }
    return best;
}

float Turn(uint16_t facing) { return static_cast<float>(facing) * (6.28318530718f / 65536.0f); }

// A dart sticks: a mine of ours from its shot, the shot given back (its routine's state 3)
void Stick(Ps2Cpu* c, uint32_t shot)
{
    if (Flight* f = FlightOf(shot))
    {
        f->shot = 0;
    }
    Mine* m = nullptr;
    for (Mine& free : g_mines)
    {
        if (!free.on)
        {
            m = &free;
            break;
        }
    }
    if (m == nullptr)
    {
        return;     // (16 mines at once: this one flies on)
    }
    *m = Mine{};
    m->on = true;
    m->id = 0x80000000u | ++g_mineIds;
    m->fuse = MineFuse;
    m->beep = FirstBeep;
    m->interval = BeepStart;
    ShotPlaceOf(shot, m->place);
    FlightWay(shot, m->heading, m->pitch);
    for (uint32_t k = 0; k < ShotSize; k++)
    {
        m->shot[k] = rd8(shot + k);
    }
    if (rd8(shot + ShotHit + 3) == 2)
    {
        m->enemy = NearestEnemy(m->place);
    }
    if (m->enemy != 0)
    {
        float a = -Turn(rd16(m->enemy + EnemyFacing)), dx = m->place[0] - F(m->enemy + ShotPlace),
              dz = m->place[2] - F(m->enemy + ShotPlace + 8);
        m->offset[0] = dx * std::cos(a) + dz * std::sin(a);
        m->offset[1] = m->place[1] - F(m->enemy + ShotPlace + 4);
        m->offset[2] = -dx * std::sin(a) + dz * std::cos(a);
        m->heading += a;
    }
    if (Dart* d = DartOf(shot))
    {
        d->key = m->id;      // (the dart drawn in flight goes on)
    }
    Re4Sound::Play(MineStrike, 0x14, m->place);
    wr8(shot + ShotState, Over);
    wr8(shot + ShotHitFlag, 0);
    if (Logging())
    {
        Ps2::Log("guest weapons: mine %08x (shot %08x) sticks at %.0f %.0f %.0f %s %08x, frame %u", m->id, shot, m->place[0],
                 m->place[1], m->place[2], m->enemy != 0 ? "on enemy" : "to the room", m->enemy, rd32(g_layout->frame));
    }
}

// A stuck mine's frame: it rides on its enemy, goes off when the enemy dies or its fuse runs out, beeps ever faster
void StuckFrame(Ps2Cpu* c, Mine& m)
{
    if (m.enemy != 0)
    {
        if (rd8(m.enemy) == 0 || static_cast<int16_t>(rd16(m.enemy + EnemyHp)) <= 0)
        {
            Explode(c, m);    // (R1_Parent: the enemy it rides on dead)
            return;
        }
        float a = Turn(rd16(m.enemy + EnemyFacing));
        m.place[0] = F(m.enemy + ShotPlace) + m.offset[0] * std::cos(a) + m.offset[2] * std::sin(a);
        m.place[1] = F(m.enemy + ShotPlace + 4) + m.offset[1];
        m.place[2] = F(m.enemy + ShotPlace + 8) - m.offset[0] * std::sin(a) + m.offset[2] * std::cos(a);
    }
    PlaceDart(c, m.id, m.place, m.heading + (m.enemy != 0 ? Turn(rd16(m.enemy + EnemyFacing)) : 0.0f), m.pitch);
    if (--m.fuse <= 0)
    {
        Explode(c, m);
        return;
    }
    if (--m.beep == 0)
    {
        m.beep = m.interval;
        m.interval = std::max(m.interval - 1, BeepLeast);
        Re4Sound::Play(MineBeep, 5, m.place);
    }
}
}

void MinesFrame(Ps2Cpu* c)
{
    for (Mine& m : g_mines)
    {
        if (m.on)
        {
            StuckFrame(c, m);
        }
    }
}

void ReloadSlot(Ps2Cpu* c, Ps2Function original)
{
    constexpr uint32_t None = 0xFF, LoadAction = 1;
    const uint32_t character = c->r[4].uw[0], item = c->r[5].uw[0] & 0xFF, action = c->r[6].uw[0];
    original(c);
    if (c->r[2].uw[0] != None || action != LoadAction)
    {
        return;
    }
    // the game's 0x583C90 took the first combination with this action; the others after it, in the class's order
    const uint32_t cls = rd8(g_layout->items + 0x3Cu * item + 0x2B);
    if (cls == 0xFF)
    {
        return;
    }
    const uint32_t row = g_layout->classes + 0x18u * cls;
    const uint32_t first = g_layout->combinations + 2u * rd16(row + 4);
    const int count = static_cast<int16_t>(rd16(row + 6));
    bool skipped = false;
    for (int k = 0; k < count; k++)
    {
        const uint32_t triple = first + 6u * static_cast<uint32_t>(k);
        if (rd16(triple + 4) != LoadAction)
        {
            continue;
        }
        if (!skipped)
        {
            skipped = true;   // (the one the game looked for)
            continue;
        }
        const uint32_t slot = CallGame(c, g_layout->packSlotOf, character, 0, rd16(triple)) & 0xFF;
        if (slot != None)
        {
            c->r[2].ud[0] = slot;
            return;
        }
    }
}

static uint32_t g_fileEnd = 0;   // the end of the file last read into the load buffer (0: none read there)

void FileRead(Ps2Cpu* c, Ps2Function original)
{
    const uint32_t where = c->r[5].uw[0];
    original(c);
    if (where == rd32(g_layout->loadBufferAt))
    {
        const int32_t bytes = c->r[2].sw[0];
        g_fileEnd = bytes > 0 ? where + static_cast<uint32_t>(bytes) : 0;
    }
}

// Where a texture of the file in the load buffer is unpacked: the game's place, or past the file's end when the file reaches
// it
static uint32_t TexturePlace(uint32_t place)
{
    const uint32_t buffer = rd32(g_layout->loadBufferAt);
    if (place != buffer + g_layout->textureScratch || g_fileEnd <= place)
    {
        return place;
    }
    return (g_fileEnd + 0x3F) & ~0x3Fu;
}

void TextureUnpack(Ps2Cpu* c, Ps2Function original)
{
    const uint32_t place = TexturePlace(c->r[5].uw[0]);
    const bool moved = place != c->r[5].uw[0];
    c->r[5].ud[0] = place;
    original(c);
    const uint32_t roomEnd = rd32(g_layout->loadRoomAt) + g_layout->loadRoomSize;
    if (moved && c->r[5].uw[0] > roomEnd)
    {
        Ps2::Log("guest weapons: a texture unpacked past the load room's end (%08x > %08x): the model file is too big", c->r[5].uw[0],
                 roomEnd);
    }
}

void TextureTake(Ps2Cpu* c, Ps2Function original)
{
    c->r[4].ud[0] = TexturePlace(c->r[4].uw[0]);
    original(c);
}

void ShotFrame(Ps2Cpu* c, Ps2Function original)
{
    uint32_t shot = c->r[4].uw[0];
    if (g_layout == nullptr || g_layout->mineNumber == 0 || rd8(shot + ShotNumber) != g_layout->mineNumber)
    {
        original(c);
        return;
    }
    uint8_t state = rd8(shot + ShotState);
    if (state == Flying && rd8(shot + ShotHitFlag) != 0)
    {
        Stick(c, shot);
        return;
    }
    original(c);   // (the launchers' rounds' routine flies it, makes a blast's shot give itself back)
    uint8_t now = rd8(shot + ShotState);
    if (state == Flying && now == Flying)
    {
        float heading = 0, pitch = 0, place[3];
        FlightWay(shot, heading, pitch);
        ShotPlaceOf(shot, place);
        PlaceDart(c, shot, place, heading, pitch);
        Flight* f = FlightOf(shot);
        float y = F(shot + ShotPlace + 4), was = F(shot + ShotBefore + 4);
        if (f != nullptr && y < f->floor && was >= f->floor)
        {
            float t = (was - f->floor) / (was - y);
            for (uint32_t k = 0; k < 12; k += 4)
            {
                SetF(shot + ShotPlace + k, F(shot + ShotBefore + k) + t * (F(shot + ShotPlace + k) - F(shot + ShotBefore + k)));
            }
            SetF(shot + ShotPlace + 4, f->floor);
            Stick(c, shot);
            return;
        }
    }
    if (state == 0 && now == Flying)
    {
        // just made: RE4's speed and flight; the floor its owner stands on
        SetF(shot + ShotSpeed, MineSpeed);
        wr16(shot + ShotFlight, static_cast<uint16_t>(MineFlight));
        Flight* f = FlightOf(shot);
        f = f != nullptr ? f : FlightOf(0);
        if (f != nullptr)
        {
            *f = Flight{shot, F(rd32(shot + ShotOwner) + ShotPlace + 4)};
        }
        if (Logging())
        {
            Ps2::Log("guest weapons: mine %08x fired from %.0f %.0f %.0f", shot, F(shot + ShotPlace), F(shot + ShotPlace + 4),
                     F(shot + ShotPlace + 8));
        }
    }
    else if (state == Flying && now == Over)
    {
        // its flight over without a hit: RE4's goes off (the shot alive this frame yet)
        if (Flight* f = FlightOf(shot))
        {
            f->shot = 0;
        }
        DropDart(c, shot);
        Blast(c, shot);
    }
}

int MineBlastOf(uint32_t attacker, uint32_t enemy)
{
    // RE4's: the dart's own hit is the Mine Thrower's (emMineHitCk: type 0xE), its blast the mine's 0x2D (em10.cpp:1644's
    // heavy reactions list it; BombWait2 passes 0x13 to PlWepHitCheck2, whose body the decomp doesn't have): a hit that does
    // damage the frame of a blast or the next, by its owner, is the blast's
    uint32_t now = rd32(g_layout->frame);
    if (attacker == g_blastOwner && Since(g_blastFrame, now) >= 0 && Since(g_blastFrame, now) <= 1 &&
        (enemy == 0 || static_cast<int16_t>(rd16(enemy + Damage)) > 0))
    {
        return 0x2D;
    }
    return -1;
}

// ---- the item messages' second table
namespace
{
constexpr uint32_t FirstTable = 0x4204, SecondHead = 0x40, MessageEntries = 4, RangeCount = 10, CategoryCount = 9;
constexpr uint32_t SecondMagic = 0x4D344552;   // "RE4M"

// The second table's address and range bytes when it has `kind`'s message; 0 otherwise
uint32_t SecondFor(uint32_t messages, uint32_t kind, uint8_t* ranges)
{
    if (messages == 0 || rd32(messages + FirstTable) != SecondMagic)
    {
        return 0;
    }
    for (uint32_t k = 0; k < RangeCount; k++)
    {
        ranges[k] = rd8(messages + FirstTable + 8 + k);
    }
    for (uint32_t c = 0; c < CategoryCount; c++)
    {
        uint32_t first = rd16(g_layout->categories + 4 * c), count = rd16(g_layout->categories + 4 * c + 2);
        if (kind < first || kind >= first + count)
        {
            continue;
        }
        uint32_t table = messages + FirstTable + SecondHead;
        for (uint32_t i = ranges[c]; i < ranges[c + 1]; i++)
        {
            if (rd8(table + MessageEntries + 4 * i + 3) == kind - first)
            {
                return table;
            }
        }
        return 0;
    }
    return 0;
}

void WithMessagesOf(Ps2Cpu* c, Ps2Function original, uint32_t kind)
{
    uint32_t pointer = c->r[28].uw[0] + static_cast<uint32_t>(g_layout->messagesFromGp);
    uint8_t ranges[RangeCount], kept[RangeCount];
    uint32_t messages = rd32(pointer);
    uint32_t second = g_layout != nullptr && g_layout->categories != 0 ? SecondFor(messages, kind, ranges) : 0;
    if (second == 0)
    {
        original(c);
        return;
    }
    for (uint32_t k = 0; k < RangeCount; k++)
    {
        kept[k] = rd8(g_layout->entryRanges + k);
        wr8(g_layout->entryRanges + k, ranges[k]);
    }
    wr32(pointer, second);
    original(c);
    wr32(pointer, messages);
    for (uint32_t k = 0; k < RangeCount; k++)
    {
        wr8(g_layout->entryRanges + k, kept[k]);
    }
}
}

void MessageByKind(Ps2Cpu* c, Ps2Function original)
{
    if (g_layout == nullptr)
    {
        original(c);
        return;
    }
    WithMessagesOf(c, original, c->r[4].uw[0] & 0xFFFF);
}

void MessageByItem(Ps2Cpu* c, Ps2Function original)
{
    if (g_layout == nullptr)
    {
        original(c);
        return;
    }
    WithMessagesOf(c, original, rd16(c->r[4].uw[0] + 6));
}
}
