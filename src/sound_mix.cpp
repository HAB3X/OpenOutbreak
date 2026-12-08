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

void WriteVoice(int v) { Ps2::SoundSetBusGain(Ps2::SoundBus::Voice, Gain(v)); }
void WriteInterface(int v) { Ps2::SoundSetBusGain(Ps2::SoundBus::Ui, Gain(v)); }
}

void Use()
{
    static const Levels levels;
    ModSettings::Add({"Sound", "Volume", "Voice volume", "The spoken lines and the characters' cries, 0 to 10 (10 is the game's own mix)",
                      levels.choices.data(), Steps, nullptr, WriteVoice});
    ModSettings::Add({"Sound", nullptr, "Menu sounds", "The menus' clicks and chimes, 0 to 10 (10 is the game's own mix)",
                      levels.choices.data(), Steps, nullptr, WriteInterface});
}
}
