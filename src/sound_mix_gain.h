// The player's volume levels as gains, and which buses are sound effects (src/sound_mix.cpp uses them): pure arithmetic and a table,
// tested without a disc (tests/sound_mix_test.cpp)
#pragma once

#include "ps2/sound.h"

namespace SoundMix
{
// The rows' levels run 0 to Steps; Steps is the game's own mix
constexpr int Steps = 10;

// A level's gain: a square law, as the runtime's master volume has it (the ear's). Steps gives exactly 1, which the runtime treats
// as no change at all, so a mix left at its defaults is the game's own bit for bit
inline float Gain(int level)
{
    const int clamped = level < 0 ? 0 : (level > Steps ? Steps : level);
    const float f = static_cast<float>(clamped) / Steps;
    return f * f;
}

// The sound effects' class: every bus but the music's, the voices' and the movies'. What each bus carries (src/tsnd.cpp PortBus, the ADX
// streams' buses) and the evidence for it: docs/sound-mix.md
inline bool IsEffect(Ps2::SoundBus bus)
{
    return bus != Ps2::SoundBus::Music && bus != Ps2::SoundBus::Voice && bus != Ps2::SoundBus::Movies;
}

// The gain of a bus that has a row of its own and sits in a class with a row too (the effects' buses: menus, common sounds, weapons,
// enemies, room sounds): the two levels multiplied, so the class row moves them all and each bus's row still moves its own
inline float Compose(int busLevel, int classLevel) { return Gain(busLevel) * Gain(classLevel); }
}
