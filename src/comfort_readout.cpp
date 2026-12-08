// The scenario's time and the virus gauge in numbers, drawn in play (item 33): the gauge is a bar in File 1 and a hard to read
// meter in File 2; this adds its percentage, and the clock the game keeps but never shows
#include "comfort.h"
#include "comfort_features.h"

#include "controls.h"
#include "hud.h"
#include "mod_settings.h"

#include <cstdio>

namespace Comfort
{
namespace
{
int g_timeRow = -1, g_gaugeRow = -1;
const char* const OffOn[] = {"Off", "On", nullptr};

// GameState's play time: hours, minutes, seconds, then frames of 60 a second
constexpr uint32_t TimeHours = 0x30, TimeMinutes = 0x31, TimeSeconds = 0x32;

// The box and its text: the small solid box the game's own windows use, at the picture's top left, one line high
constexpr int BoxTop = 6, BoxHeight = 24, Pad = 8, Letter = 10;

// The player's record: the first of the characters in single play, else the one the game numbers as the player
uint32_t PlayerRecord()
{
    const Cheats::Layout& cheats = *Game().characters;
    const uint32_t number = cheats.playerNumber != 0 ? rd8(cheats.playerNumber) : 0;
    return cheats.characters + (number & 7) * cheats.characterSize;
}

// The virus gauge as a whole percentage (0 to 100), or -1 when there is no character to read
int GaugePercent()
{
    const Cheats::Layout& cheats = *Game().characters;
    const uint32_t record = PlayerRecord();
    if (rd16(record + cheats.field.hpMax) == 0)
    {
        return -1;
    }
    const uint32_t maximum = rd32(cheats.gaugeMaxima + 4u * (rd8(record + cheats.field.characterType) & 7));
    if (maximum == 0)
    {
        return -1;
    }
    const uint64_t percent = static_cast<uint64_t>(rd32(record + cheats.field.gauge)) * 100 / maximum;
    return percent > 100 ? 100 : static_cast<int>(percent);
}

void Draw(Ps2Cpu* c)
{
    const bool time = g_timeRow >= 0 && ModSettings::Choice(g_timeRow) != 0;
    const bool gauge = g_gaugeRow >= 0 && ModSettings::Choice(g_gaugeRow) != 0;
    if ((!time && !gauge) || !BiohazardControls::InPlay())
    {
        return;
    }
    const int percent = gauge ? GaugePercent() : -1;
    std::string text;
    char part[32];
    if (time)
    {
        const uint32_t state = Game().gameState;
        std::snprintf(part, sizeof(part), "%u:%02u:%02u", rd8(state + TimeHours), rd8(state + TimeMinutes), rd8(state + TimeSeconds));
        text = part;
    }
    if (percent >= 0)
    {
        std::snprintf(part, sizeof(part), "%sVIRUS %d%%", text.empty() ? "" : "  ", percent);
        text += part;
    }
    if (text.empty())
    {
        return;
    }
    const int width = static_cast<int>(text.size()) * Letter + 2 * Pad;
    Hud::Box(c, 6, BoxTop, 6 + width, BoxTop + BoxHeight, Hud::Rgb(8, 14, 32, 0x50));
    // the virus text goes amber and then red as the gauge fills, as the game's own gauge does
    const uint32_t colour = percent >= 75 ? Hud::Rgb(255, 90, 80) : percent >= 50 ? Hud::Rgb(255, 200, 80) : Hud::Rgb(110, 235, 130);
    Hud::Text(c, 6 + Pad, BoxTop + 4, colour, text);
}
}

void ReadoutAddSettings()
{
    g_timeRow = ModSettings::Add({"Comfort", "Seeing things", "Scenario time on screen",
                                  "Shows how long the scenario has run, in hours, minutes and seconds, at the top left", OffOn, 0});
    g_gaugeRow = ModSettings::Add({"Comfort", "Seeing things", "Virus gauge as a percent",
                                   "Shows how full your virus gauge is as a number, at the top left", OffOn, 0});
    Hud::Add(Draw);
}
}
