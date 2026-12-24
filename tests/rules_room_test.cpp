// The host's rules for a room (src/rules.h): they act in network play only, the player's own rows in single play, and bad numbers are refused.
// The settings rows are stood in for here (no game, no disc).
#include "mod_settings.h"
#include "rules.h"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace ModSettings
{
namespace
{
std::vector<int> g_values;
std::vector<Row> g_rows;
}
int Add(const Row& row)
{
    g_rows.push_back(row);
    g_values.push_back(row.initial);
    return static_cast<int>(g_rows.size()) - 1;
}
int Choice(int index) { return g_values[static_cast<size_t>(index)]; }
int Stored(int index) { return Choice(index); }
void Put(int index, int choice) { g_values[static_cast<size_t>(index)] = choice; }
int Initial(int index) { return g_rows[static_cast<size_t>(index)].initial; }
int ChoiceCount(int index)
{
    int n = 0;
    while (g_rows[static_cast<size_t>(index)].choices[n] != nullptr)
    {
        n++;
    }
    return n;
}
}

// (the game side of a new scenario: the scaled enemies forgotten, src/rules_hooks.cpp)
namespace Rules
{
void NewScenario() {}
}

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

static bool g_single = true;
static bool Single() { return g_single; }
static bool Near(float a, float b) { return std::fabs(a - b) < 0.0001f; }

int main()
{
    Rules::AddSettings();
    Rules::UseSinglePlay(Single);

    // The rows at the original: nothing scaled
    CHECK(Near(Rules::VirusRate(), 1.0f) && Near(Rules::DamageTaken(), 1.0f) && Near(Rules::TimePressure(), 1.0f));
    const Rules::RoomChoices own = Rules::LocalChoices();
    CHECK(own.virus == 2 && own.bite == 2 && own.damage == 2 && own.time == 2);

    // Set for a room: nothing changes in single play...
    CHECK(Rules::SetRoomRules({4, 0, 5, 4}));
    CHECK(Rules::RoomRulesSet());
    CHECK(Near(Rules::VirusRate(), 1.0f) && Near(Rules::DamageTaken(), 1.0f));
    // ...and in network play they act: x2 virus, x0 bite, x4 damage, x2 time
    g_single = false;
    CHECK(Near(Rules::VirusRate(), 2.0f));
    CHECK(Near(Rules::BiteInfection(), 0.0f));
    CHECK(Near(Rules::DamageTaken(), 4.0f));
    CHECK(Near(Rules::TimePressure(), 2.0f));

    // A player's own rows do not matter in a room
    ModSettings::Put(1, 4);   // (the virus row)
    CHECK(Near(Rules::VirusRate(), 2.0f));

    // Bad numbers are refused and leave the room's rules as they were
    CHECK(!Rules::SetRoomRules({6, 0, 0, 0}));
    CHECK(!Rules::SetRoomRules({0, 0, 0, 5}));
    CHECK(!Rules::SetRoomRules({0, -1, 0, 0}));
    CHECK(Near(Rules::VirusRate(), 2.0f));

    // Cleared: network play is the original again
    Rules::ClearRoomRules();
    CHECK(!Rules::RoomRulesSet());
    CHECK(Near(Rules::VirusRate(), 1.0f) && Near(Rules::DamageTaken(), 1.0f));

    // The host's whole set of rules (every row): refused when it does not fit, acting in network play only, whatever the player's own rows hold
    {
        std::vector<int> all = Rules::Snapshot();
        CHECK(static_cast<int>(all.size()) == Rules::CustomRowCount() && all.size() == 13);
        std::vector<int> wrong = all;
        wrong.pop_back();
        CHECK(!Rules::SetRoomSnapshot(wrong));
        std::vector<int> bad = all;
        bad[4] = 99;
        CHECK(!Rules::SetRoomSnapshot(bad));
        // The rows in the order added: virus, bite, damage, escape time, enemy health, zombie count, walking speed, sight, ammunition found, healing, randomiser, random ammunition, seed
        std::vector<int> host = all;
        host[0] = 4;     // x2 virus
        host[4] = 6;     // enemy health 300%
        host[8] = 5;     // ammunition x3
        host[10] = 2;    // items and guns
        host[11] = 1;    // random ammunition
        host[12] = 7;    // seed 7
        CHECK(Rules::SetRoomSnapshot(host));
        CHECK(Rules::RoomRulesSet());
        g_single = true;
        CHECK(Near(Rules::EnemyHealth(), 1.0f) && Rules::ItemShuffle() == 0);   // (single play: the player's own rows, which are the original)
        g_single = false;
        CHECK(Near(Rules::VirusRate(), 2.0f) && Near(Rules::EnemyHealth(), 3.0f) && Near(Rules::ItemAmounts(), 3.0f));
        CHECK(Rules::ItemShuffle() == 2 && Rules::RandomAmmo() && Rules::Seed() == 7);
        ModSettings::Put(5, 0);   // (a player's own row: the room's rules count, not his)
        CHECK(Near(Rules::EnemyHealth(), 3.0f));
        Rules::ClearRoomRules();
        CHECK(!Rules::RoomRulesSet() && Near(Rules::EnemyHealth(), 1.0f) && Rules::ItemShuffle() == 0);
        // The host's own list for a room has a seed: "new each game" becomes one the whole room plays by
        Rules::Reset();
        const std::vector<int> own = Rules::SnapshotForRoom();
        CHECK(own[12] >= 1 && own[12] <= 99);
        // The rows as a page lists them
        const Rules::CustomRow first = Rules::CustomRowAt(0);
        CHECK(std::string(first.name) == "Virus gauge rise over time" && std::string(first.group) == "Custom settings" && std::string(first.label) == "x1" && first.choices == 6);
        CHECK(std::string(Rules::CustomRowAt(1).group) == "Custom settings");   // (a row without a heading of its own is under the one before)
        Rules::ChangeCustomRow(0, 1);
        CHECK(std::string(Rules::CustomRowAt(0).label) == "x1.5");
        Rules::ChangeCustomRow(0, 99);
        CHECK(std::string(Rules::CustomRowAt(0).label) == "x3");   // (it stops at the end)
        Rules::Reset();
    }

    if (g_failures == 0)
    {
        std::printf("rules_room_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
