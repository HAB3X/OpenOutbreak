// File 3's registry (config/file3.toml, written as a header by tools/bh_file3_registry.py): the lookups the engine's hooks make (no disc needed)
#include "file3.h"
#include "file3_registry.h"
#include "file3_rooms.h"

#include <cstdio>
#include <cstdlib>
#include <set>

static int g_failed = 0;
#define CHECK(cond)                                                                                                          \
    do                                                                                                                       \
    {                                                                                                                        \
        if (!(cond))                                                                                                         \
        {                                                                                                                    \
            std::printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond);                                                    \
            g_failed++;                                                                                                      \
        }                                                                                                                    \
    } while (0)

int main()
{
    // without a registry (File 2's own program) nothing is found
    CHECK(!File3::Active());
    CHECK(File3::ArchiveId("R001_AFS") == -1);

    File3::Use({File3::kScenarios, std::size(File3::kScenarios), File3::kRooms, std::size(File3::kRooms)});
    CHECK(File3::Active());
    CHECK(std::size(File3::kScenarios) == 11);

    // every scenario of both games, no number twice, each with a title
    std::set<int> numbers;
    int file1 = 0, file2 = 0;
    for (const File3::Scenario& s : File3::kScenarios)
    {
        CHECK(numbers.insert(s.number).second);
        CHECK(s.name != nullptr && s.name[0] != 0);
        (s.source == File3::Source::File1 ? file1 : file2)++;
        // File 1's scenarios are added to File 2's container (ids from 27 on, two each); File 2's are the game's own
        CHECK((s.source == File3::Source::File1) == (s.archive >= 27));
        CHECK((s.source == File3::Source::File1) == (s.list == s.archive + 1));
    }
    CHECK(file1 == 5 && file2 == 6);
    CHECK(File3::Find(1) != nullptr && File3::Find(1)->source == File3::Source::File1);
    CHECK(File3::Find(40) != nullptr && File3::Find(40)->source == File3::Source::File2);
    CHECK(File3::Find(99) == nullptr);

    // the archive ids the lookup gives: File 1's scenarios in the registry's order after File 2's 27 members
    CHECK(File3::ArchiveId("R001_AFS") == 27);
    CHECK(File3::ArchiveId("R001_H_BIN") == 28);
    CHECK(File3::ArchiveId("r001.afs") == 27);        // (the game's lookup upper-cases and turns '.' into '_' first; so does this)
    CHECK(File3::ArchiveId("R041_H_BIN") == 36);
    CHECK(File3::ArchiveId("R040_AFS") == -1);          // File 2's own: the game's table finds it
    CHECK(File3::ArchiveId("R999_AFS") == -1);

    // the rooms: File 1's first scenario has its bar (room 1) and the toilets (3); every scenario has some, each room once
    for (const File3::Scenario& s : File3::kScenarios)
    {
        const std::vector<File3::RoomRef> rooms = File3::RoomsOf(s.number);
        CHECK(!rooms.empty());
        std::set<int> seen;
        for (const File3::RoomRef& r : rooms)
        {
            CHECK(r.scenario == s.number);
            CHECK(seen.insert(r.room * 256 + r.variant).second);
        }
    }
    const std::vector<File3::RoomRef> first = File3::RoomsOf(1);
    CHECK(first.size() == 28 && first[0].room == 1 && first[0].variant == 0);
    CHECK(File3::RoomsOf(99).empty());
    // room 3 of the first scenario (the toilets) has a place to stand: in front of its door to the bar, which gives it facing east-west
    for (const File3::RoomRef& r : first)
    {
        if (r.room == 3)
        {
            CHECK(r.x > 9300 && r.x < 9500 && r.z > 13100 && r.z < 13300);
        }
    }

    if (g_failed == 0)
    {
        std::printf("file3 registry: all checks passed\n");
    }
    return g_failed == 0 ? 0 : 1;
}
