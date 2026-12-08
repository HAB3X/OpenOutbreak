// The number of item slots each character carries (the Difficulty tab's "Inventory" group): yours and each partner's, from 2 to 8;
// the game's own (4, and Yoko's 8) is the default and leaves the game's own code untouched. Single play only: online every
// character keeps the game's own (the host's rule for everyone comes later).
//
// How the game keeps items (docs/research/inventory-size.md): a character's record has four slots (File 1 +0xC84), then its
// own item, then the items inside that (+0xC88; Yoko's backpack holds four there, Cindy's herb case three pouches). The status
// screen has a count of cells for each player (8 for Yoko, 4 for the rest) and draws and moves the cursor over that many, the
// cells past the fourth being Yoko's four. More slots than four are those four extra cells, for any character but Cindy;
// fewer are the carrying room cut short (items already carried stay, and their cells stay on the screen).
#pragma once

#include "partner_ai.h"

#include "ps2/recomp.h"
#include "ps2/runtime.h"

#include <cstdint>

// An override of the game's `original` (as recompiled) that runs Inventory::`function` for the game's `layout`
#define INVENTORY_OVERRIDE(name, function, layout, original)                                                                 \
    extern "C" void original(Ps2Cpu* c);                                                                                    \
    extern "C" void name(Ps2Cpu* c) { Inventory::function(c, layout, original); }

namespace Inventory
{
// Where one game keeps what the slots are made of (the characters' records, their items and the item classes are the partners'
// AI's: src/partner_ai.h)
struct Layout
{
    const PartnerAi::Layout* world;
    uint32_t kind;     // u8 field of a character's record: who it is (0 Kevin ... 6 Yoko, 7 Cindy)
    uint32_t screen;   // the word holding the pointer to the status screen's records (its +5 the player shown, +0x3109 + player the cell count)
    uint32_t snapshot; // u8 per player: 1 when the screen shows a stored copy of the player's items (not their record)
    uint32_t tidy;     // the game's Char_TidyItems (a0 the record)
};
extern const Layout File1;
extern const Layout File2;

// The rows, added once before the game starts (after the partners' AI rows)
void AddSettings();

// The game's item room of a character (a0 the record: the free slot units, two for a big item), its adding of an item to
// the four slots and to the extra ones (a0 the record, a1 the item), and the room in the extra ones for an item (a0 the record,
// a1 the item): with a size chosen for the character, ours; else the game's own
void Room(Ps2Cpu* c, const Layout& layout, Ps2Function original);
void AddItem(Ps2Cpu* c, const Layout& layout, Ps2Function original);
void AddExtraItem(Ps2Cpu* c, const Layout& layout, Ps2Function original);
void ExtraRoom(Ps2Cpu* c, const Layout& layout, Ps2Function original);

// The status screen's building of a player's cells (a0 the screen's records, a1 the player, a2 1 to clear them first), then the
// rest of its code run with the characters that have more than four slots taken for Yoko (the game's own path for her extra cells):
// its layout of the panels (all four players), its refilling of the cells and drawing of a player's panel (a0 the player), and its
// handlers of input (the player shown). After the build, the cell count is set to fit the slots
void StatusBuild(Ps2Cpu* c, const Layout& layout, Ps2Function original);
void StatusPlayerArgument(Ps2Cpu* c, const Layout& layout, Ps2Function original);
void StatusShownPlayer(Ps2Cpu* c, const Layout& layout, Ps2Function original);
void StatusAllPlayers(Ps2Cpu* c, const Layout& layout, Ps2Function original);

// The room a character has for another item now (the game's own count of free units: two for a big item), for the partners' AI
// to know how much room the player and they have; `world` is the game's layout, `record` the character's
int RoomOf(const PartnerAi::Layout& world, uint32_t record);
}
