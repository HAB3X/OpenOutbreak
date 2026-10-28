// File 2's places for the RE4 weapons (guest_weapons.h). Each found by matching File 1's code (docs/mods.md, "RE4 weapons and
// items: File 2"): a function by its masked body or by the calls of a matched one, a data address or field by the aligned
// instruction that forms it in both
#include "guest_weapons.h"

namespace GuestWeapons
{
extern "C" void game_005abda0(Ps2Cpu* c);
extern "C" void game_005517e0(Ps2Cpu* c);
extern "C" void game_0068dd90(Ps2Cpu* c);
extern "C" void f_001b9dc0(Ps2Cpu* c);
extern "C" void game_00564fa0(Ps2Cpu* c);
extern "C" void game_00564b20(Ps2Cpu* c);
extern "C" void game_00556df0(Ps2Cpu* c);
extern "C" void game_005860c0(Ps2Cpu* c);
extern "C" void game_005653e0(Ps2Cpu* c);

// An RE4 weapon keeps the weapon number of the Outbreak weapon it's made like (rulesByKind): its mine and grenade shots carry
// the explosive round's 0x16, as the Layout's mine and grenade numbers say; the blasts keep File 1's attack numbers, free in
// File 2 too. File 2's own weapons as RE4 kinds (for RE4 enemies' reactions) aren't listed yet
const Layout File2 = {.playMode = 0x3137D2,
                      .frame = 0x24ACA0,
                      .characters = 0x47BD30,
                      .characterSize = 0x1100,
                      .characterCount = 4,
                      .items = 0x397B40,
                      .classes = 0x75D100,
                      .combinations = 0x75DD60,
                      .packSlotOf = game_00556df0,
                      .field = {.inHand = 0xC8C, .pack = 0xC94, .number = 0xCB8, .motion = 0x54B, .pressed = 0xF88, .held = 0xF90},
                      .attackButton = 0x20,
                      .reloadMotion = 0x1C,
                      .icons = 0x767110,
                      .iconCount = 129,
                      .iconFileAt = 0x76A6EC,
                      .messagesAfterIcons = true,
                      .mineNumber = 0x16,
                      .mineBlast = 0x6C,
                      .makeAttack = game_005abda0,
                      .newShot = game_005517e0,
                      .blastEffect = game_0068dd90,
                      .shotSound = f_001b9dc0,
                      .dartKind = 0x108,
                      .makeObject = game_00564fa0,
                      .freeObject = game_00564b20,
                      .idle = 0x6B5390,
                      .messagesFromGp = -0x5EC0,
                      .categories = 0x73F2F0,
                      .entryRanges = 0x73F318,
                      .grenadeNumber = 0x16,
                      .grenades = {{{0x21, 0x6D, 0x01}, {0x22, 0x6E, 0x02}, {0x23, 0x6F, 0x0E}}},
                      .dropItem = game_005860c0,
                      .itemCount = 256,
                      .currentRoom = 0x3137BC,
                      .showItem = game_005653e0,
                      .healing = Re4Healing,
                      .ammunition = Re4Ammunition,
                      .healAmounts = 0x7183E8,
                      .hitPoints = 0x540,
                      .hitPointsMax = 0x542,
                      .loadRoomAt = 0x3137F8,
                      .loadRoomSize = 0x5C0000,
                      .loadBufferAt = 0x3137FC,
                      .textureScratch = 0x180000,
                      .modelsHeapSizeAt = 0x29036C,
                      .modelsHeapTaken = 0x19F1A4,
                      .enemies = 0x403DB0,
                      .enemySize = 0xDB0,
                      .enemyCount = 50,
                      .outbreakWeapons = {},
                      .playerMelee = {},
                      .rulesByKind = true,
                      .baseDamage = 0x740E90,
                      .percentTables = 0x74BF30,
                      .enemyKinds = 72};
}
