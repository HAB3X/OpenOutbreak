// The host's rules for a room (src/rules.h): they act in network play only, the player's own rows in single play, and bad numbers are refused.
// The settings rows are stood in for here (no game, no disc).
#include "mod_settings.h"
#include "rules.h"

#include <cmath>
#include <cstdio>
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

    if (g_failures == 0)
    {
        std::printf("rules_room_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
