// The player's volumes of the game's sound classes and buses (sound_mix.h)
#include "sound_mix.h"

#include "mod_settings.h"
#include "ps2/sound.h"
#include "sound_mix_gain.h"

#include <array>
#include <string>
#include <vector>

namespace SoundMix
{
namespace
{
using Ps2::SoundBus;

// "0" to "10", made once
struct Levels
{
    std::vector<std::string> text;
    std::vector<const char*> choices;
    Levels()
    {
        for (int v = 0; v <= Steps; v++)
        {
            text.push_back(std::to_string(v));
        }
        for (const std::string& t : text)
        {
            choices.push_back(t.c_str());
        }
        choices.push_back(nullptr);
    }
};

// The levels as the rows have them (all at the game's mix to start with)
std::array<int, static_cast<size_t>(SoundBus::Count)> g_busLevel = {Steps, Steps, Steps, Steps, Steps, Steps, Steps, Steps};
int g_effectsLevel = Steps;

void Apply(SoundBus bus)
{
    const int own = g_busLevel[static_cast<size_t>(bus)];
    Ps2::SoundSetBusGain(bus, Compose(own, IsEffect(bus) ? g_effectsLevel : Steps));
}

template <SoundBus Bus>
void WriteBus(int level)
{
    g_busLevel[static_cast<size_t>(Bus)] = level;
    Apply(Bus);
}

void WriteEffects(int level)
{
    g_effectsLevel = level;
    for (size_t b = 0; b < g_busLevel.size(); b++)
    {
        if (IsEffect(static_cast<SoundBus>(b)))
        {
            Apply(static_cast<SoundBus>(b));
        }
    }
}
}

void Use()
{
    static const Levels levels;
    const char* const* const c = levels.choices.data();
    // The three classes: Music level (the music stream), Voice volume (the spoken lines) and Effects level (all the other sounds,
    // each of whose own rows below still works inside it)
    ModSettings::Add({"Sound", nullptr, "Music level", "The music alone, after Music volume; 10 is the game's mix", c, Steps, nullptr,
                      WriteBus<SoundBus::Music>});
    ModSettings::Add({"Sound", nullptr, "Voice volume", "Spoken lines and cries; 10 is the game's mix", c, Steps, nullptr,
                      WriteBus<SoundBus::Voice>});
    ModSettings::Add({"Sound", nullptr, "Effects level", "All sound effects together; 10 is the game's mix", c, Steps, nullptr,
                      WriteEffects});
    ModSettings::Add({"Sound", nullptr, "Menu sounds", "Menu clicks and chimes; 10 is the game's mix", c, Steps, nullptr,
                      WriteBus<SoundBus::Ui>});
    ModSettings::Add({"Sound", nullptr, "Movie volume", "Movie sound; 10 is the game's mix", c, Steps, nullptr,
                      WriteBus<SoundBus::Movies>});
    ModSettings::Add({"Sound", nullptr, "Weapon volume", "Gunfire and reloads; 10 is the game's mix", c, Steps, nullptr,
                      WriteBus<SoundBus::Weapons>});
    ModSettings::Add({"Sound", nullptr, "Enemy volume", "Enemy sounds; 10 is the game's mix", c, Steps, nullptr,
                      WriteBus<SoundBus::Enemies>});
    ModSettings::Add({"Sound", nullptr, "Ambience volume", "Room sounds; 10 is the game's mix", c, Steps, nullptr,
                      WriteBus<SoundBus::Ambience>});
}
}
