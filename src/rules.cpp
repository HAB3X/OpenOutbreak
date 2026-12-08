// The scenario rules (rules.h)
#include "rules.h"

#include "mod_settings.h"

namespace Rules
{
namespace
{
const char* const PresetLabels[] = {"Casual", "Normal", "Hard", "Insane", "Custom", nullptr};
const char* const VirusLabels[] = {"x0 (none)", "x0.5", "x1", "x1.5", "x2", "x3", nullptr};
const char* const DamageLabels[] = {"x0.5", "x0.75", "x1", "x1.5", "x2", "x4", nullptr};
const char* const TimeLabels[] = {"x0.5 (slower)", "x0.75", "x1", "x1.5", "x2 (faster)", nullptr};
const float VirusValues[] = {0.0f, 0.5f, 1.0f, 1.5f, 2.0f, 3.0f};
const float DamageValues[] = {0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 4.0f};
const float TimeValues[] = {0.5f, 0.75f, 1.0f, 1.5f, 2.0f};

// Each preset's choice of the four rows: virus, bite, damage, time. Normal is the game as it was; the game's own difficulty under them is
// Easy for Casual and Normal for the rest
struct Preset
{
    int virus, bite, damage, time;
};
const Preset Presets[] = {{1, 1, 0, 1}, {2, 2, 2, 2}, {3, 3, 3, 3}, {5, 5, 5, 4}};
constexpr int PresetCount = 4, CustomPreset = 4;

int g_preset = -1, g_virus = -1, g_bite = -1, g_damage = -1, g_time = -1;
bool (*g_singlePlay)() = nullptr;

// The rows' choices set together (a preset)
void Apply(int preset)
{
    if (preset < 0 || preset >= PresetCount)
    {
        return; // Custom: the rows stay as they are
    }
    ModSettings::Put(g_virus, Presets[preset].virus);
    ModSettings::Put(g_bite, Presets[preset].bite);
    ModSettings::Put(g_damage, Presets[preset].damage);
    ModSettings::Put(g_time, Presets[preset].time);
}

// The preset the four rows match, else Custom
int Matching()
{
    const int v = ModSettings::Choice(g_virus), b = ModSettings::Choice(g_bite), d = ModSettings::Choice(g_damage), t = ModSettings::Choice(g_time);
    for (int p = 0; p < PresetCount; p++)
    {
        if (Presets[p].virus == v && Presets[p].bite == b && Presets[p].damage == d && Presets[p].time == t)
        {
            return p;
        }
    }
    return CustomPreset;
}

bool Applies() { return g_singlePlay != nullptr && g_singlePlay(); }

// The room's rules: acting while the game is in network play, whatever the player's own rows hold
RoomChoices g_room = {-1, -1, -1, -1};
bool RoomActs() { return g_room.virus >= 0 && g_singlePlay != nullptr && !g_singlePlay(); }
}

void AddSettings()
{
    // The level first, then the numbers it sets (changing one makes the level Custom)
    g_preset = ModSettings::Add({"Difficulty", nullptr, "Level",
                                 "Casual: gentler. Normal: the original. Hard and Insane: harsher. Custom: your numbers",
                                 PresetLabels, 1, Matching, Apply});
    g_virus = ModSettings::Add({"Difficulty", "Custom settings", "Virus rate", "How fast the virus gauge rises with time (x0 stops it)", VirusLabels, 2});
    g_bite = ModSettings::Add({"Difficulty", nullptr, "Bite infection", "How much a bite adds to the virus gauge", VirusLabels, 2});
    g_damage = ModSettings::Add({"Difficulty", nullptr, "Damage you take", "The hit points you lose to each hit", DamageLabels, 2});
    g_time = ModSettings::Add({"Difficulty", nullptr, "Time pressure", "How fast the scenario's timers (the escape countdown) run", TimeLabels, 2});
}

const char* const* VirusChoices() { return VirusLabels; }
const char* const* DamageChoices() { return DamageLabels; }
const char* const* TimeChoices() { return TimeLabels; }

void UseSinglePlay(bool (*singlePlay)()) { g_singlePlay = singlePlay; }

int GameDifficulty() { return g_preset >= 0 && Matching() == 0 ? 0 : 1; }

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

void ClearRoomRules() { g_room = {-1, -1, -1, -1}; }

bool RoomRulesSet() { return g_room.virus >= 0; }

RoomChoices LocalChoices()
{
    return {ModSettings::Choice(g_virus), ModSettings::Choice(g_bite), ModSettings::Choice(g_damage), ModSettings::Choice(g_time)};
}

float VirusRate() { return RoomActs() ? VirusValues[g_room.virus] : Applies() ? VirusValues[ModSettings::Choice(g_virus)] : 1.0f; }
float BiteInfection() { return RoomActs() ? VirusValues[g_room.bite] : Applies() ? VirusValues[ModSettings::Choice(g_bite)] : 1.0f; }
float DamageTaken() { return RoomActs() ? DamageValues[g_room.damage] : Applies() ? DamageValues[ModSettings::Choice(g_damage)] : 1.0f; }
float TimePressure() { return RoomActs() ? TimeValues[g_room.time] : Applies() ? TimeValues[ModSettings::Choice(g_time)] : 1.0f; }
}
