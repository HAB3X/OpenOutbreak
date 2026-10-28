// Resident Evil 4's weapons in Outbreak: the rules of RE4's that Outbreak's weapon data can't hold (the data itself, the
// model, magazine and damage, is tools/guest/re4_weapons_outbreak.py's patch; docs/research/re4-weapons.md has both).
//
// An RE4 weapon is known by the Outbreak weapon number the patch gives it (the in-hand weapon number, +0xCA8, and its
// class's +0xE). For those only:
// - the fire gate: the attack is let through to the character's control step only RE4's shot frames after the last one
//   let through (Outbreak's own cycle is shorter: the HANDGUN's motion fires every 15-16 frames), and held only for an
//   automatic weapon (an Outbreak automatic made an RE4 rifle fire while held);
// - the reload: the first round loaded loads the whole magazine (RE4 loads a magazine; Outbreak a round each 10 frames
//   while the reload is held), and no shot is let through until RE4's reload frames after the reload began.
// - a head hit: RE4's head rate and critical chance in place of the body's damage (zombies only so far).
// Single play only: in network play the game's own functions run unchanged.
#pragma once

#include "ps2/recomp.h"

#include <array>
#include <cstdint>
#include <span>

namespace GuestWeapons
{
// An Outbreak weapon number and the RE4 weapon it hits as (RE4's WEP_INFO number, -1 none)
struct OutbreakWeapon
{
    uint16_t number;
    int8_t re4;
};

struct Layout
{
    uint32_t playMode;       // u8: 0 single play
    uint32_t frame;          // u32: the game's frame counter
    uint32_t characters;     // the characters' records
    uint32_t characterSize;
    uint32_t characterCount;
    uint32_t items;          // the item records, 0x3C bytes (+0x24 the rounds, +0x2B the class)
    uint32_t classes;        // the item classes, 0x18 bytes (+4 its first combination, +6 how many, +8 the magazine, +0xE
                             // the weapon number)
    uint32_t combinations;   // the combinations, s16 triples (the other kind, the result, the action: 1 load) (0x7177A0)
    Ps2Function packSlotOf;  // a character's pack slot holding a kind (0x555F80: a0 the character, a1 0 for rounds, a2 the
                             // kind; 0xFF none)
    struct
    {
        uint32_t inHand;     // u8: the item in hand (0 none)
        uint32_t pack;       // u8 x 4: the items in the pack's slots (0 none)
        uint32_t number;     // u16: the weapon number in hand
        uint32_t motion;     // u8: what the character is doing
        uint32_t pressed;    // u32: this frame's newly pressed buttons
        uint32_t held;       // u32: the buttons held
    } field;
    uint32_t attackButton;   // the attack's bit in `pressed`
    uint8_t reloadMotion;    // the motion byte while reloading
    uint32_t icons;          // the item icons' table (+0xC the count, +0x10 an icon's bytes, +0x18 the first icon)
    // The icon file's own icons; where its setup takes the file (0: its a1; else a word holding it); and whether the item
    // messages follow the icons in memory (File 2's pit_comn.dat: the icons entry, then the messages entry, the second
    // message table after them and the more icons after that, from the next 64 byte boundary, read where they are)
    uint32_t iconCount;
    uint32_t iconFileAt;
    bool messagesAfterIcons;
    // The Mine Thrower: its shot's weapon number (a copy of the rocket launcher's data) and its blast's attack number (a copy
    // of the rocket's explosion, 0x6B, with RE4's damage); the game's routines the mine calls
    uint16_t mineNumber;
    uint16_t mineBlast;
    Ps2Function makeAttack;  // an attack (0x5A9960: a0 its owner, a1 its number, a2 0)
    Ps2Function newShot;     // a shot from the pool (0x551E30: a0 1; cleared, linked)
    Ps2Function blastEffect; // the rocket's explosion effect (0x680260: a0 the place)
    Ps2Function shotSound;   // a shot's hit (0x1B8C60: a0 the shot, a1 its sound)
    // The dart drawn: an object as a floor item's (0x560E80 makes one: a0 the item kind, its model the OBJS object of that
    // id; 0x5609F0 gives it back), of the Mine-Darts kind (its model RE4's dart), moved by our code: +0x14 its update (set to
    // an empty routine), +0x1C0 its turn (a 4 x 4 matrix's), +0x200 its place
    uint16_t dartKind;
    Ps2Function makeObject;
    Ps2Function freeObject;
    uint32_t idle;           // an empty routine's address (0x6A59F0: jr ra)
    int32_t messagesFromGp;  // the item messages' pointer, from gp (-0x5CB0)
    uint32_t categories;     // the item kinds' categories, (first kind, count) u16 pairs, 9 (0x6FE4E0)
    uint32_t entryRanges;    // each category's first message entry, bytes, 10 (0x6FE508)
    // The files' load buffer: the start of the room the game takes for loading (u32 at 0x3065D8, 0x5C0000 bytes from it)
    // and the buffer a model file is read into (u32 at 0x3065DC, 0x240000 into that room); a file's textures are unpacked
    // one at a time 0x180000 into the buffer
    // RE4's grenades: their shots' weapon number (one for the three: a copy of the explosive round launcher's), each kind
    // and its blast's attack number (hand, incendiary, flash)
    uint16_t grenadeNumber;
    struct Grenade
    {
        uint16_t kind;
        uint8_t blast;
        uint8_t item;        // RE4's item id
    };
    std::array<Grenade, 3> grenades;
    Ps2Function dropItem;    // an item given up (0x5815C0: a0 the item's number; out of its carrier's hands and pack)
    // Floor items made at run time: the item records' count (256, the room setup's 0x561570 walks them all), the room shown
    // (s16, 0x3065AC) and the routine that makes a lying item's object (0x561270: a0 the item's record; as the room's
    // setup does for each item lying in it)
    uint32_t itemCount;
    uint32_t currentRoom;
    Ps2Function showItem;
    // RE4's healing items: each kind, RE4's life it gives back (of its 1200 a life starts with) and whether it raises the
    // maximum (a yellow herb's mix); the game's heal amounts by item kind (s16, 0x6D62B8: its kinds up to 0x13E) and a
    // character's hit points and maximum (u16 +0x544, +0x546)
    struct Healing
    {
        uint16_t kind;
        int16_t life;
        bool raises;
        uint8_t item;        // RE4's item id
    };
    std::array<Healing, 13> healing;
    // RE4's ammunition: each box's kind and RE4's item id
    struct Ammunition
    {
        uint16_t kind;
        uint8_t item;
    };
    std::array<Ammunition, 8> ammunition;
    uint32_t healAmounts;
    uint32_t hitPoints;
    uint32_t hitPointsMax;
    uint32_t loadRoomAt;
    uint32_t loadRoomSize;
    uint32_t loadBufferAt;
    uint32_t textureScratch;
    // The models' heap (header 0x292290): start-up (0x19EA50) stores its size (u32 at 0x2821AC, 0xE00000), takes that much
    // from the top of the 22 MB heap (0x18D6B0: a0 the size; v0 the block, returning to 0x19EAC4) and builds the heap there
    // from the stored size (0x1A02C0)
    uint32_t modelsHeapSizeAt;
    uint32_t modelsHeapTaken;
    // The enemies' records: the table, a record's size and the count (+0 alive, +0x38 the place, +0x92 the facing; the hit
    // points at hitPoints, as a character's)
    uint32_t enemies;
    uint32_t enemySize;
    uint32_t enemyCount;
    // Outbreak's own weapons as the nearest RE4 kind, by the weapon number a character holds (the class's +0xE for the
    // player, its +0xF for a partner), and the player's numbers that are also partners' numbers of other weapons
    std::span<const OutbreakWeapon> outbreakWeapons;
    std::span<const OutbreakWeapon> playerMelee;
    // File 2: an RE4 weapon keeps the weapon number of the Outbreak weapon it's made like (File 2's weapon tables have no
    // room for numbers of its own), so its rules are found by its item kind, its mine and grenade shots by the kind their
    // thrower held when they were made, and what File 1's builder writes in an RE4 weapon's own rows (its base damage, its
    // percentages and no critical hits) is laid for each hit by DamageCalc and CriticalRoll. The game's base damage (s16 by
    // weapon number) and each enemy kind's percentages (a pointer per kind, enemyKinds of them, to rows of 12 bytes by weapon
    // number: s16 percent, s16 flag at three distances)
    bool rulesByKind;
    uint32_t baseDamage;
    uint32_t percentTables;
    uint32_t enemyKinds;
};

// RE4's healing items and ammunition as both games' patches make them (tools/guest/re4_weapons_outbreak.py's HEALING and
// AMMO: the same kinds in File 1 and File 2): each healing kind, RE4's life it gives back and whether it raises the maximum,
// RE4's item id; each ammunition kind and its RE4 item id
inline constexpr std::array<Layout::Healing, 13> Re4Healing = {{
    {0x13F, 600, false, 0x06},     // Green Herb (item.cpp's use)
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
    {0x14B, 2400, false, 0x0A},    // Gold Chicken Egg
}};
inline constexpr std::array<Layout::Ammunition, 8> Re4Ammunition = {{
    {0x108, 0x46},     // Mine-Darts
    {0x109, 0x04},     // Handgun Ammo
    {0x10A, 0x18},     // Shotgun Shells
    {0x10B, 0x07},     // Rifle Ammo
    {0x10C, 0x20},     // TMP Ammo
    {0x10D, 0x00},     // Magnum Ammo
    {0x10E, 0x1A},     // Handcannon Ammo
    {0x10F, 0x6A},     // Chicago Typewriter Ammo
}};

extern const Layout File1;
extern const Layout File2;

void Use(const Layout& layout);

// The characters' update (once a frame): each character's reload start is noted
void CharactersUpdate(Ps2Cpu* c, Ps2Function original);
// A character's control step (a0), right after its pad is copied in: the attack held back while an RE4 weapon's gate is
// shut, and held only for an automatic one
void ControlStep(Ps2Cpu* c, Ps2Function original);
// An enemy's damage taken off (a0 the enemy, a1 the attacker): a head hit by an RE4 weapon gets RE4's head rules
void EnemyDamage(Ps2Cpu* c, Ps2Function original);
// Rounds loaded from an ammunition item (a1) into a weapon (a0), a2 at most: an RE4 weapon takes as many as it has room for
void LoadRounds(Ps2Cpu* c, Ps2Function original);
// A magazine (a1) swapped into a weapon (a0) (0x5833D0, the combination's result 12: the weapon takes the magazine's rounds
// and the magazine its): an RE4 weapon has no magazines and Outbreak's hold as many as Outbreak's gun, so it takes from the
// magazine as many as it has room for (the semi-auto Rifle's 10 from the 30 its Outbreak rifle's magazine holds)
void MagazineSwap(Ps2Cpu* c, Ps2Function original);

// The pack slot a reload takes from (0x556070: a0 the character, a1 the weapon's item, a2 the action, 1 rounds or 0xC a
// magazine; 0xFF none): the game looks only for the kind of the weapon's first combination with that action, so a weapon
// with several kinds of rounds (Outbreak's and RE4's) is reloaded from the next kinds in turn when the first isn't carried
void ReloadSlot(Ps2Cpu* c, Ps2Function original);

// A model file's room (OBJSnn.NBD with RE4's weapons and ammunition outgrows it): the game reads a file into its load
// buffer (0x1A96E0: a0 the name, a1 where; v0 the bytes read), then unpacks each of its textures 0x180000 into that buffer
// (0x1AE810: a0 the packed picture, a1 where) and takes it from there (0x1D0250: a0 the picture), its models read in the
// file after. A file longer than 0x180000 has its end unpacked over: the textures go past the file's end instead, within the
// load room (3.5 MB from the buffer)
void FileRead(Ps2Cpu* c, Ps2Function original);
void TextureUnpack(Ps2Cpu* c, Ps2Function original);
void TextureTake(Ps2Cpu* c, Ps2Function original);

// An item used on a character (0x581CE0: a0 the item, a1 the character; its class's +0xA what it does, 1 heal by the
// game's amount for its kind): an RE4 healing item gives RE4's life back, in the character's own life: RE4's amount over
// the 1200 RE4's life starts at, times the character's maximum as the scenario began; a yellow herb's mix raises the maximum
// first by RE4's step (60 of 1200: a twentieth, 20 times at most). The game's amounts end at its last kind, so the amount is
// laid where the game reads it for the call and put back
void Heal(Ps2Cpu* c, Ps2Function original);

// A hit's damage (0x578300: a0 the enemy, a1 the attacker, a2 the attack record, a3 the reaction byte's address; f12 a
// multiplier; v0 the damage), where the Layout's rulesByKind is set: an RE4 weapon's hit computed with its own base damage
// and percentages, laid in the game's tables for the call and put back
void DamageCalc(Ps2Cpu* c, Ps2Function original);
// A hit's critical roll (File 2's 0x63C390: a0 the attacker; f0 the damage's multiplier), where rulesByKind is set: none for
// an RE4 weapon (File 1's builder sets its weapons' critical chance to 0)
void CriticalRoll(Ps2Cpu* c, Ps2Function original);

// A character's weapon fired (0x5521B0: a0 the character; it makes the shot): the player's noted
void Fire(Ps2Cpu* c, Ps2Function original);
// Whether the player fired this frame (RE4's STA_PL_FIRE: what startles RE4's crows): a shot of his, or his grenade or mine
// going off, on this frame or the one before (so a caller early or late in the frame sees it whatever its place in the frame);
// false in the original game
bool PlayerFiredThisFrame();

// What RE4's RandomItemCk (em_sub.cpp) asks of the player's items, by RE4's item ids (item.cpp's), for the player (slot 0):
// his pack and the item in his hand; 0 in the original game and in network play.
// Re4ItemNum: cItemMgr::num's: the rounds of an ammunition or grenade item, the count of the others (a weapon, a herb)
int Re4ItemNum(int re4Item);
// Re4BulletNumTotal: GetBulletPoint's bulletNumTotal: Re4ItemNum of the ammunition plus the rounds loaded in each RE4 weapon
// carried whose rounds it is (Outbreak's own rounds, which load RE4's guns too, aren't RE4's ammunition and don't count)
int Re4BulletNumTotal(int re4Ammo);
// Re4PlayerLife: the player's life on RE4's scale (pl_life: 1200 a life starts with): his hit points over the maximum he began
// the scenario with (Heal's), times 1200
int Re4PlayerLife();

// An RE4 item dropped (RandomItemCk's drops, em_sub.cpp) where the game's places put it (x, y, z: Outbreak's world, as a
// character's +0x38), by RE4's item id: a First Aid Spray (5), Green Herb (6), Red Herb (0x19), egg (8, 9, 0xA: em24's), grenade (1,
// 2, 0xE) or any RE4 ammunition, as a floor item of its RE4 kind in the room shown, picked up as a scenario's item is; `count` the rounds of ammunition (the
// others 1). An item record that wasn't in use is made the item (lying, as a scenario lays its items: room, place, kind,
// class, rounds), its object made at the characters' next update as the room's setup makes it. False, with a log line, for
// what can't be dropped: RE4's money (0x78, no kind yet), an item with no RE4 kind, a kind the scenario's
// patch didn't make (made() builds a scenario's drop kinds only when it has RE4 enemies), no free item record; and in the
// original game and network play
bool DropItem(int re4Item, int count, float x, float y, float z);

// A block taken from a heap's top (0x18D6B0: a0 the size; v0 the block): the models' heap, which every scenario's models are
// built into, is made ModelsHeapSize in the runtime's extra main memory (Ps2GameInfo::extraRamMb, at 0x02000000) instead of
// the 14 MB block of the 22 MB heap, which is still taken and left unused (the heap laid out as the game lays it; the block's
// top holds File 2's transplanted code): RE4's items in every scenario left the bar 86 KB of its 14 MB and hung its first
// cutscene. Every other block, and the game without the extra memory, as the game takes it
void HeapTop(Ps2Cpu* c, Ps2Function original);
// The models' heap's size in the extra memory: twice the game's 14 MB, leaving 4 MB of the 32 for what else may go there
constexpr uint32_t ModelsHeapSize = 0x1C00000;

// An attack's sweep over a target (0x5AA9B0, from the attacks' step 0x5A9DB0 for a shape of spheres: a0 the attack, a2 its
// shape): a grenade's blast reaches as far as RE4's (6 m the hand grenade's, 2.5 m the incendiary's fire, 15 m the flash);
// every other attack's sweep is the game's
void Sweep(Ps2Cpu* c, Ps2Function original);

// A shot's frame (the shots' dispatcher 0x552940, a0 the shot): the Mine Thrower's dart runs RE4's mine (game/emmine.cpp):
// it flies, sticks where it hits (the room, or an enemy it then rides on), beeps ever faster and goes off 150 frames later,
// at once if the enemy it rides on dies, or 210 frames into a flight that hits nothing, with the rocket's explosion made
// RE4's blast (2500, its radius by firepower level)
void ShotFrame(Ps2Cpu* c, Ps2Function original);

// The item messages' second table (tools/guest/re4_weapons_kinds.py: itmsg.dat's game table, a head "RE4M" with its range
// bytes, a second table of the same form): the game's three readers of the messages (the pick-up message 0x6ACBC0 and
// 0x6ACE70, a0 the item kind; the status screen's 0x6ADE30, a0 the item, its kind at +6) run with the second table in place
// of the first (its pointer, gp-0x5CB0, and the range bytes at 0x6FE508) for a kind the second has
void MessageByKind(Ps2Cpu* c, Ps2Function original);
void MessageByItem(Ps2Cpu* c, Ps2Function original);

// RE4's weapon number (its dmWep, the index of em10.cpp's Em10DmSetWep_tbl) of the hit `attacker` (a character's record)
// makes with what it holds: an RE4 weapon's own; an Outbreak weapon's the nearest RE4 kind's; 0 bare-handed (a tackle, a
// partner's shove); -1 when it can't be told (not a character, a weapon RE4 has nothing like). A Mine Thrower's blast (a hit
// doing damage by a mine's owner the frame of its blast or the next; `enemy` the enemy hit, when known, for its damage) is the
// mine's 0x2D; its dart's own hit the Mine Thrower's 0xE
int Re4WeaponOf(uint32_t attacker, uint32_t enemy = 0);

// The item icons beyond the game's 117 (whose count is an immediate in its code): itemicon.img may carry more after its
// palettes, behind a 0x40 byte head ("RE4I", their count). IconSetup (the icon file's setup, a1 the file loaded) notes them
// and returns the end past them, so the file loaded next (file.img) goes after; IconAddress (a0 a table, a1 an icon) gives
// an icon past the game's from there
void IconSetup(Ps2Cpu* c, Ps2Function original);
void IconAddress(Ps2Cpu* c, Ps2Function original);
}
