// File 1's places for the RE4 weapons (guest_weapons.h): its Layout and its own weapons' table
#include "guest_weapons.h"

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
                      .healing = Re4Healing,
                      .ammunition = Re4Ammunition,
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
                      .playerMelee = File1PlayerMelee,
                      .rulesByKind = false,
                      .baseDamage = 0x700090,
                      .percentTables = 0x707390,
                      .enemyKinds = 70};
}
