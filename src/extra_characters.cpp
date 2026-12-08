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
struct Place
{
    uint32_t mask;      // the mask's first word in the save block (0x301D60 + 0xC in File 1, + 0x10 in File 2)
    uint32_t playMode;  // u8: 0 single play, 1 network play
    int entries;        // the table's entries: the bits that name an NPC (90 in File 1, 93 in File 2)
    bool known;         // whether the game's own unlocks are known (File 2's collection and title code), so a middle choice is offered
};
constexpr Place File1 = {0x301D6C, 0x3065C2, 90, false};
constexpr Place File2 = {0x301D70, 0x3137D2, 93, true};

// File 2's collection NPCs (D_0021C0E0) and the title code's extra 28 (D_0021C0F0); the hidden 25 are the entries in neither
constexpr uint32_t Collection[3] = {0x72400C40, 0xFF03C200, 0x03FFC0FB};
constexpr uint32_t TitleCode[3] = {0x098FF082, 0x00D80DF8, 0x1C000000};

const Place* g_place = nullptr;
int g_row = -1;

const char* const Choices2[] = {"Original", "The game's own 68", "All 93, with the hidden 25", nullptr};
const char* const Choices1[] = {"Original", "All 90", nullptr};

// The bits to set for a choice, as three words
void Bits(int choice, uint32_t out[3])
{
    out[0] = out[1] = out[2] = 0;
    if (g_place->known && choice == 1)
    {
        for (int i = 0; i < 3; i++)
        {
            out[i] = Collection[i] | TitleCode[i];
        }
    }
    else
    {
        for (int bit = 0; bit < g_place->entries; bit++)
        {
            out[bit / 32] |= 1u << (bit % 32);
        }
    }
}
}

void AddSettings(const char* game)
{
    g_place = std::strcmp(game, "file2") == 0 ? &File2 : &File1;
    g_row = ModSettings::Add({"Gameplay", "Characters", "Extra characters",
                              "Offers the game's NPCs on the character select, in single play: the game's own 68 (what its collection and a "
                              "title code unlock) or all of them, with the 25 it never unlocks (Hunk, Mac, Conrad...). They play as a main "
                              "character with the NPC's looks. The unlock stays in the save",
                              g_place->known ? Choices2 : Choices1, 0});
}

void Frame()
{
    if (g_place == nullptr || g_row < 0)
    {
        return;
    }
    const int choice = ModSettings::Choice(g_row);
    if (choice == 0 || rd8(g_place->playMode) != 0)
    {
        return;
    }
    uint32_t bits[3];
    Bits(choice, bits);
    for (int i = 0; i < 3; i++)
    {
        const uint32_t at = g_place->mask + 4u * i;
        if ((rd32(at) & bits[i]) != bits[i])
        {
            wr32(at, rd32(at) | bits[i]);
        }
    }
}
}
