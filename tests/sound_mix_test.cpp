// The sound levels' gains (src/sound_mix_gain.h): no disc needed
#include "sound_mix_gain.h"

#include <cstdio>

namespace
{
int g_failed = 0;

void Check(bool ok, const char* what)
{
    if (!ok)
    {
        std::printf("FAILED: %s\n", what);
        g_failed++;
    }
}
}

int main()
{
    using namespace SoundMix;
    // The game's own mix: full levels are exactly 1, so the runtime changes no sample
    Check(Gain(Steps) == 1.0f, "level 10 is exactly the game's mix");
    Check(Compose(Steps, Steps) == 1.0f, "a bus at 10 inside a class at 10 is exactly the game's mix");
    Check(Gain(0) == 0.0f && Compose(0, Steps) == 0.0f && Compose(Steps, 0) == 0.0f, "level 0 is silence, from the bus's row or the class's");
    // Each step is quieter than the one above, and a square law (half the level is a quarter of the gain)
    bool rising = true;
    for (int v = 1; v <= Steps; v++)
    {
        rising = rising && Gain(v) > Gain(v - 1);
    }
    Check(rising, "every level is louder than the one below");
    Check(Gain(5) == 0.25f, "level 5 is a quarter of the gain (a square law)");
    // The class row and the bus's row each move the bus's gain, and the order does not matter
    Check(Compose(5, Steps) == Gain(5) && Compose(Steps, 5) == Gain(5), "either row alone sets the gain");
    Check(Compose(5, 5) == Gain(5) * Gain(5) && Compose(3, 8) == Compose(8, 3), "both rows multiply");
    // Out of range levels hold at the ends
    Check(Gain(-3) == 0.0f && Gain(40) == 1.0f, "levels out of range are held to 0 and 10");
    // The classes: each bus is in exactly one of music, voice, movies and effects, and the effects' row reaches every other bus
    using Ps2::SoundBus;
    Check(!IsEffect(SoundBus::Music) && !IsEffect(SoundBus::Voice) && !IsEffect(SoundBus::Movies),
          "music, voices and movies are not sound effects");
    for (SoundBus bus : {SoundBus::Effects, SoundBus::Ui, SoundBus::Weapons, SoundBus::Enemies, SoundBus::Ambience})
    {
        Check(IsEffect(bus), "the menus', common, weapon, enemy and room sounds are sound effects");
    }
    Check(static_cast<int>(SoundBus::Count) == 8, "a new bus has been added: say which class it is in (IsEffect) and in tools/sound_mix_check.py");
    if (g_failed == 0)
    {
        std::printf("sound_mix_test: all passed\n");
    }
    return g_failed == 0 ? 0 : 1;
}
