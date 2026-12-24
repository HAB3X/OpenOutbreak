// "Unlock everything" (src/comfort_unlock.cpp) against a stand-in save block: the unlocks are held in the game's memory for the
// session only. The save image the game builds, and the memory once the row is off or the game leaves single play, have the
// player's own progress, bit for bit. No disc and no game needed.
#include "comfort.h"
#include "comfort_features.h"
#include "mod_settings.h"

#include <cstdio>
#include <cstring>
#include <vector>

static int g_failures = 0;
#define CHECK(condition)                                                          \
    do                                                                            \
    {                                                                             \
        if (!(condition))                                                         \
        {                                                                         \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition);              \
            g_failures++;                                                         \
        }                                                                         \
    } while (0)

// --- stand-ins: the game's memory, the settings row, the game's layout
static std::vector<uint8_t> g_memory(0x400000);
u8* ps2_mem = g_memory.data();
u8 ps2_io_read8(u32) { return 0; }
u32 ps2_io_read32(u32) { return 0; }
void ps2_io_write32(u32, u32) {}

static int g_choice = 0;
static bool g_single = true;
namespace ModSettings
{
int Add(const Row&) { return 0; }
int Choice(int) { return g_choice; }
}

namespace
{
constexpr uint32_t Save = 0x301D60, SaveBytes = 0x4234, Image = 0x200000;
// The words the option sets (the offsets are the game's own: comfort_unlock.cpp)
constexpr uint32_t Scenarios = 0x4078, Costumes = 0x04, Owned = 0x40F4;
}

namespace Comfort
{
const Layout& Game()
{
    static Layout layout{};
    layout.save = Save;
    return layout;
}
bool SinglePlay() { return g_single; }
}

namespace
{
std::vector<uint8_t> Block() { return std::vector<uint8_t>(g_memory.begin() + Save, g_memory.begin() + Save + SaveBytes); }
std::vector<uint8_t> ImageBlock() { return std::vector<uint8_t>(g_memory.begin() + Image, g_memory.begin() + Image + SaveBytes); }

// The game's own functions, as the overrides call them: the save block copied into the image at a0, and a save loaded
void ResetSaveImage(Ps2Cpu* c)
{
    std::memcpy(ps2_mem + c->r[4].uw[0], ps2_mem + Save, SaveBytes);
    c->r[4].uw[0] = 0xDEAD; // (the game's code is free to use the register)
}
std::vector<uint8_t> g_loaded;
void ReadGameRecords(Ps2Cpu*) { std::memcpy(ps2_mem + Save, g_loaded.data(), SaveBytes); }

std::vector<uint8_t> BuildImage()
{
    Ps2Cpu cpu{};
    cpu.r[4].uw[0] = Image;
    Comfort::UnlockSaveImage(&cpu, ResetSaveImage);
    return ImageBlock();
}
}

int main()
{
    // A player's save: every byte something, the first scenario open, one costume, a few things owned
    for (uint32_t i = 0; i < SaveBytes; i++)
    {
        g_memory[Save + i] = static_cast<uint8_t>(i * 13 + 5);
    }
    wr32(Save + Scenarios, 0x00000001);
    wr32(Save + Costumes, 0x00000001);
    wr32(Save + Owned, 0x00000140);
    const std::vector<uint8_t> own = Block();
    Comfort::UnlockAddSettings();

    // Off: nothing is touched, and the save image is the save block
    Comfort::UnlockFrame();
    CHECK(Block() == own && BuildImage() == own);

    // On: everything reads as unlocked in the game's memory...
    g_choice = 1;
    Comfort::UnlockFrame();
    CHECK(rd32(Save + Scenarios) == 0x1F && rd32(Save + Costumes) == 0x01010101 && rd32(Save + Owned) == 0xFFFFFFFF);
    CHECK(Block() != own);
    // ... but the image the game writes to the card is the player's own save, and the memory keeps the unlocks
    CHECK(BuildImage() == own);
    CHECK(rd32(Save + Scenarios) == 0x1F);
    // The game changing something else meanwhile (points earned) is saved as it is
    g_memory[Save + 0x100] ^= 0xFF;
    std::vector<uint8_t> earned = own;
    earned[0x100] ^= 0xFF;
    Comfort::UnlockFrame();
    CHECK(BuildImage() == earned);

    // Off again: the memory is the player's own save again
    g_choice = 0;
    Comfort::UnlockFrame();
    CHECK(Block() == earned);

    // On, then the game leaves single play: the player's own save again (what a lobby is sent); back in single play, unlocked
    g_choice = 1;
    Comfort::UnlockFrame();
    CHECK(rd32(Save + Owned) == 0xFFFFFFFF);
    g_single = false;
    Comfort::UnlockFrame();
    CHECK(Block() == earned && BuildImage() == earned);
    g_single = true;
    Comfort::UnlockFrame();
    CHECK(rd32(Save + Owned) == 0xFFFFFFFF && BuildImage() == earned);

    // Another save loaded while the row is on: from then it is that save's own bits that are kept
    g_loaded = own;
    wr32(Save + Scenarios, 0x1F);
    std::memcpy(&g_loaded[Scenarios], "\x03\0\0\0", 4);
    Ps2Cpu cpu{};
    Comfort::UnlockSaveLoaded(&cpu, ReadGameRecords);
    Comfort::UnlockFrame();
    CHECK(rd32(Save + Scenarios) == 0x1F && BuildImage() == g_loaded);
    g_choice = 0;
    Comfort::UnlockFrame();
    CHECK(Block() == g_loaded);

    // No save made or loaded yet (the first scenario's bit clear): nothing is set
    std::memset(ps2_mem + Save, 0, SaveBytes);
    g_choice = 1;
    Comfort::UnlockFrame();
    CHECK(rd32(Save + Scenarios) == 0 && rd32(Save + Owned) == 0);

    std::printf(g_failures == 0 ? "comfort_unlock_test: ok\n" : "comfort_unlock_test: %d failures\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
