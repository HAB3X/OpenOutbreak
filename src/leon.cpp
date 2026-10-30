#include "leon.h"

#include "ps2/iop.h"
#include "ps2/runtime.h"

#include <cstring>

namespace Leon
{
namespace
{
// The select (the demo overlay's state, its address in this word; its byte 4 which screen: 8 scenarios, 9 the character
// select, 10 the partners')
constexpr uint32_t SelectStatePointer = 0x3065FC;
constexpr uint8_t ScenarioSelect = 8, CharacterSelect = 9;
// The select's list of unlocked special characters: their count and the entries (the select's state +30068, +30072, u32s)
constexpr uint32_t ListCount = 30068, ListEntries = 30072;
// The collection's unlocked bits (128): the select's list is built from them, a bit an entry
constexpr uint32_t UnlockMask = 0x301D60 + 12;
constexpr uint32_t Entry = 127;
// The control block's (a0's) choice: +12 the carousel's figure (8 the special characters), +13 the special list's entry
constexpr uint32_t Figure = 12, SpecialChoice = 13;
constexpr uint8_t SpecialFigure = 8;
// The setup block the select fills (game_005ba5a0 copies it into the characters' records): the player's character type,
// costume, and NPC number + 1 (0: none)
constexpr uint32_t SetupType = 0x2F88B8, SetupCostume = 0x2F88BC, SetupNpc = 0x2F88C0;
constexpr uint8_t LeonType = 0, LeonCostume = 1;
// His name where the game reads its strings: the extra main memory's last page, past the models' heap (src/guest_weapons.h)
constexpr uint32_t NameAt = 0x03FFFF00;
const char Name[] = "LEON";

uint32_t SelectState()
{
    uint32_t state = rd32(SelectStatePointer);
    return state >= 0x100000 && state < 0x2000000 ? state : 0;
}

uint32_t MaskWord() { return UnlockMask + (Entry >> 5) * 4; }
uint32_t MaskBit() { return 1u << (Entry & 31); }

bool g_bitSet = false;

void KeepBit(bool wanted)
{
    if (wanted && !g_bitSet)
    {
        wr32(MaskWord(), rd32(MaskWord()) | MaskBit());
        g_bitSet = true;
    }
    else if (!wanted && g_bitSet)
    {
        wr32(MaskWord(), rd32(MaskWord()) & ~MaskBit());
        g_bitSet = false;
    }
}
}  // namespace

void SelectStep(Ps2Cpu* c, Ps2Function original)
{
    const uint32_t control = c->r[4].uw[0];
    const uint32_t state = SelectState();
    const uint8_t screen = state ? rd8(state + 4) : 0;
    // his bit only while the scenario and character selects are up: the character select's list holds him; the partners'
    // select (and every save) never sees it
    KeepBit(screen == ScenarioSelect || screen == CharacterSelect);
    const uint8_t typeBefore = rd8(SetupType);
    const uint16_t npcBefore = rd16(SetupNpc);
    original(c);
    if (!state || screen != CharacterSelect || rd8(control + Figure) != SpecialFigure)
        return;
    const uint8_t choice = rd8(control + SpecialChoice);
    if (choice >= rd32(state + ListCount) || rd32(state + ListEntries + 4 * choice) != Entry)
        return;
    // chosen: the confirm wrote his list entry's row (beyond the table: not a character) into the setup block
    if (rd8(SetupType) != typeBefore || rd16(SetupNpc) != npcBefore)
    {
        wr8(SetupType, LeonType);
        wr8(SetupCostume, LeonCostume);
        wr16(SetupNpc, 0);
        Ps2::Log("leon: chosen (character type %u, costume %u)", LeonType, LeonCostume);
    }
}

void NpcName(Ps2Cpu* c, Ps2Function original)
{
    if (c->r[4].uw[0] != Entry || NameAt + sizeof Name > 0x02000000u + ps2_extra_ram())
    {
        original(c);
        return;
    }
    std::memcpy(ps2_mem + NameAt, Name, sizeof Name);
    c->r[2].ud[0] = NameAt;
}
}  // namespace Leon
