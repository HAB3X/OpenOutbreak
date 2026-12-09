// The scenario rules (rules.h): the rows and the numbers they give. What each rule changes in the game is in rules_hooks.cpp.
#include "rules.h"

#include "mod_settings.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

namespace Rules
{
namespace
{
const char* const VirusLabels[] = {"x0 (none)", "x0.5", "x1", "x1.5", "x2", "x3", nullptr};
const char* const DamageLabels[] = {"x0.5", "x0.75", "x1", "x1.5", "x2", "x4", nullptr};
const float VirusValues[] = {0.0f, 0.5f, 1.0f, 1.5f, 2.0f, 3.0f};
const float DamageValues[] = {0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 4.0f};
// The host's time choice in an online room (the four rules a room carries: virus, bite, damage, time)
const char* const TimeLabels[] = {"x0.5 (slower)", "x0.75", "x1", "x1.5", "x2 (faster)", nullptr};
const float TimeValues[] = {0.5f, 0.75f, 1.0f, 1.5f, 2.0f};

// Numbers shown as percentages are bars in the settings screen (a row whose every choice is a number)
const char* const EscapeLabels[] = {"50%", "75%", "100%", "150%", "200%", nullptr};
const float EscapeValues[] = {0.5f, 0.75f, 1.0f, 1.5f, 2.0f};
const char* const HealthLabels[] = {"25%", "50%", "75%", "100%", "150%", "200%", "300%", nullptr};
const float HealthValues[] = {0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 3.0f};
const char* const CountLabels[] = {"25%", "50%", "75%", "100%", nullptr};
const float CountValues[] = {0.25f, 0.5f, 0.75f, 1.0f};
const char* const SpeedLabels[] = {"50%", "75%", "100%", "125%", "150%", "200%", nullptr};
const float SpeedValues[] = {0.5f, 0.75f, 1.0f, 1.25f, 1.5f, 2.0f};
const char* const NoticeLabels[] = {"25%", "50%", "75%", "100%", "150%", "200%", "300%", nullptr};
const float NoticeValues[] = {0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 3.0f};
const char* const AmountLabels[] = {"50%", "75%", "100%", "150%", "200%", "300%", nullptr};
const float AmountValues[] = {0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 3.0f};
const char* const HealLabels[] = {"25%", "50%", "75%", "100%", "150%", "200%", "300%", nullptr};
const float HealValues[] = {0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 3.0f};
const char* const ShuffleLabels[] = {"Off", "Items", "Items and guns", nullptr};
const char* const OffOn[] = {"Off", "On", nullptr};

// The seed: a new one each game (drawn when the scenario starts), or one of 1 to 99 kept
std::array<std::string, 100> g_seedText;
std::array<const char*, 101> g_seedLabels;

int g_virus = -1, g_bite = -1, g_damage = -1, g_escape = -1;
int g_count = -1, g_health = -1, g_speed = -1, g_notice = -1;
int g_amounts = -1, g_heal = -1, g_shuffle = -1, g_ammo = -1, g_seed = -1;
std::vector<int> g_all; // every row's index, in the order added (Snapshot's list)
// What the pages that list the rows need of each, in the same order
struct RowMeta
{
    const char* group;
    const char* name;
    const char* description;
    const char* const* labels;
};
std::vector<RowMeta> g_meta;
// The host's rules for the room, every row's choice in the order of Snapshot, acting in network play (empty: none)
std::vector<int> g_roomAll;
bool (*g_singlePlay)() = nullptr;
bool g_customActive = false; // the Custom level was chosen for this scenario
int g_drawnSeed = 1;         // the seed of this scenario when the row says a new one each game

bool RoomSnapshotActs() { return !g_roomAll.empty() && g_singlePlay != nullptr && !g_singlePlay(); }
bool Applies() { return RoomSnapshotActs() || (g_customActive && g_singlePlay != nullptr && g_singlePlay()); }

int AddRow(const char* group, const char* name, const char* description, const char* const* labels, int initial)
{
    const int index = ModSettings::Add({"Difficulty", group, name, description, labels, initial});
    g_all.push_back(index);
    g_meta.push_back({group != nullptr ? group : (g_meta.empty() ? nullptr : g_meta.back().group), name, description, labels});
    return index;
}

// A row's choice as it counts now: the room's when the host's snapshot acts, else the player's own
int Chosen(int row)
{
    if (RoomSnapshotActs())
    {
        for (size_t i = 0; i < g_all.size(); i++)
        {
            if (g_all[i] == row)
            {
                return g_roomAll[i];
            }
        }
    }
    return ModSettings::Choice(row);
}

float Value(int row, const float* values) { return Applies() ? values[Chosen(row)] : 1.0f; }

// The room's rules: acting while the game is in network play, whatever the player's own rows hold
RoomChoices g_room = {-1, -1, -1, -1};
bool RoomActs() { return g_room.virus >= 0 && g_singlePlay != nullptr && !g_singlePlay(); }
}

void AddSettings()
{
    g_seedText[0] = "New each game";
    for (int i = 1; i < 100; i++)
    {
        g_seedText[i] = std::to_string(i);
    }
    for (int i = 0; i < 100; i++)
    {
        g_seedLabels[i] = g_seedText[i].c_str();
    }
    g_seedLabels[100] = nullptr;

    // The numbers of the Custom level (the game's own levels leave them unused)
    g_virus = AddRow("Custom settings", "Virus gauge rise over time", "How fast the virus gauge rises with time (x0 stops it)", VirusLabels, 2);
    g_bite = AddRow(nullptr, "Virus gauge added per bite", "How much a bite adds to the virus gauge", VirusLabels, 2);
    g_damage = AddRow(nullptr, "Damage taken per hit", "The hit points you lose to each hit", DamageLabels, 2);
    g_escape = AddRow(nullptr, "Escape time", "How long the scenario's countdowns last: 50% runs out twice as fast, 200% lasts twice as long", EscapeLabels, 2);

    g_health = AddRow("Enemies", "Enemy health", "The hit points enemies start with; a room's enemies keep what they lost when you leave it", HealthLabels, 3);
    g_count = AddRow(nullptr, "Zombie count", "How many of a room's zombies are there; bosses and the scenario's own enemies always are", CountLabels, 3);
    g_speed = AddRow(nullptr, "Enemy walking speed", "How fast enemies walk and run after you (their animations keep their own pace)", SpeedLabels, 2);
    g_notice = AddRow(nullptr, "Enemy sight distance", "How far away an enemy notices a player: 25% only when close, 300% from across the room", NoticeLabels, 3);

    g_amounts = AddRow("Items", "Ammunition found", "How much ammunition each item you find holds (never more than a pack takes)", AmountLabels, 2);
    g_heal = AddRow(nullptr, "Healing strength", "The hit points a herb or a first aid item gives back", HealLabels, 3);
    g_shuffle = AddRow(nullptr, "Item randomiser", "Items: the items of a room swapped among its spots. Items and guns: the guns swapped in as well. Key items stay where they are", ShuffleLabels, 0);
    g_ammo = AddRow(nullptr, "Random ammunition amounts", "Each ammunition item holds a random amount from half to double what it holds, drawn from the seed", OffOn, 0);
    g_seed = AddRow(nullptr, "Randomiser seed", "The same seed gives the same items and amounts. New each game picks a seed when the scenario starts", g_seedLabels.data(), 0);
}

void UseSinglePlay(bool (*singlePlay)()) { g_singlePlay = singlePlay; }

void SetCustomActive(bool on)
{
    if (on && !g_customActive)
    {
        std::random_device device;
        g_drawnSeed = 1 + static_cast<int>(device() % 99u);
        NewScenario();
    }
    if (on != g_customActive && std::getenv("BH_RULES_LOG") != nullptr)
    {
        std::fprintf(stderr, "[rules] Custom level %s (seed %d)\n", on ? "on" : "off", Seed());
    }
    g_customActive = on;
}

float VirusRate() { return RoomActs() ? VirusValues[g_room.virus] : Value(g_virus, VirusValues); }
float BiteInfection() { return RoomActs() ? VirusValues[g_room.bite] : Value(g_bite, VirusValues); }
float DamageTaken() { return RoomActs() ? DamageValues[g_room.damage] : Value(g_damage, DamageValues); }
float TimePressure() { return RoomActs() ? TimeValues[g_room.time] : Applies() ? 1.0f / EscapeValues[Chosen(g_escape)] : 1.0f; }
float EnemyHealth() { return Value(g_health, HealthValues); }
float EnemyCount() { return Value(g_count, CountValues); }
float EnemySpeed() { return Value(g_speed, SpeedValues); }
float EnemyNoticing() { return Value(g_notice, NoticeValues); }
float ItemAmounts() { return Value(g_amounts, AmountValues); }
float HealingStrength() { return Value(g_heal, HealValues); }
int ItemShuffle() { return Applies() ? Chosen(g_shuffle) : 0; }
bool RandomAmmo() { return Applies() && Chosen(g_ammo) != 0; }
int Seed()
{
    const int chosen = Chosen(g_seed);
    return chosen != 0 ? chosen : g_drawnSeed;
}

std::vector<int> Snapshot()
{
    std::vector<int> choices;
    for (const int row : g_all)
    {
        choices.push_back(ModSettings::Choice(row));
    }
    return choices;
}

// Whether a list is one choice for each row, each one the row has
bool Fits(const std::vector<int>& choices)
{
    if (choices.size() != g_all.size())
    {
        return false;
    }
    for (size_t i = 0; i < choices.size(); i++)
    {
        if (choices[i] < 0 || choices[i] >= ModSettings::ChoiceCount(g_all[i]))
        {
            return false;
        }
    }
    return true;
}

bool Restore(const std::vector<int>& choices)
{
    if (!Fits(choices))
    {
        return false;
    }
    for (size_t i = 0; i < choices.size(); i++)
    {
        ModSettings::Put(g_all[i], choices[i]);
    }
    return true;
}

std::vector<int> SnapshotForRoom()
{
    std::vector<int> choices = Snapshot();
    for (size_t i = 0; i < g_all.size(); i++)
    {
        if (g_all[i] == g_seed && choices[i] == 0)
        {
            // "New each game" would be a seed each player draws for himself: the room plays by one
            std::random_device device;
            choices[i] = 1 + static_cast<int>(device() % 99u);
        }
    }
    return choices;
}

bool SetRoomSnapshot(const std::vector<int>& choices)
{
    if (!Fits(choices))
    {
        return false;
    }
    g_roomAll = choices;
    return true;
}

int CustomRowCount() { return static_cast<int>(g_all.size()); }

CustomRow CustomRowAt(int index)
{
    const RowMeta& meta = g_meta[static_cast<size_t>(index)];
    const int row = g_all[static_cast<size_t>(index)];
    return {meta.group, meta.name, meta.description, meta.labels[ModSettings::Choice(row)], ModSettings::Choice(row), ModSettings::ChoiceCount(row)};
}

void ChangeCustomRow(int index, int by)
{
    const int row = g_all[static_cast<size_t>(index)];
    ModSettings::Put(row, std::clamp(ModSettings::Choice(row) + by, 0, ModSettings::ChoiceCount(row) - 1));
}

void Reset()
{
    for (const int row : g_all)
    {
        ModSettings::Put(row, ModSettings::Initial(row));
    }
}

const char* const* VirusChoices() { return VirusLabels; }
const char* const* DamageChoices() { return DamageLabels; }
const char* const* TimeChoices() { return TimeLabels; }

bool SetRoomRules(const RoomChoices& choices)
{
    if (choices.virus < 0 || choices.virus > 5 || choices.bite < 0 || choices.bite > 5 || choices.damage < 0 || choices.damage > 5 ||
        choices.time < 0 || choices.time > 4)
    {
        return false;
    }
    g_room = choices;
    return true;
}

void ClearRoomRules()
{
    g_room = {-1, -1, -1, -1};
    g_roomAll.clear();
}

bool RoomRulesSet() { return g_room.virus >= 0 || !g_roomAll.empty(); }

// The escape time row's choice as the host's time choice (the labels run the other way: 200% escape time is the slowest timers)
RoomChoices LocalChoices()
{
    return {ModSettings::Choice(g_virus), ModSettings::Choice(g_bite), ModSettings::Choice(g_damage), 4 - ModSettings::Choice(g_escape)};
}

}
