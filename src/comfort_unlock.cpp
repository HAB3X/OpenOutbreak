// Everything unlocked (item 41): every scenario, the infinity and lone wolf modes, every costume of the eight characters and the whole
// collection (everything for sale and everything owned). The bits are those the game's own unlocks and purchases set in its save
// block (the decompilation's gSystemSave and the collection's bit tables). Not the extra characters of the select (parked).
//
// The unlocks are for the play session only and never reach the player's save: the save block's own words are noted before the
// bits are set, and put back
//  - into the save image the game builds to write to the card (the decompilation's reset_save_image, which copies the save block
//    into the image), so what is written is the player's real progress;
//  - into the game's memory when the row is switched off, a Classic (PS2) scenario plays (the row then reads Off), or the game
//    leaves single play (so the record the game sends to a lobby in network play is the player's own).
// While the row is on, nothing new can be earned (everything already reads as unlocked), so what goes back is the progress from
// before it was switched on.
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

// Each word of the save block the option sets bits in, and the bits
struct Held
{
    uint32_t at;
    uint32_t bits;
};
const Held Words[] = {{SaveScenarios, ScenarioBits},
                      {SaveModes, ModeBits},
                      {SaveCostumes, CostumeWords[0]},
                      {SaveCostumes + 4, CostumeWords[1]},
                      {SaveAvailable, CollectionBits[0]},
                      {SaveAvailable + 4, CollectionBits[1]},
                      {SaveAvailable + 8, CollectionBits[2]},
                      {SaveAvailable + 12, CollectionBits[3]},
                      {SaveAvailable + 16, CollectionBits[4]},
                      {SaveAvailable + 20, CollectionBits[5]},
                      {SaveOwned, CollectionBits[0]},
                      {SaveOwned + 4, CollectionBits[1]},
                      {SaveOwned + 8, CollectionBits[2]},
                      {SaveOwned + 12, CollectionBits[3]},
                      {SaveOwned + 16, CollectionBits[4]},
                      {SaveOwned + 20, CollectionBits[5]},
                      {SaveOwned + OwnedExtra, OwnedExtraBits},
                      {SaveOwned + OwnedExtra2, OwnedExtraBits}};
constexpr size_t WordCount = sizeof(Words) / sizeof(Words[0]);

bool g_held = false;          // the bits are being held set, and g_real has the player's own
uint32_t g_real[WordCount];   // the words as the player's save has them

// The player's own bits put back in a copy of the save block at `block` (the game's memory, or a save image being built)
void PutBack(uint32_t block)
{
    for (size_t i = 0; i < WordCount; i++)
    {
        const uint32_t at = block + Words[i].at;
        wr32(at, (rd32(at) & ~Words[i].bits) | (g_real[i] & Words[i].bits));
    }
}
}

void UnlockAddSettings()
{
    if (Game().save == 0)
    {
        return; // this game's save block is not mapped yet
    }
    g_row = ModSettings::Add({"Comfort", "Saving time", "Unlock everything",
                              "For this session, single play; your save keeps its own", OffOn, 0});
}

void UnlockFrame()
{
    const uint32_t save = Game().save;
    if (g_row < 0 || save == 0)
    {
        return;
    }
    // Wanted: the row is on (Off in a Classic scenario), in single play, and the save is made or loaded (the game sets the first
    // scenario's bit then)
    const bool want = ModSettings::Choice(g_row) != 0 && SinglePlay() && (rd32(save + SaveScenarios) & 1) != 0;
    if (!want)
    {
        if (g_held)
        {
            PutBack(save);
            g_held = false;
        }
        return;
    }
    if (!g_held)
    {
        for (size_t i = 0; i < WordCount; i++)
        {
            g_real[i] = rd32(save + Words[i].at);
        }
        g_held = true;
    }
    for (const Held& word : Words)
    {
        if ((rd32(save + word.at) & word.bits) != word.bits)
        {
            wr32(save + word.at, rd32(save + word.at) | word.bits);
        }
    }
}

// The save image's copy of the save block (a0: where the game is about to copy it): the player's own bits, not the held ones
void UnlockSaveImage(Ps2Cpu* c, Ps2Function original)
{
    const uint32_t image = c->r[4].uw[0];
    original(c);
    if (g_held)
    {
        PutBack(image);
    }
}

// A save loaded into the save block: its words are the player's own again, noted afresh at the next frame
void UnlockSaveLoaded(Ps2Cpu* c, Ps2Function original)
{
    original(c);
    g_held = false;
}
}
