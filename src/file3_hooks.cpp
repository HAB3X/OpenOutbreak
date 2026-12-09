// File 3's hooks into File 2's program (src/file3.h): each takes effect only where the registry has something to say and otherwise hands
// straight on to the game's own function
#include "file3.h"
#include "file3_ui.h"

#include "guest_memory.h"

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

// The script op that places a character at the scenario's start (SetCharacterStart: slot, room, slot as bytes of its three words): a room asked for
// by the room browser takes the place of the script's own (the codes 240 and 241 are "as the other's", not rooms)
extern "C" void game_0066e800(Ps2Cpu* c);
extern "C" void file3_start_room(Ps2Cpu* c)
{
    const int room = File3::Active() ? File3::RequestedStartRoom() : -1;
    const uint32_t record = c->r[4].uw[0];
    if (room >= 0 && rd8(record + 4) < 240)
    {
        wr8(record + 4, static_cast<uint8_t>(room));
    }
    game_0066e800(c);
}

// The select screens' sprite drawing (the demo overlay's): left out while File 3's own scenario select covers the game's
extern "C" void demo_00559a80(Ps2Cpu* c);
extern "C" void file3_select_sprites(Ps2Cpu* c)
{
    if (!File3::SelectCovering())
    {
        demo_00559a80(c);
    }
}
