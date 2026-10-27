// Resident Evil 4's weapons' own rules in Outbreak (guest_weapons.h)
#include "guest_weapons.h"

#include "ps2/iop.h"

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
const Layout File1 = {.playMode = 0x3065C2,
                      .frame = 0x23BA98,
                      .characters = 0x476DD0,
                      .characterSize = 0x10E0,
                      .characterCount = 4,
                      .items = 0x3967D0,
                      .classes = 0x716980,
                      .field = {.inHand = 0xC7C, .number = 0xCA8, .motion = 0x54F, .pressed = 0xF78, .held = 0xF80},
                      .attackButton = 0x20,
                      .reloadMotion = 0x1C,
                      .icons = 0x720AA0};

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
constexpr std::array<Rules, 16> Weapons = {{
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
constexpr uint32_t Position = 0x38, Kind = 3;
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

void CharactersUpdate(Ps2Cpu* c, Ps2Function original)
{
    original(c);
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
    if (slot >= 0 && Logging())
    {
        Ps2::Log("guest weapons: character %d, weapon %u (RE4's %d): hit enemy kind %u (sphere %u), damage %d", slot,
                 rd16(attacker + g_layout->field.number), Re4WeaponOf(attacker), rd8(enemy + Kind), rd8(enemy + HitSphere),
                 damage);
    }
    if (rules == nullptr || damage <= 0 || rd8(enemy + Kind) != ZombieKind)
    {
        original(c);
        return;
    }
    uint8_t sphere = rd8(enemy + HitSphere);
    uint32_t table = rd32(enemy + Spheres);
    if (table == 0 || sphere >= rd8(enemy + SphereCount) || rd8(table + SphereSize * sphere + SphereBone) != ZombieHead)
    {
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

int Re4WeaponOf(uint32_t attacker)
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
}
