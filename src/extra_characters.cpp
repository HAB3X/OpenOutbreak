// The extra characters on the character select (extra_characters.h)
#include "extra_characters.h"

#include "mod_settings.h"

#include "ps2/recomp.h"

#include <cstdint>
#include <cstring>

namespace ExtraCharacters
{
namespace
{
// File 1's save block keeps the mask from byte 0xC of 0x301D60 (four words), the single play mode byte is at 0x3065C2; its table names 90 NPCs
constexpr uint32_t Mask = 0x301D6C, PlayMode = 0x3065C2;
constexpr int Entries = 90;

int g_row = -1;
const char* const Choices[] = {"Original", "All 90", nullptr};
}

void AddSettings(const char* game)
{
    // File 2's offline select has no place for them (its tick does not read the mask; only its online list does)
    // Parked at the owner's word (2026-12-08): offered in test runs only
    if (!ModSettings::ParkedOffered() || std::strcmp(game, "file1") != 0)
    {
        return;
    }
    g_row = ModSettings::Add({"Gameplay", "Characters", "Extra characters",
                              "Offers the game's 90 NPCs on the character select, in single play, after Cindy (Mac, Hunk, Conrad...). They "
                              "play as a main character with the NPC's looks. The unlock stays in the save",
                              Choices, 0});
}

void Frame()
{
    if (g_row < 0 || ModSettings::Choice(g_row) == 0 || rd8(PlayMode) != 0)
    {
        return;
    }
    uint32_t bits[3] = {0xFFFFFFFF, 0xFFFFFFFF, 0};
    bits[2] = (1u << (Entries - 64)) - 1;
    for (int i = 0; i < 3; i++)
    {
        const uint32_t at = Mask + 4u * i;
        if ((rd32(at) & bits[i]) != bits[i])
        {
            wr32(at, rd32(at) | bits[i]);
        }
    }
}
}
