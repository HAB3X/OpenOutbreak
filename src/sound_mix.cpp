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

// The Speakers row: stereo is the game's own two channels (and what the Original gate holds the row at)
const char* const Speakers[] = {"Stereo", "Surround 5.1", nullptr};
constexpr int Surround = 1;
int g_speakers = -1;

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
    ModSettings::AddKept({"Sound", nullptr, "Music level", "The music alone, after Music volume; 10 is the game's mix", c, Steps, nullptr,
                          WriteBus<SoundBus::Music>});
    ModSettings::AddKept({"Sound", nullptr, "Voice volume", "Spoken lines and cries; 10 is the game's mix", c, Steps, nullptr,
                          WriteBus<SoundBus::Voice>});
    ModSettings::AddKept({"Sound", nullptr, "Effects level", "All sound effects together; 10 is the game's mix", c, Steps, nullptr,
                          WriteEffects});
    ModSettings::AddKept({"Sound", nullptr, "Menu sounds", "Menu clicks and chimes; 10 is the game's mix", c, Steps, nullptr,
                          WriteBus<SoundBus::Ui>});
    ModSettings::AddKept({"Sound", nullptr, "Movie volume", "Movie sound; 10 is the game's mix", c, Steps, nullptr,
                          WriteBus<SoundBus::Movies>});
    ModSettings::AddKept({"Sound", nullptr, "Weapon volume", "Gunfire and reloads; 10 is the game's mix", c, Steps, nullptr,
                          WriteBus<SoundBus::Weapons>});
    ModSettings::AddKept({"Sound", nullptr, "Enemy volume", "Enemy sounds; 10 is the game's mix", c, Steps, nullptr,
                          WriteBus<SoundBus::Enemies>});
    ModSettings::AddKept({"Sound", nullptr, "Ambience volume", "Room sounds; 10 is the game's mix", c, Steps, nullptr,
                          WriteBus<SoundBus::Ambience>});
    // Not a kept row: surround changes how the mix is played, so a Classic scenario plays in stereo (Frame below)
    g_speakers = ModSettings::Add({"Sound", nullptr, "Speakers", "Surround needs 5.1 speakers; without them it stays stereo",
                                   Speakers, 0});
}

void Frame()
{
    // Asked every frame because the row's value changes without the row being touched (the Original gate going on and off);
    // the runtime does nothing when the answer is the same as last time
    Ps2::SoundSetSurround(g_speakers >= 0 && ModSettings::Choice(g_speakers) == Surround);
}
}
