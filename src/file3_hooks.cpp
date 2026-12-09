// File 3's hooks into File 2's program (src/file3.h): each takes effect only where the registry has something to say and otherwise hands
// straight on to the game's own function
#include "file3.h"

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
