// A room's ceilings (re4_ceilings.h)
#include "re4_ceilings.h"

#include "re4_objects_parts.h"
#include "re4_pack.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

namespace Re4Ceilings
{
namespace
{
constexpr size_t Header = 40;      // the walls file's header the file begins with

struct Room
{
    std::array<uint8_t, Header> walls{};
    bool hasHeight = false;        // the Studio's height for the room
    float height = 0;
    std::vector<CollisionRay::Triangle> triangles;
};

std::vector<Room> g_rooms;
bool g_read = false;
uint32_t g_wallsAt = 0;            // the walls file the room below was found for
const Room* g_room = nullptr;

void ReadAll()
{
    g_read = true;
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(Re4Pack::Folder() / "ceilings", error))
    {
        std::ifstream in(entry.path(), std::ios::binary);
        Room room;
        uint32_t has = 0, count = 0;
        if (!in.read(reinterpret_cast<char*>(room.walls.data()), Header) || !in.read(reinterpret_cast<char*>(&has), 4) ||
            !in.read(reinterpret_cast<char*>(&room.height), 4) || !in.read(reinterpret_cast<char*>(&count), 4))
        {
            std::fprintf(stderr, "re4 ceilings: %s is short, left out\n", entry.path().string().c_str());
            continue;
        }
        room.hasHeight = has != 0;
        room.triangles.resize(count);
        if (count && !in.read(reinterpret_cast<char*>(room.triangles.data()), static_cast<std::streamsize>(count * sizeof(CollisionRay::Triangle))))
        {
            std::fprintf(stderr, "re4 ceilings: %s is short, left out\n", entry.path().string().c_str());
            continue;
        }
        g_rooms.push_back(std::move(room));
    }
}

// The ceilings of the room being played: the file whose walls header is the room's walls file's
const Room* Current()
{
    if (!g_read)
    {
        ReadAll();
    }
    uint32_t walls = Re4Objects::Parts::WallsFile();
    if (walls == g_wallsAt)
    {
        return g_room;
    }
    g_wallsAt = walls;
    g_room = nullptr;
    std::array<uint8_t, Header> header{};
    for (uint32_t k = 0; walls && k < Header; k++)
    {
        header[k] = rd8(walls + k);
    }
    for (const Room& room : g_rooms)
    {
        if (walls && room.walls == header)
        {
            g_room = &room;
        }
    }
    return g_room;
}
}  // namespace

bool Hit(const float (&a)[3], const float (&b)[3], CollisionRay::Hit& hit)
{
    static_assert(sizeof(CollisionRay::Triangle) == 13 * sizeof(float), "a ceilings file's triangle is 13 floats");
    const Room* room = Current();
    if (room == nullptr)
    {
        return false;
    }
    if (CollisionRay::Cast(a, b, static_cast<int>(room->triangles.size()),
                           [room](int t, CollisionRay::Triangle& out) { out = room->triangles[static_cast<size_t>(t)]; return true; }, hit))
    {
        return true;
    }
    // where the model has none: the Studio's height, a flat ceiling over the whole room
    if (!room->hasHeight || (a[1] - room->height) * (b[1] - room->height) > 0.0f || a[1] == b[1] || a[1] > room->height)
    {
        return false;
    }
    hit = CollisionRay::Hit{};
    hit.along = (room->height - a[1]) / (b[1] - a[1]);
    for (int k = 0; k < 3; k++)
    {
        hit.at[k] = a[k] + hit.along * (b[k] - a[k]);
    }
    hit.normal[1] = -1.0f;
    return true;
}
}  // namespace Re4Ceilings
