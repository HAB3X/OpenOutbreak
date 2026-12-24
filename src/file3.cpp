#include "file3.h"

#include <cctype>
#include <cstdio>
#include <vector>

namespace File3
{
namespace
{
Registry g_registry{nullptr, 0};
int g_startRoom = -1;

// A name as the game's archive lookup writes it: upper case, '.' and '-' as '_' (the directory part is gone before it gets here)
std::string Normal(const std::string& name)
{
    std::string out;
    for (char ch : name)
    {
        out += ch == '.' || ch == '-' ? '_' : static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    return out;
}

std::string ArchiveName(const Scenario& s) { char text[16]; snprintf(text, sizeof(text), "R%03u_AFS", s.number); return text; }
std::string ListName(const Scenario& s) { char text[16]; snprintf(text, sizeof(text), "R%03u_H_BIN", s.number); return text; }
}

void Use(const Registry& registry) { g_registry = registry; }
void RequestStartRoom(int room) { g_startRoom = room; }
int RequestedStartRoom() { return g_startRoom; }
bool Active() { return g_registry.count != 0; }
const Registry& Current() { return g_registry; }

const Scenario* Find(uint16_t number)
{
    for (size_t i = 0; i < g_registry.count; i++)
    {
        if (g_registry.scenarios[i].number == number)
        {
            return &g_registry.scenarios[i];
        }
    }
    return nullptr;
}

std::vector<RoomRef> RoomsOf(uint16_t scenario)
{
    std::vector<RoomRef> out;
    for (size_t i = 0; i < g_registry.roomCount; i++)
    {
        if (g_registry.rooms[i].scenario == scenario)
        {
            out.push_back(g_registry.rooms[i]);
        }
    }
    return out;
}

int ArchiveId(const std::string& name)
{
    const std::string key = Normal(name);
    for (size_t i = 0; i < g_registry.count; i++)
    {
        const Scenario& s = g_registry.scenarios[i];
        if (s.archive >= 0 && key == ArchiveName(s))
        {
            return s.archive;
        }
        if (s.list >= 0 && key == ListName(s))
        {
            return s.list;
        }
    }
    return -1;
}
}
