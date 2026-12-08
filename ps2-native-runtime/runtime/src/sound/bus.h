// The player's buses (ps2/sound.h SoundBus) as the mixing code sees them: each bus's gain, and its meter. Gains are 16 bit
// fixed point (0x8000 is 1, which leaves a sample as the game made it); the meter is only filled once it's switched on, and its
// functions are called with the sound lock held
#pragma once

#include "ps2/sound.h"

namespace Ps2::Bus
{
constexpr s32 Unity = 0x8000;
constexpr u32 Count = static_cast<u32>(SoundBus::Count);
s32 Gain(SoundBus bus);
bool MeterOn();
void Meter(SoundBus bus, s32 left, s32 right);
// The IPU decoded a picture (a movie is playing: the game's streams carry its sound), and whether one did lately: the streams
// play on the Movies bus then, whatever bus the game's own sounds give them
void NoteMovie();
bool MovieActive();
}
