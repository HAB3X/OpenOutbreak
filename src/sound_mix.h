// The player's own mix of the game's sound (the Audio tab): the voices' and the menus' sounds each get a volume of their own beside
// the game's Music and Effects, applied by the runtime's buses (ps2/sound.h SoundBus). Both start at full, which is the game's own mix
#pragma once

namespace SoundMix
{
// Adds the rows; before the game starts, after NativeSettings::Use (they sit under its volume rows)
void Use();
// Each frame: the Speakers row (Stereo, or Surround 5.1 where the device has the speakers) is passed to the runtime
void Frame();
}
