// Resident Evil 4's sound effects in Outbreak: a sound of RE4's own banks (the RE4 pack's sound/ folder: src/re4_pack.h, written
// by tools/guest/re4_sound.py from the player's disc) played as RE4's driver plays it, mixed into the game's sound output by the
// runtime's host-side mixer (ps2/sound.h's SoundAddMixer).
//
// A bank is a .snd file and one of its blocks (the number RE4's SndCall takes: r202.snd has blocks 5 and 6, pl00.snd block 1,
// core.snd block 0, emNN.snd an enemy's). A sound is the block's SIT entry `number`: its note (an HD program and a key) picks the
// program's tone for the key and the tone's sample, a PS-ADPCM VAG played at its rate, raised or lowered from its root key to the
// key. Its volume is the SIT's, the tone's and the sample's (each of 127) times the caller's; its pan the SIT's, or with a place,
// from where it is against the listener. tools/guest/re4_sound.py has where each piece of the file was read.
//
// RE4's driver's own rules on top: the SIT's random pitch (Snd_get_rnd_pitch, in cents), the sample's ADSR envelope (the SPU's,
// at 48 kHz: a sound plays until its VAG ends, released by Stop), and with a place, the room's distance curve (its STB: the
// pack's sound/rNNN.stb, the bank's `table`) on the SIT's curve, from the listener. Not done: the pitch and filter curves,
// reverb.
#pragma once

#include <cstdint>

namespace Re4Sound
{
struct Bank
{
    const char* file;     // the .snd file's name in the pack's sound/ folder ("r202.snd")
    int block;            // its block
    const char* table = nullptr;  // the room sound table (STB) whose distance curves it's heard by ("r202.stb"), or none
};

// Plays the sound (`position` the room's x, y, z in Outbreak's centimetres, or null for none); its ID (0 when it can't be played:
// no pack, no such bank or sound)
uint32_t Play(const Bank& bank, uint16_t number, const float* position = nullptr, float volume = 1.0f);
// Released (its envelope's release, as RE4's driver keys a voice off)
void Stop(uint32_t id);
bool Playing(uint32_t id);
// Where the sounds are heard from: a place and a facing (radians, 0 facing +z), for the sounds with a place's pan
void Listener(float x, float y, float z, float facing);
}
