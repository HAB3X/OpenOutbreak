// Resident Evil 4's weapons' own rules in Outbreak (guest_weapons.h)
#include "guest_weapons.h"

#include "mods.h"

#include "re4_effects_game.h"
#include "re4_enemies.h"
#include "re4_objects.h"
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
extern "C" void game_005815c0(Ps2Cpu* c);
extern "C" void game_00561270(Ps2Cpu* c);

namespace
{
// Outbreak's own weapons as the nearest RE4 kind, by the weapon number a character holds (+0xCA8: the class's +0xE for the
// player, its +0xF for a partner; File 1's classes of every scenario and the attack records' +0x12 type, 0x6E7C90: 3 a
// firearm, 1 melee, 6 an explosion, 0 a push). RE4's numbers: WEP_INFO's (tools/guest/re4_weapons.json's weapon_number:
// Punisher 1, Handgun 2, Red9 3, Blacktail 4, Broken Butterfly 5, Killer7 6, Shotgun 7, Striker 8, Rifle 9, semi-auto
// Rifle 0xA, TMP 0xB, Chicago Typewriter 0xC, Rocket Launcher 0xD, Handcannon 0xF, Knife 0x10, Matilda 0x11, Hand Grenade
// 0x13, Incendiary Grenade 0x16, Flash Grenade 0x17, Riot Gun 0x21); the decomp's em10.cpp names the others: 0, 0x14 and
// 0x22-0x25 the hand-to-hand blows (em10DmSetWep00, 0x25 the palm strike), 0x12/0x13 the grenade blasts and 0x2D the mine
// (the heavy weapons' reaction, em10.cpp:1644), 0x17 the flash (em10.cpp:1843)
constexpr std::array<OutbreakWeapon, 36> File1Weapons = {{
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
constexpr std::array<OutbreakWeapon, 7> File1PlayerMelee = {{
    {0x20, 0x14},  // the Iron Pipes
    {0x21, 0x14},  // the Long Pole, the Crutches
    {0x23, 0x14},  // the Deck Brush, Wooden Pole, Stick
    {0x24, 0x10},  // the Spear: a blade
    {0x29, 0x24},  // the Hammer and the Concrete Chunk: the heaviest blow of 0x22-0x25 short of the palm strike's flight
    {0x2B, 0x13},  // the Medicine Bottle (Gray), thrown: an explosive liquid, a grenade's blast
    {0x2C, -1},    // the Medicine Bottle (Yellow), thrown: acid, nothing like it in RE4
}};
}

const Layout File1 = {.playMode = 0x3065C2,
                      .frame = 0x23BA98,
                      .characters = 0x476DD0,
                      .characterSize = 0x10E0,
                      .characterCount = 4,
                      .items = 0x3967D0,
                      .classes = 0x716980,
                      .combinations = 0x7177A0,
                      .packSlotOf = game_00555f80,
                      .field = {.inHand = 0xC7C, .pack = 0xC84, .number = 0xCA8, .motion = 0x54F, .pressed = 0xF78, .held = 0xF80},
                      .attackButton = 0x20,
                      .reloadMotion = 0x1C,
                      .icons = 0x720AA0,
                      .iconCount = 117,
                      .iconFileAt = 0,
                      .messagesAfterIcons = false,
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
                      .grenadeNumber = 0x30,
                      .grenades = {{{0x21, 0x6D, 0x01}, {0x22, 0x6E, 0x02}, {0x23, 0x6F, 0x0E}}},
                      .dropItem = game_005815c0,
                      .itemCount = 256,
                      .currentRoom = 0x3065AC,
                      .showItem = game_00561270,
                      .healing = {{{0x13F, 600, false, 0x06},     // Green Herb (item.cpp's use)
                                   {0x140, 0, false, 0x19},       // Red Herb (mixed only)
                                   {0x141, 0, false, 0x1C},       // Yellow Herb (mixed only)
                                   {0x142, 1300, false, 0x12},    // Green Herb (X2)
                                   {0x143, 2400, false, 0x13},    // Green Herb (X3)
                                   {0x144, 2400, false, 0x14},    // Mixed Herbs (G+R)
                                   {0x145, 600, true, 0x16},      // Mixed Herbs (G+Y)
                                   {0x146, 0, false, 0xA8},       // Mixed Herbs (R+Y) (mixed only)
                                   {0x147, 2400, true, 0x15},     // Mixed Herbs (G+R+Y)
                                   {0x148, 2400, false, 0x05},    // First Aid Spray
                                   {0x149, 400, false, 0x08},     // Chicken Egg
                                   {0x14A, 800, false, 0x09},     // Brown Chicken Egg
                                   {0x14B, 2400, false, 0x0A}}},  // Gold Chicken Egg
                      .ammunition = {{{0x108, 0x46},     // Mine-Darts
                                      {0x109, 0x04},     // Handgun Ammo
                                      {0x10A, 0x18},     // Shotgun Shells
                                      {0x10B, 0x07},     // Rifle Ammo
                                      {0x10C, 0x20},     // TMP Ammo
                                      {0x10D, 0x00},     // Magnum Ammo
                                      {0x10E, 0x1A},     // Handcannon Ammo
                                      {0x10F, 0x6A}}},   // Chicago Typewriter Ammo
                      .healAmounts = 0x6D62B8,
                      .hitPoints = 0x544,
                      .hitPointsMax = 0x546,
                      .loadRoomAt = 0x3065D8,
                      .loadRoomSize = 0x5C0000,
                      .loadBufferAt = 0x3065DC,
                      .textureScratch = 0x180000,
                      .modelsHeapSizeAt = 0x2821AC,
                      .modelsHeapTaken = 0x19EAC4,
                      .enemies = 0x3FFCA0,
                      .enemySize = 0xD90,
                      .enemyCount = 50,
                      .outbreakWeapons = File1Weapons,
                      .playerMelee = File1PlayerMelee};

namespace
{
struct Grenade;
// (src below: RE4's grenades)
bool GrenadeBlast(uint32_t attacker, int& re4Weapon, Grenade*& grenade);
bool CatchFire(Grenade& g, uint32_t enemy);
// (src below: RE4's drops)
void ShowDropped(Ps2Cpu* c);
}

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
    uint8_t item;            // RE4's item id (item.cpp's)
    uint8_t ammo;            // its rounds' RE4 item id (WEP_INFO's bullet_id), NoAmmo none
};
constexpr uint8_t NoAmmo = 0xFF;
constexpr std::array<Rules, 17> Weapons = {{
    {8, 16, 71, false, Head::Handgun, 0x3, 0x25, 0x04},     // the Red9 (RE4 item 0x25, weapon 3)
    {0x13, 46, 91, false, Head::Shotgun, 0x7, 0x2C, 0x18},  // the Shotgun (0x2C, weapon 7)
    {0xE, 21, 110, false, Head::Handgun, 0x5, 0x29, 0x00},  // the Broken Butterfly (0x29, weapon 5)
    {0x11, 14, 52, false, Head::Handgun, 0x11, 0x03, 0x04},  // the Matilda (0x03, weapon 0x11; a press fires its burst)
    {0x15, 3, 71, true, Head::Handgun, 0xb, 0x30, 0x20},    // the TMP (0x30, weapon 0xB)
    {0x12, 14, 51, false, Head::Handgun, 0x1, 0x21, 0x04},  // the Punisher (0x21, weapon 1)
    {0x10, 21, 55, false, Head::Handgun, 0x6, 0x2A, 0x00},  // the Killer7 (0x2A, weapon 6)
    {0x17, 72, 0, false, Head::Plain, 0xd, 0x35, NoAmmo},     // the Rocket Launcher (0x35, weapon 0xD: RE4's is fired once, never reloaded)
    {0x19, 82, 120, false, Head::Rifle, 0x9, 0x2E, 0x07},   // the Rifle (0x2E, weapon 9)
    {0xA, 14, 51, false, Head::Handgun, 0x4, 0x27, 0x04},   // the Blacktail (0x27, weapon 4; item kind 9 of its own)
    {3, 33, 90, false, Head::Shotgun, 0x8, 0x2D, 0x18},     // the Striker (0x2D, weapon 8; kind 0xC)
    {6, 46, 91, false, Head::Shotgun, 0x21, 0x94, 0x18},     // the Riot Gun (0x94, weapon 0x21; kind 0xF)
    {0xD, 55, 70, false, Head::Rifle, 0xa, 0x2F, 0x07},     // the semi-auto Rifle (0x2F, weapon 0xA; kind 0x10)
    {0x26, 35, 110, false, Head::Handgun, 0xf, 0x37, 0x1A}, // the Handcannon (0x37, weapon 0xF; kind 0x11)
    {0x28, 3, 85, true, Head::Handgun, 0xc, 0x34, 0x6A},    // the Chicago Typewriter (0x34, weapon 0xC; kind 0x12)
    {0x2D, 31, 0, false, Head::Plain, 0x10, 0x38, NoAmmo},     // the Combat Knife (0x38, weapon 0x10; melee kind 120)
    {0x2F, 40, 103, false, Head::Plain, 0xE, 0x36, 0x46},     // the Mine Thrower (0x36, weapon 0xE; its dart's hit, its blast 0x2D)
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

// The frame the player last fired (a shot made by the fire code, or his grenade or mine going off: RE4's STA_PL_FIRE, set by
// the player's shot and by the blasts of objSubWep.cpp and emmine.cpp)
uint32_t g_playerFiredFrame = 0xFFFFFFFF;
void NoteFired(uint32_t character)
{
    if (character == Record(0))
    {
        g_playerFiredFrame = rd32(g_layout->frame);
    }
}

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
    ShowDropped(c);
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
    int grenade = -1;
    Grenade* fire = nullptr;
    const bool blast = Single() && GrenadeBlast(attacker, grenade, fire);
    if (!blast && slot >= 0 && g_layout->grenadeNumber != 0 && rd16(attacker + g_layout->field.number) == g_layout->grenadeNumber)
    {
        return;      // a thrown grenade touching an enemy: nothing (RE4's flies through)
    }
    if (blast)
    {
        // a grenade's blast hits no part (no head rule); an incendiary's fire catches an enemy once
        // a Ganado burns as RE4's does (Re4Enemies::InFire) each of the fire's hits, which are no hits of their own (RE4's
        // fire is a damage area, not a weapon's hit); another enemy takes the fire's 500 once
        if (fire != nullptr && Re4Enemies::InFire(enemy))
        {
            return;
        }
        if (fire != nullptr && !CatchFire(*fire, enemy))
        {
            wr16(enemy + Damage, 0);
        }
        original(c);
        return;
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
    const int hpNow = static_cast<int16_t>(rd16(enemy + g_layout->hitPoints));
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
constexpr uint32_t IconBytes = 0x900, PaletteBytes = 2 * 0x400;

// The more icons' block after the second message table: the messages (the first table, FirstTable bytes) right after the
// icons, the second table's head and table, then the block from the next 64 byte boundary (tools/guest/re4_weapons_outbreak.py's
// item_file_members); 0 when the second table isn't there
namespace
{
uint32_t IconsAfterMessages(uint32_t messages);
}

void IconSetup(Ps2Cpu* c, Ps2Function original)
{
    if (g_layout == nullptr)
    {
        original(c);
        return;
    }
    uint32_t file = g_layout->iconFileAt != 0 ? rd32(g_layout->iconFileAt) : c->r[5].uw[0];
    uint32_t after = file + g_layout->iconCount * IconBytes + PaletteBytes;
    if (g_layout->messagesAfterIcons)
    {
        // (the icons and the messages stay loaded where they are: the more icons are read there, nothing moved)
        uint32_t block = IconsAfterMessages(after);
        original(c);
        g_moreIcons = block != 0 && rd32(block) == MoreIconsMagic ? block + MoreIconsHead : 0;
        g_moreCount = g_moreIcons != 0 ? rd32(block + 4) : 0;
        if (Logging() && g_moreCount != 0)
        {
            Ps2::Log("guest weapons: %u more icons at %08x", g_moreCount, g_moreIcons);
        }
        return;
    }
    if (rd32(after) == MoreIconsMagic)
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
    int grenade = -1;
    Grenade* thrown = nullptr;
    if (GrenadeBlast(attacker, grenade, thrown))
    {
        return grenade;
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
        for (const OutbreakWeapon& w : g_layout->playerMelee)
        {
            if (w.number == number)
            {
                return w.re4;
            }
        }
    }
    for (const OutbreakWeapon& w : g_layout->outbreakWeapons)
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
// An attack (0x5A9960's): +0xD its number, +0x10 its shape (a type, 2 spheres, and a pointer to the spheres: 16 bytes each)
constexpr uint32_t AttackNumber = 0xD, SphereBytes = 16, SphereRadius = 0xC;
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
// The enemies (Layout::enemies): +0 alive, +0x38 the place, +0x92 the facing (a turn is 0x10000), the hit points (s16) at the
// Layout's hitPoints. A dart sticks to the enemy whose middle is nearest it (within 80) when it hit one (+0x114's +3 2)
constexpr uint32_t EnemyFacing = 0x92;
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

// The object `key` drawn as a floor item of `kind` (a dart, a grenade) at `place`, its model's +z (RE4's dart lies along it,
// its tip at +z) along `heading` (from +z toward +x) and `pitch` (up): the matrix Ry(heading) Rx(pitch) as the floor items
// keep theirs
void PlaceObject(Ps2Cpu* c, uint32_t key, uint16_t kind, const float* place, float heading, float pitch)
{
    Dart* d = DartOf(key);
    if (d == nullptr)
    {
        d = DartOf(0);
        if (d == nullptr || kind == 0)
        {
            return;
        }
        uint32_t object = CallGame(c, g_layout->makeObject, kind, 0);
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

void DropObject(Ps2Cpu* c, uint32_t key)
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
    NoteFired(g_blastOwner);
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
    DropObject(c, m.id);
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
    for (uint32_t n = 0; n < g_layout->enemyCount; n++)
    {
        uint32_t e = g_layout->enemies + n * g_layout->enemySize;
        if (rd8(e) == 0 || static_cast<int16_t>(rd16(e + g_layout->hitPoints)) <= 0)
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
        if (rd8(m.enemy) == 0 || static_cast<int16_t>(rd16(m.enemy + g_layout->hitPoints)) <= 0)
        {
            Explode(c, m);    // (R1_Parent: the enemy it rides on dead)
            return;
        }
        float a = Turn(rd16(m.enemy + EnemyFacing));
        m.place[0] = F(m.enemy + ShotPlace) + m.offset[0] * std::cos(a) + m.offset[2] * std::sin(a);
        m.place[1] = F(m.enemy + ShotPlace + 4) + m.offset[1];
        m.place[2] = F(m.enemy + ShotPlace + 8) - m.offset[0] * std::sin(a) + m.offset[2] * std::cos(a);
    }
    PlaceObject(c, m.id, g_layout->dartKind, m.place, m.heading + (m.enemy != 0 ? Turn(rd16(m.enemy + EnemyFacing)) : 0.0f), m.pitch);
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

// ---- RE4's grenades (objSubWep.cpp, pl_grenade.cpp; RE4's millimetres a tenth of Outbreak's centimetres, both 30 frames a
// second). Thrown: (0, 30, 283.5) a frame turned up by 15 degrees (setThrowSpeed's level throw, h_ang) and by the thrower's
// facing, a random 15 sideways; 20 a frame less upward each frame (cSubWep's gravity); on the floor or a wall the speed
// reflected at half (bounce: Outbreak's round finds the walls, its hit flag, the room's ground the floor). The hand grenade
// goes off 45 frames after the throw (moveNormal: scrAdjust not done); the incendiary and the flash on their first floor hit
// faster than 10 (bounce, Flag 1), or vanish after 300 frames. The blasts (explode): the hand grenade's core effect 0x0D (the
// scorch 0x1A on a floor) and SndCall(1, 0x14), hit type 0x13 within 6000; the incendiary's 0x0B (0x26 burning the floor
// within 200 of it) and SndCall(1, 0x22), a fire area of 2500 for 75 frames (DmgMgr type 1, 1500 high); the flash's screen
// flash 0x3F and 0x0C and SndCall(1, 0x13), hit type 0x17 within 15000
enum class GrenadeType : uint8_t
{
    Hand,
    Fire,
    Flash
};
struct GrenadeRule
{
    int fuse;              // frames from the throw until it goes off (Hand) or vanishes
    float reach;           // its blast's reach (centimetres)
    int effect;            // its core effect set
    int floorEffect;       // and the one on the floor under it (-1 none)
    uint16_t sound;        // its blast's sound, pl00.snd block 1
    int re4Weapon;         // the hit's type to a Ganado (Re4WeaponOf), -1 none
};
constexpr std::array<GrenadeRule, 3> GrenadeRules = {{
    {45, 600.0f, 0x0D, 0x1A, 0x14, 0x13},
    {300, 250.0f, 0x0B, 0x26, 0x22, -1},
    {300, 1500.0f, 0x0C, -1, 0x13, 0x17},
}};
constexpr float ThrowForward = 28.35f, ThrowUp = 3.0f, ThrowTilt = -0.2617994f, ThrowSideways = 1.5f, Gravity = 2.0f;
constexpr uint8_t EnemyHit = 2;   // +0x114's +3 when the round hit an enemy
constexpr float BounceRate = 0.5f, BlowSpeed = 1.0f, FireFloor = 20.0f;
constexpr int FireFrames = 75, FireEvery = 15, FlashEffect = 0x3F;
constexpr uint8_t CoreEffects = 0;
const Re4Sound::Bank GrenadeSounds{"pl00.snd", 1};
constexpr uint16_t ThrowSound = 1;

struct Grenade
{
    uint32_t shot = 0;           // its shot (a launcher's round, flown by us); 0 a free entry
    GrenadeType type = GrenadeType::Hand;
    uint16_t kind = 0;           // the item kind thrown (its model)
    float speed[3] = {};
    float floor = 0;             // its thrower's floor (where the room's ground isn't known)
    float spin = 0;
    int fuse = 0;
    int fire = 0;                // frames of its fire left (an incendiary gone off)
    std::array<uint32_t, 16> burned{};   // the enemies its fire has caught (RE4's Eff_timer: once in 120 frames)
};
std::array<Grenade, 8> g_grenades;
uint32_t g_grenadeBlastFrame = 0xFFFFFFFF, g_grenadeBlastOwner = 0;
int g_grenadeBlastWeapon = -1;

Grenade* GrenadeOf(uint32_t shot)
{
    for (Grenade& g : g_grenades)
    {
        if (g.shot == shot)
        {
            return &g;
        }
    }
    return nullptr;
}

const GrenadeRule& RuleOf(const Grenade& g) { return GrenadeRules[static_cast<size_t>(g.type)]; }

// The ground under `place` (centimetres): the room's, else the thrower's floor
float GroundUnder(const Grenade& g, const float* place)
{
    float height = 0;
    return Re4Objects::GroundHeight(place[0], place[1], place[2], 50.0f, height) ? height : g.floor;
}

// The blast's attack made by its shot (alive at the blast's place): Outbreak's explosion of the grenade's attack number, its
// reach RE4's (Sweep)
void GrenadeAttack(Ps2Cpu* c, const Grenade& g)
{
    g_grenadeBlastFrame = rd32(g_layout->frame);
    g_grenadeBlastOwner = rd32(g.shot + ShotOwner);
    g_grenadeBlastWeapon = RuleOf(g).re4Weapon;
    NoteFired(g_grenadeBlastOwner);
    CallGame(c, g_layout->makeAttack, g.shot, g_layout->grenades[static_cast<size_t>(g.type)].blast, 0);
}

// It goes off where it is: RE4's effects and sound, its blast; the hand grenade's and the flash's shot given back, the
// incendiary's kept for its fire
void GoOff(Ps2Cpu* c, Grenade& g)
{
    const GrenadeRule& rule = RuleOf(g);
    float place[3];
    ShotPlaceOf(g.shot, place);
    DropObject(c, g.shot);
    if (g.type == GrenadeType::Flash)
    {
        Re4Effects::Spawn(CoreEffects, FlashEffect, 0, -1, nullptr, nullptr);
    }
    Re4Effects::Spawn(CoreEffects, rule.effect, 0, -1, place, nullptr);
    if (rule.floorEffect >= 0 && place[1] - GroundUnder(g, place) < FireFloor)
    {
        Re4Effects::Spawn(CoreEffects, rule.floorEffect, 0, -1, place, nullptr);
    }
    Re4Sound::Play(GrenadeSounds, rule.sound, place);
    GrenadeAttack(c, g);
    if (Logging())
    {
        Ps2::Log("guest weapons: grenade %08x (kind %#x) goes off at %.0f %.0f %.0f, frame %u", g.shot, g.kind, place[0], place[1],
                 place[2], rd32(g_layout->frame));
    }
    if (g.type == GrenadeType::Fire)
    {
        g.fire = FireFrames;
        return;
    }
    wr8(g.shot + ShotState, Over);
    g = Grenade{};
}

// Just thrown (its shot made by the fire code, flying from the launcher's muzzle): RE4's throw from its thrower's facing
void Throw(Ps2Cpu* c, uint32_t shot)
{
    Grenade* g = GrenadeOf(0);
    uint32_t owner = rd32(shot + ShotOwner);
    uint8_t item = rd8(owner + g_layout->field.inHand);
    uint16_t kind = item != 0 ? rd16(g_layout->items + 0x3Cu * item + 6) : 0;
    size_t type = 0;
    while (type < g_layout->grenades.size() && g_layout->grenades[type].kind != kind)
    {
        type++;
    }
    if (g == nullptr || type == g_layout->grenades.size())
    {
        wr8(shot + ShotState, Over);      // (eight grenades out at once, or not thrown from a grenade: nothing)
        return;
    }
    static std::minstd_rand random(1);
    std::uniform_real_distribution<float> sideways(-ThrowSideways, ThrowSideways);
    *g = Grenade{};
    g->shot = shot;
    g->type = static_cast<GrenadeType>(type);
    g->kind = kind;
    g->fuse = RuleOf(*g).fuse;
    g->floor = F(owner + ShotPlace + 4);
    float up = ThrowUp * std::cos(ThrowTilt) - ThrowForward * std::sin(ThrowTilt);
    float forward = ThrowUp * std::sin(ThrowTilt) + ThrowForward * std::cos(ThrowTilt);
    float side = sideways(random), facing = Turn(rd16(owner + EnemyFacing));
    g->speed[0] = forward * std::sin(facing) + side * std::cos(facing);
    g->speed[1] = up;
    g->speed[2] = forward * std::cos(facing) - side * std::sin(facing);
    if (static_cast<int16_t>(rd16(g_layout->items + 0x3Cu * item + 0x24)) <= 0)
    {
        CallGame(c, g_layout->dropItem, item);   // (the last thrown: RE4's hand ends empty, the item gone)
    }
    SetF(shot + ShotSpeed, 0.0f);         // (moved by us: the round's routine leaves it where it is)
    wr16(shot + ShotFlight, 0x7FFF);
    float place[3];
    ShotPlaceOf(shot, place);
    Re4Sound::Play(GrenadeSounds, ThrowSound, place);
    if (Logging())
    {
        Ps2::Log("guest weapons: grenade %08x (kind %#x) thrown from %.0f %.0f %.0f, speed %.1f %.1f %.1f", shot, kind, place[0],
                 place[1], place[2], g->speed[0], g->speed[1], g->speed[2]);
    }
}

// A thrown grenade's frame, after its round's routine (which leaves it where it is): RE4's flight and bounces
void GrenadeFlight(Ps2Cpu* c, Grenade& g)
{
    float place[3], next[3];
    ShotPlaceOf(g.shot, place);
    if (g.fire > 0)
    {
        if (--g.fire % FireEvery == 0)
        {
            GrenadeAttack(c, g);
        }
        if (g.fire == 0)
        {
            wr8(g.shot + ShotState, Over);
            g = Grenade{};
        }
        return;
    }
    if (--g.fuse <= 0)
    {
        if (g.type == GrenadeType::Hand)
        {
            GoOff(c, g);
            return;
        }
        DropObject(c, g.shot);
        wr8(g.shot + ShotState, Over);
        g = Grenade{};
        return;
    }
    g.speed[1] -= Gravity;
    for (uint32_t k = 0; k < 3; k++)
    {
        next[k] = place[k] + g.speed[k];
    }
    float ground = GroundUnder(g, next);
    if (next[1] <= ground)
    {
        next[1] = ground;
        if (std::fabs(g.speed[1]) > BlowSpeed && g.type != GrenadeType::Hand)
        {
            for (uint32_t k = 0; k < 3; k++)
            {
                SetF(g.shot + ShotPlace + 4 * k, next[k]);
            }
            GoOff(c, g);
            return;
        }
        g.speed[0] *= BounceRate;
        g.speed[1] *= -BounceRate;
        g.speed[2] *= BounceRate;
    }
    for (uint32_t k = 0; k < 3; k++)
    {
        SetF(g.shot + ShotBefore + 4 * k, place[k]);
        SetF(g.shot + ShotPlace + 4 * k, next[k]);
    }
    g.spin += 0.3f;
    PlaceObject(c, g.shot, g.kind, next, std::atan2(g.speed[0], g.speed[2]), g.spin);
}

// A grenade's shot's frame (the dispatcher's): its round's routine runs it, standing (speed 0), but for a hit: on a wall it
// bounces back the way it came at half its speed (RE4's reflection, without the wall's normal); an enemy it flies through
// (RE4's grenade meets the room only: cSubWep's EatMgr collision)
void GrenadeShotFrame(Ps2Cpu* c, Ps2Function original, uint32_t shot)
{
    uint8_t state = rd8(shot + ShotState);
    Grenade* g = GrenadeOf(shot);
    if (g != nullptr && g->fire == 0 && state == Flying && rd8(shot + ShotHitFlag) != 0)
    {
        if (rd8(shot + ShotHit + 3) != EnemyHit)
        {
            g->speed[0] *= -BounceRate;
            g->speed[2] *= -BounceRate;
            for (uint32_t k = 0; k < 12; k += 4)
            {
                SetF(shot + ShotPlace + k, F(shot + ShotBefore + k));
            }
        }
        wr8(shot + ShotHitFlag, 0);
        wr8(shot + ShotHit + 3, 0);
    }
    if (state == 0)
    {
        // made: flying, as the round's routine sets it going, without the round's trail (0x553FD0's state 0 starts its
        // smoke and glow, 0x5AE5E0): a grenade has none
        for (uint32_t k = 0; k < 12; k += 4)
        {
            SetF(shot + ShotBefore + k, F(shot + ShotPlace + k));
        }
        wr8(shot + ShotState, Flying);
        Throw(c, shot);
        return;
    }
    original(c);
    g = GrenadeOf(shot);
    if (g != nullptr && rd8(shot + ShotState) == Flying)
    {
        GrenadeFlight(c, *g);
    }
    else if (g != nullptr)
    {
        DropObject(c, shot);
        *g = Grenade{};        // (its routine ended it: a scene's start)
    }
}

// A hit by a grenade's blast (the frame it's made or the next, by its thrower): true, with its hit type to a Ganado (-1 none,
// the incendiary's fire) and the grenade (null when it's gone: the hand grenade's and the flash's shots are given back)
bool GrenadeBlast(uint32_t attacker, int& re4Weapon, Grenade*& grenade)
{
    uint32_t now = rd32(g_layout->frame);
    if (attacker != g_grenadeBlastOwner || Since(g_grenadeBlastFrame, now) < 0 || Since(g_grenadeBlastFrame, now) > 1)
    {
        return false;
    }
    re4Weapon = g_grenadeBlastWeapon;
    grenade = nullptr;
    for (Grenade& g : g_grenades)
    {
        if (g.shot != 0 && g.fire > 0 && rd32(g.shot + ShotOwner) == attacker)
        {
            grenade = &g;
        }
    }
    return true;
}

// Its fire catches `enemy` once (RE4's em10DmCk: a fire's hit then none for 120 frames, longer than the fire's 75): false
// when it has caught it already
bool CatchFire(Grenade& g, uint32_t enemy)
{
    for (uint32_t& e : g.burned)
    {
        if (e == enemy)
        {
            return false;
        }
        if (e == 0)
        {
            e = enemy;
            return true;
        }
    }
    return false;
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

// ---- RE4's healing items (item.cpp's cItemMgr::use: life of the 1200 a life starts at; a yellow herb's mix raises the
// maximum by 60, 20 times at most)
namespace
{
constexpr int Re4Life = 1200, Re4Steps = 20;
struct Life
{
    uint32_t record = 0;
    uint16_t base = 0;     // the maximum the character began with
    int raised = 0;        // the times a yellow herb's mix raised it
};
std::array<Life, 4> g_lives;

uint16_t Raised(const Life& l) { return static_cast<uint16_t>(l.base + (l.base * l.raised + Re4Steps / 2) / Re4Steps); }

// The life kept for the character in `slot`: started again at its maximum when it isn't what we raised it to (a new scenario)
Life& LifeOf(int slot, uint32_t character)
{
    Life& life = g_lives[static_cast<size_t>(slot)];
    const uint16_t max = rd16(character + g_layout->hitPointsMax);
    if (life.record != character || life.base == 0 || max != Raised(life))
    {
        life = Life{character, max, 0};
    }
    return life;
}
}

void Heal(Ps2Cpu* c, Ps2Function original)
{
    const uint32_t item = c->r[4].uw[0], character = c->r[5].uw[0];
    const uint16_t kind = rd16(item + 6);
    const auto* healing = std::find_if(g_layout->healing.begin(), g_layout->healing.end(),
                                       [kind](const Layout::Healing& h) { return h.kind == kind; });
    const int slot = Slot(character);
    if (healing == g_layout->healing.end() || slot < 0)
    {
        original(c);
        return;
    }
    Life& life = LifeOf(slot, character);
    if (healing->raises && life.raised < Re4Steps)
    {
        life.raised++;
        wr16(character + g_layout->hitPointsMax, Raised(life));
    }
    const uint32_t at = g_layout->healAmounts + 2u * kind;
    const uint16_t kept = rd16(at);
    wr16(at, static_cast<uint16_t>(std::min(healing->life * life.base / Re4Life, 0x7FFF)));
    original(c);
    wr16(at, kept);
    if (Logging())
    {
        Ps2::Log("guest weapons: character %d used RE4's kind %#x: life %u of %u (began %u, raised %d)", slot, kind,
                 rd16(character + g_layout->hitPoints), rd16(character + g_layout->hitPointsMax), life.base, life.raised);
    }
}

void Fire(Ps2Cpu* c, Ps2Function original)
{
    NoteFired(c->r[4].uw[0]);
    if (Logging() && c->r[4].uw[0] == Record(0))
    {
        Ps2::Log("guest weapons: the player fired, frame %u", rd32(g_layout->frame));
    }
    original(c);
}

bool PlayerFiredThisFrame()
{
    if (g_layout == nullptr)
    {
        return false;
    }
    const int32_t since = Since(g_playerFiredFrame, rd32(g_layout->frame));
    return since >= 0 && since <= 1;
}

namespace
{
// An item as RE4 counts it: its RE4 item id (-1 not one of RE4's) and how many it is (an ammunition box's or a grenade's
// rounds, else 1)
struct Re4Count
{
    int item = -1;
    int count = 0;
};
Re4Count Re4CountOf(uint32_t item)
{
    const uint16_t kind = rd16(item + 6);
    const int rounds = static_cast<int16_t>(rd16(item + 0x24));
    for (const Layout::Ammunition& a : g_layout->ammunition)
    {
        if (a.kind == kind)
        {
            return {a.item, rounds};
        }
    }
    for (const Layout::Grenade& g : g_layout->grenades)
    {
        if (g.kind == kind)
        {
            return {g.item, rounds};
        }
    }
    for (const Layout::Healing& h : g_layout->healing)
    {
        if (h.kind == kind)
        {
            return {h.item, 1};
        }
    }
    const uint8_t cls = rd8(item + 0x2B);
    const Rules* rules = cls != 0xFF ? RulesFor(rd8(g_layout->classes + 0x18u * cls + 0xE)) : nullptr;
    return rules != nullptr ? Re4Count{rules->item, 1} : Re4Count{};
}

// Each item the player carries (his pack's and the one in his hand, each once), its record to `use`; false when RE4's
// questions have no answer (the original game, network play)
template <typename Use> bool ForPlayerItems(Use use)
{
    if (Mods::Original() || !Single())
    {
        return false;
    }
    const uint32_t player = Record(0);
    std::array<uint8_t, 5> carried{rd8(player + g_layout->field.inHand)};
    for (uint32_t k = 0; k < 4; k++)
    {
        carried[k + 1] = rd8(player + g_layout->field.pack + k);
    }
    for (size_t i = 0; i < carried.size(); i++)
    {
        if (carried[i] != 0 && std::find(carried.begin(), carried.begin() + static_cast<std::ptrdiff_t>(i), carried[i]) ==
                                   carried.begin() + static_cast<std::ptrdiff_t>(i))
        {
            use(g_layout->items + 0x3Cu * carried[i]);
        }
    }
    return true;
}
}

int Re4ItemNum(int re4Item)
{
    int num = 0;
    ForPlayerItems([&](uint32_t item) {
        const Re4Count n = Re4CountOf(item);
        num += n.item == re4Item ? n.count : 0;
    });
    return num;
}

int Re4BulletNumTotal(int re4Ammo)
{
    int total = 0;
    ForPlayerItems([&](uint32_t item) {
        const Re4Count n = Re4CountOf(item);
        if (n.item == re4Ammo)
        {
            total += n.count;   // (a box of it)
            return;
        }
        const uint8_t cls = rd8(item + 0x2B);
        const Rules* rules = n.item >= 0 && cls != 0xFF ? RulesFor(rd8(g_layout->classes + 0x18u * cls + 0xE)) : nullptr;
        if (rules != nullptr && rules->ammo == re4Ammo)
        {
            total += static_cast<int16_t>(rd16(item + 0x24));   // (a gun of its, its rounds loaded)
        }
    });
    return total;
}

void HeapTop(Ps2Cpu* c, Ps2Function original)
{
    constexpr uint32_t ExtraRamBase = 0x02000000;
    if (g_layout == nullptr || c->r[31].uw[0] != g_layout->modelsHeapTaken || ps2_extra_ram() < ModelsHeapSize)
    {
        original(c);
        return;
    }
    // the game's 14 MB still taken from the 22 MB heap and left unused: that heap is laid out as the game lays it, and the
    // block's unused top (0x1D80000 up: tools/bh_transplant.py's BASE) keeps holding the code File 2's enemies bring
    original(c);
    wr32(g_layout->modelsHeapSizeAt, ModelsHeapSize);   // (the size the heap is built with, read again after this call)
    c->r[2].ud[0] = ExtraRamBase;
    Ps2::Log("guest weapons: the models' heap is %u MB at %08x (the extra main memory)", ModelsHeapSize >> 20, ExtraRamBase);
}

int Re4PlayerLife()
{
    if (Mods::Original() || !Single())
    {
        return 0;
    }
    const uint32_t player = Record(0);
    const Life& life = LifeOf(0, player);
    return life.base != 0 ? rd16(player + g_layout->hitPoints) * Re4Life / life.base : 0;
}

namespace
{
// The item record's fields a lying item has (the room setup's 0x561570 and 0x561270 read them; 0x581230, the pick-up,
// clears them): +0 in use, +1 its room, +2 its own number, +3 laid (1: placed as the scenario's are), +6 its kind, +8 its
// place, +0x18 its flags (1: lying where it can be picked up), +0x1C its object, +0x24 its rounds, +0x28 its carrier (0
// none), +0x2B its class, +0x30 the place it was laid at
constexpr uint32_t ItemSize = 0x3C, ItemRoom = 1, ItemNumber = 2, ItemLaid = 3, ItemKind = 6, ItemPlace = 8, ItemFlags = 0x18,
                   ItemObject = 0x1C, ItemRounds = 0x24, ItemCarrier = 0x28, ItemClass = 0x2B, ItemLaidAt = 0x30;
constexpr uint32_t Lying = 1;
constexpr int Re4Money = 0x78;

// The scenario's class of `kind` (its +0x12), -1 when the scenario's patch didn't make the kind
int ClassOf(uint16_t kind)
{
    for (uint32_t n = 0; n < 128; n++)
    {
        if (rd16(g_layout->classes + 0x18u * n + 0x12) == kind)
        {
            return static_cast<int>(n);
        }
    }
    return -1;
}

// The kind of RE4's item `re4Item` (0 none) and whether it stacks (rounds)
struct DropKind
{
    uint16_t kind = 0;
    bool rounds = false;
};
DropKind DropKindOf(int re4Item)
{
    for (const Layout::Ammunition& a : g_layout->ammunition)
    {
        if (a.item == re4Item)
        {
            return {a.kind, true};
        }
    }
    for (const Layout::Healing& h : g_layout->healing)
    {
        if (h.item == re4Item)
        {
            return {h.kind, false};
        }
    }
    for (const Layout::Grenade& g : g_layout->grenades)
    {
        if (g.item == re4Item)
        {
            return {g.kind, false};   // (one grenade an item: RE4's capacity 1)
        }
    }
    return {};
}

std::array<uint8_t, 16> g_dropped{};   // the items dropped whose objects the next update makes (0 none)
}

bool DropItem(int re4Item, int count, float x, float y, float z)
{
    if (Mods::Original() || !Single())
    {
        return false;
    }
    if (re4Item == Re4Money)
    {
        Ps2::Log("RE4 money dropped: no kind yet");
        return false;
    }
    const DropKind drop = DropKindOf(re4Item);
    if (drop.kind == 0)
    {
        Ps2::Log("guest weapons: RE4 item %#x dropped: it has no RE4 kind", re4Item);
        return false;
    }
    const int cls = ClassOf(drop.kind);
    if (cls < 0)
    {
        Ps2::Log("guest weapons: RE4 item %#x dropped: its kind %#x isn't made in this scenario", re4Item, drop.kind);
        return false;
    }
    if (count < 1 || (!drop.rounds && count != 1))
    {
        Ps2::Log("guest weapons: RE4 item %#x dropped %d at once: one, or rounds of ammunition, only", re4Item, count);
        return false;
    }
    auto pending = std::find(g_dropped.begin(), g_dropped.end(), 0);
    uint32_t n = 1;   // (number 0 is no item: the packs' empty slot)
    while (n < g_layout->itemCount && rd8(g_layout->items + ItemSize * n) != 0)
    {
        n++;
    }
    if (n == g_layout->itemCount || pending == g_dropped.end())
    {
        Ps2::Log("guest weapons: RE4 item %#x dropped: no item record free", re4Item);
        return false;
    }
    const uint32_t item = g_layout->items + ItemSize * n;
    for (uint32_t k = 0; k < ItemSize; k += 4)
    {
        wr32(item + k, 0);
    }
    wr8(item, 1);
    wr8(item + ItemRoom, static_cast<uint8_t>(rd16(g_layout->currentRoom)));
    wr8(item + ItemNumber, static_cast<uint8_t>(n));
    wr8(item + ItemLaid, 1);
    wr16(item + ItemKind, drop.kind);
    const float place[3] = {x, y, z};
    for (uint32_t k = 0; k < 3; k++)
    {
        SetF(item + ItemPlace + 4 * k, place[k]);
        SetF(item + ItemLaidAt + 4 * k, place[k]);
    }
    wr32(item + ItemFlags, Lying);
    wr16(item + ItemRounds, static_cast<uint16_t>(count));
    wr8(item + ItemClass, static_cast<uint8_t>(cls));
    *pending = static_cast<uint8_t>(n);
    Ps2::Log("guest weapons: RE4 item %#x dropped as item %u (kind %#x, %d) at %.0f %.0f %.0f in room %d", re4Item, n, drop.kind,
             count, x, y, z, static_cast<int16_t>(rd16(g_layout->currentRoom)));
    return true;
}

namespace
{
// The dropped items' objects, made as the room's setup makes a lying item's (when it still lies in the room shown)
void ShowDropped(Ps2Cpu* c)
{
    for (uint8_t& n : g_dropped)
    {
        if (n == 0)
        {
            continue;
        }
        const uint32_t item = g_layout->items + ItemSize * n;
        if (rd8(item) != 0 && rd32(item + ItemObject) == 0 && rd16(item + ItemCarrier) == 0 &&
            rd8(item + ItemRoom) == static_cast<uint8_t>(rd16(g_layout->currentRoom)))
        {
            CallGame(c, g_layout->showItem, item);
        }
        n = 0;
    }
}
}

void Sweep(Ps2Cpu* c, Ps2Function original)
{
    const uint32_t attack = c->r[4].uw[0], shape = c->r[6].uw[0];
    const uint8_t number = rd8(attack + AttackNumber);
    size_t type = 0;
    while (type < g_layout->grenades.size() && g_layout->grenades[type].blast != number)
    {
        type++;
    }
    if (g_layout->grenadeNumber == 0 || type == g_layout->grenades.size())
    {
        original(c);
        return;
    }
    // the sweep reads its sphere (the attack's shape's first: +0 its offset, three floats; +0xC its radius, a halfword;
    // +0xE the bone it rides, -1 the attack's place) where the shape points: RE4's reach is laid there for the call and the
    // game's sphere put back
    const uint32_t sphere = rd32(shape + 4);
    std::array<uint8_t, SphereBytes> kept{};
    for (uint32_t k = 0; k < SphereBytes; k++)
    {
        kept[k] = rd8(sphere + k);
    }
    for (uint32_t k = 0; k < 12; k += 4)
    {
        wr32(sphere + k, 0);
    }
    wr16(sphere + SphereRadius, static_cast<uint16_t>(GrenadeRules[type].reach));
    wr16(sphere + SphereRadius + 2, 0xFFFF);
    original(c);
    for (uint32_t k = 0; k < SphereBytes; k++)
    {
        wr8(sphere + k, kept[k]);
    }
}

void ShotFrame(Ps2Cpu* c, Ps2Function original)
{
    uint32_t shot = c->r[4].uw[0];
    if (g_layout != nullptr && g_layout->grenadeNumber != 0 && rd8(shot + ShotNumber) == g_layout->grenadeNumber)
    {
        GrenadeShotFrame(c, original, shot);
        return;
    }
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
        PlaceObject(c, shot, g_layout->dartKind, place, heading, pitch);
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
        DropObject(c, shot);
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

uint32_t IconsAfterMessages(uint32_t messages)
{
    if (rd32(messages + FirstTable) != SecondMagic)
    {
        return 0;
    }
    return (messages + FirstTable + SecondHead + FirstTable + 63) & ~63u;
}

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
