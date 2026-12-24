// The player's volumes of the voices and the menus' sounds (sound_mix.h)
#include "sound_mix.h"

#include "mod_settings.h"
#include "ps2/sound.h"

#include <array>
#include <string>
#include <vector>

namespace SoundMix
{
namespace
{
constexpr int Steps = 10;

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

// A level's gain: a square law, as the runtime's master volume has it (the ear's)
float Gain(int level)
{
    const float f = static_cast<float>(level) / Steps;
    return f * f;
}

void Write(Ps2::SoundBus bus, int level) { Ps2::SoundSetBusGain(bus, Gain(level)); }
void WriteVoice(int v) { Write(Ps2::SoundBus::Voice, v); }
void WriteInterface(int v) { Write(Ps2::SoundBus::Ui, v); }
void WriteMovies(int v) { Write(Ps2::SoundBus::Movies, v); }
void WriteWeapons(int v) { Write(Ps2::SoundBus::Weapons, v); }
void WriteEnemies(int v) { Write(Ps2::SoundBus::Enemies, v); }
void WriteAmbience(int v) { Write(Ps2::SoundBus::Ambience, v); }

// The Speakers row: stereo is the game's own two channels (and what the Original gate holds the row at)
const char* const Speakers[] = {"Stereo", "Surround 5.1", nullptr};
constexpr int Surround = 1;
int g_speakers = -1;
}

void Use()
{
    static const Levels levels;
    ModSettings::AddKept({"Sound", nullptr, "Voice volume", "Spoken lines and cries; 10 is the game's mix",
                          levels.choices.data(), Steps, nullptr, WriteVoice});
    ModSettings::AddKept({"Sound", nullptr, "Menu sounds", "Menu clicks and chimes; 10 is the game's mix",
                          levels.choices.data(), Steps, nullptr, WriteInterface});
    ModSettings::AddKept({"Sound", nullptr, "Movie volume", "Movie sound; 10 is the game's mix",
                          levels.choices.data(), Steps, nullptr, WriteMovies});
    ModSettings::AddKept({"Sound", nullptr, "Weapon volume", "Gunfire and reloads; 10 is the game's mix",
                          levels.choices.data(), Steps, nullptr, WriteWeapons});
    ModSettings::AddKept({"Sound", nullptr, "Enemy volume", "Enemy sounds; 10 is the game's mix",
                          levels.choices.data(), Steps, nullptr, WriteEnemies});
    ModSettings::AddKept({"Sound", nullptr, "Ambience volume", "Room sounds; 10 is the game's mix",
                          levels.choices.data(), Steps, nullptr, WriteAmbience});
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
