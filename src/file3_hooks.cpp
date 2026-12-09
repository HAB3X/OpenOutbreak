// File 3's hooks into File 2's program (src/file3.h): each takes effect only where the registry has something to say and otherwise hands
// straight on to the game's own function
#include "file3.h"
#include "file3_ui.h"

#include "guest_memory.h"

#include <cstring>

// The game's lookup of a member of the NETBIO00 container by name (its own table of 27 names, the position in it the member's id): File 1's
// scenario archives are added after those 27, which the table does not name, so they are found here when the game's own lookup finds nothing
extern "C" void f_001a91f0(Ps2Cpu* c);
extern "C" void file3_archive_lookup(Ps2Cpu* c)
{
    const uint32_t name = c->r[4].uw[0];
    f_001a91f0(c);
    if (c->r[2].sw[0] != -1 || !File3::Active())
    {
        return;
    }
    std::string text;
    for (uint32_t at = name; GuestMemory::Holds(at, 1) && text.size() < 64 && rd8(at) != 0; at++)
    {
        text += static_cast<char>(rd8(at));
    }
    const std::string base = text.substr(text.find_last_of("/\\") == std::string::npos ? 0 : text.find_last_of("/\\") + 1);
    const int id = File3::ArchiveId(base);
    if (id >= 0)
    {
        c->r[2].sd[0] = id;
    }
}

// The game's start of a scenario copies the scenario its select chose (a byte) to the stage: when File 3's own select chose it, that is the number
// the game is given
constexpr uint32_t ChosenScenarioByte = 0x308073;
extern "C" void game_005bee20(Ps2Cpu* c);
extern "C" void file3_stage_start(Ps2Cpu* c)
{
    if (File3::Active() && File3::Chosen() >= 0)
    {
        wr8(ChosenScenarioByte, static_cast<uint8_t>(File3::Chosen()));
    }
    game_005bee20(c);
}

// The start of a character in a room (the game's set-up of a character copies the room the scenario is in, the word at 0x3137BC, into the character's own
// room): while the scenario loads, a room asked for by the room browser takes the place of the one its opening script chose. The characters then stand
// where a character stands who comes into that room through a door (RoomFrame, once the game is in play); the request is spent there
constexpr uint32_t StageRoomWord = 0x3137BC, StageWord = 0x3137BA, ModeByte = 0x4912A0, Players = 0x47BD30;
constexpr uint32_t PlayerStride = 0x1100, PlayerX = 0x38, PlayerZ = 0x40, PlayerTurn = 0x90, PlayerRoom = 0x1E2;
constexpr uint8_t PlayMode = 2;
extern "C" void game_0063fbf0(Ps2Cpu* c);
extern "C" void file3_actor_room(Ps2Cpu* c)
{
    if (File3::Active() && File3::RequestedStartRoom() >= 0 && rd8(ModeByte) != PlayMode)
    {
        wr16(StageRoomWord, static_cast<uint16_t>(File3::RequestedStartRoom()));
    }
    game_0063fbf0(c);
}

namespace File3
{
void RoomFrame(Ps2Cpu*)
{
    const int room = Active() ? RequestedStartRoom() : -1;
    if (room < 0 || rd8(ModeByte) != PlayMode)
    {
        return;
    }
    RequestStartRoom(-1);
    if (rd16(StageRoomWord) != room)
    {
        return;          // (the scenario did not start in it)
    }
    for (const RoomRef& r : RoomsOf(rd16(StageWord)))
    {
        if (r.room != room || r.variant != 0 || (r.x == 0 && r.z == 0))
        {
            continue;
        }
        for (uint32_t i = 0; i < 4; i++)
        {
            const uint32_t player = Players + i * PlayerStride;
            if (rd16(player + PlayerRoom) != room)
            {
                continue;
            }
            const float x = static_cast<float>(r.x + 40 * static_cast<int>(i)), z = static_cast<float>(r.z);
            uint32_t bits;
            std::memcpy(&bits, &x, 4);
            wr32(player + PlayerX, bits);
            std::memcpy(&bits, &z, 4);
            wr32(player + PlayerZ, bits);
            wr32(player + PlayerTurn, static_cast<uint32_t>(r.turn) << 16);
        }
        return;
    }
}
}

// The select screens' sprite drawing (the demo overlay's): left out while File 3's own scenario select covers the game's (and under the title's banner)
extern "C" void demo_00559a80(Ps2Cpu* c);
extern "C" void file3_select_sprites(Ps2Cpu* c)
{
    if (!File3::SelectCovering() && !File3::TitleCovering())
    {
        demo_00559a80(c);
    }
}

// ---- File 1's enemy kinds that File 2 has no AI for
// The enemy creation gives an enemy table[map[kind]] (the game overlay's u16 map at 0x719150, its routines at 0x719220), the routine its frames call
// with the enemy in a0; a kind File 2 has no AI for maps to routine 0, the stand-in at 0x60FFA0. The carried kinds' code and the data it uses are one
// block (tools/bh_transplant.py build file1 file2: [carried] in config/file3.toml) for memory at transplant_base, free in every File 2 dump taken: it is put there
// the first time a carried enemy runs (and again should anything clear it), since its code reads its own data there and the runtime finds its
// functions by their words in memory. A kind not carried gets the game's own stand-in.
#if FILE3_CARRIED
extern "C" const uint32_t transplant_base;
extern "C" const uint32_t transplant_size;
extern "C" const uint8_t transplant_blob[];
extern "C" const uint32_t transplant_count;
extern "C" const uint32_t transplant_routines[][2];     // {kind, its routine in the block}

namespace
{
constexpr uint32_t EnemyKind = 3;        // the enemy's kind byte in its record (the same place in File 1's and File 2's)

uint32_t CarriedRoutine(uint8_t kind)
{
    for (uint32_t i = 0; i < transplant_count; i++)
    {
        if (transplant_routines[i][0] == kind)
        {
            return transplant_routines[i][1];
        }
    }
    return 0;
}
}
#endif

extern "C" void game_0060ffa0(Ps2Cpu* c);
extern "C" void file3_enemy_stand_in(Ps2Cpu* c)
{
#if FILE3_CARRIED
    if (const uint32_t routine = File3::CarriedEnemiesRun() ? CarriedRoutine(rd8(c->r[4].uw[0] + EnemyKind)) : 0)
    {
        if (std::memcmp(ps2_mem + transplant_base, transplant_blob, 16) != 0)
        {
            std::memcpy(ps2_mem + transplant_base, transplant_blob, transplant_size);
        }
        ps2_call(c, routine);
        return;
    }
#endif
    game_0060ffa0(c);
}
