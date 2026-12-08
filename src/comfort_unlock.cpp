// Everything unlocked (item 41): every scenario, the infinity and lone wolf modes, every costume of the eight characters and the whole
// collection (everything for sale and everything owned). The bits are those the game's own unlocks and purchases set in its save
// block (the decompilation's SaveView and the collection's bit tables); while the option is on they are held set, and the game's
// own save then keeps them. Not the extra characters of the select (parked).
#include "comfort.h"
#include "comfort_features.h"

#include "mod_settings.h"

namespace Comfort
{
namespace
{
int g_row = -1;
const char* const OffOn[] = {"Off", "On", nullptr};

// Offsets from the save block's start
constexpr uint32_t SaveCostumes = 0x04, SaveModes = 0x1C, SaveScenarios = 0x4078, SaveAvailable = 0x4094, SaveOwned = 0x40F4;
// A purchase of the first twelve items also sets their bits in the two arrays after the owned bits
constexpr uint32_t OwnedExtra = 0x20, OwnedExtra2 = 0x40, OwnedExtraBits = 0x00000FFF;
constexpr uint32_t ScenarioBits = 0x1F;           // the five scenarios
constexpr uint32_t ModeBits = 0x05000000;         // the modes' flags' last byte: lone wolf (0x01) and infinity (0x04)
constexpr uint32_t CostumeWords[2] = {0x01010101, 0x03030301}; // a byte a character: bit 0 Type B, bit 1 Type C where the game has it
constexpr uint32_t CollectionBits[6] = {0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFBFE1FFF, 0x00079FFF};

void OrWord(uint32_t at, uint32_t bits)
{
    if ((rd32(at) & bits) != bits)
    {
        wr32(at, rd32(at) | bits);
    }
}
}

void UnlockAddSettings()
{
    if (Game().save == 0)
    {
        return; // this game's save block is not mapped yet
    }
    g_row = ModSettings::Add({"Comfort", "Unlocks", "Unlock everything",
                              "Every scenario and mode, every costume and the whole collection are open. They stay open in the game's save", OffOn, 0});
}

void UnlockFrame()
{
    const uint32_t save = Game().save;
    if (g_row < 0 || save == 0 || ModSettings::Choice(g_row) == 0 || (rd32(save + SaveScenarios) & 1) == 0)
    {
        return; // off, or the save is not made or loaded yet (the game sets the first scenario's bit then)
    }
    OrWord(save + SaveScenarios, ScenarioBits);
    OrWord(save + SaveModes, ModeBits);
    OrWord(save + SaveCostumes, CostumeWords[0]);
    OrWord(save + SaveCostumes + 4, CostumeWords[1]);
    for (uint32_t i = 0; i < 6; i++)
    {
        OrWord(save + SaveAvailable + 4 * i, CollectionBits[i]);
        OrWord(save + SaveOwned + 4 * i, CollectionBits[i]);
    }
    OrWord(save + SaveOwned + OwnedExtra, OwnedExtraBits);
    OrWord(save + SaveOwned + OwnedExtra2, OwnedExtraBits);
}
}
