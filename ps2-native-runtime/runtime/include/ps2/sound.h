// The sound side of the IOP, for a game's own sound driver (an RPC server registered with ps2/iop.h): the SPU2
// (runtime/src/sound/spu2.cpp) driven the way Sony's libsd drives it, the IOP's hardware timer in the SPU2's own time, and the
// disc for the driver's reads. The SPU2's output is played through SDL3 at 48 kHz (and written to a WAV file with
// --audio-dump).
//
// Threads: the SPU2 and whatever a driver keeps belong to whoever holds the sound lock. The runtime holds it while it makes
// samples (on SDL's audio thread, or a thread of its own when nothing plays) and while it runs the timer's function; a server
// takes it (SoundLock) for each call it answers. Every function here but SoundLock and the disc's is called with it held
#pragma once

#include "ps2/recomp.h"

#include <functional>
#include <mutex>
#include <string>

namespace Ps2
{
std::unique_lock<std::recursive_mutex> SoundLock();

// The player's mix: what a game plays is sent to one of eight buses, each with a volume of the player's (0 to 1; 1 leaves the
// game's own mix as it was, bit for bit). A synthesizer port's voices (Hsyn::SetPortBus) and an ADX stream's channels
// (SoundSetStreamBus, by the stream's number in the order the game made them) are the sources. Any thread, live
enum class SoundBus : u8
{
    Music,
    Effects,
    Voice,
    Ui,
    Movies,
    Weapons,
    Enemies,
    Ambience,
    Count,
};
void SoundSetBusGain(SoundBus bus, float gain);
float SoundBusGain(SoundBus bus);
void SoundSetStreamBus(s32 stream, SoundBus bus);
// The bus an SPU2 voice (core * 24 + voice) plays on from now: set when a driver keys it on
void SoundSetVoiceBus(s32 voice, SoundBus bus);
// What each bus has played since the meter was last read: its loudest sample and its root mean square, 16 bit scale (the meter
// only runs once SoundMeterEnable(true) was called; reading it clears it)
struct SoundBusLevel
{
    float peak;
    float rms;
};
void SoundMeterEnable(bool on);
SoundBusLevel SoundBusMeter(SoundBus bus);

// A movie's picture was just shown by something other than the IPU (a converted movie, ps2/movie.h): for the next second and
// a half the game's streams play on the Movies bus, as they do while the IPU decodes a disc's movie
void SoundNoteMovie();

// Surround output: with it on and a device that has 5.1 speakers, the two channels the game makes are played through a
// Dolby Surround style matrix (sound/surround.h): the fronts as they are, the centre from what the two share, the surrounds
// from what differs. Off (the start), or on a stereo device, the two channels play as made. Any thread
void SoundSetSurround(bool on);
bool SoundSurroundPlaying();

// The IOP's hardware timer for the driver's thread: the function runs every so many of the SPU2's samples (48,000 a second)
void SoundSetTimer(u32 samples, std::function<void()> tick);
// More timers of the same kind (another module's alarm): an ID to remove it by
int SoundAddTimer(u32 samples, std::function<void()> tick);
void SoundRemoveTimer(int id);

// A lockstep replay (a headless run of a scripted replay, whose time is the game's vertical blanks) has no thread making samples: they
// are made as the game's time passes (one blank's worth at each blank). A server that must wait for the sound's next tick or sample
// while it holds the sound lock makes them itself instead, a step at a time, until what it waits for has happened
bool SoundLockstep();
void SoundLockstepAdvance();

// Host-side voices mixed into the SPU2's 48 kHz output: the function adds `frames` frames of its own (left, right, 16 bit scale)
// into `stereo`, which holds the SPU2's samples of those frames, before they're clamped and played. It's called under the sound
// lock, as the samples are made (a few hundred frames at a time), so it must not wait for the game. An ID to remove it by
using SoundMixer = std::function<void(s32* stereo, u32 frames)>;
int SoundAddMixer(SoundMixer mix);
void SoundRemoveMixer(int id);

// libsd: its calls with their arguments (libsd.h's entries: a voice's parameter is (register << 8) | (voice << 1) | core, a
// core's is (register << 8) | core; addresses are bytes in the sound memory), done as LIBSD.IRX does them at the SPU2's
// registers. SdInit is sceSdInit(0)
void SdInit();
void SdSetParam(u16 entry, u16 value);
u16 SdGetParam(u16 entry);
void SdSetSwitch(u16 entry, u32 value);
u32 SdGetSwitch(u16 entry);
void SdSetAddr(u16 entry, u32 address);
u32 SdGetAddr(u16 entry);
void SdSetCoreAttr(u16 entry, u16 value);
// sceSdVoiceTrans's write (channel 0 or 1, mode 0): bytes into the sound memory at a byte address, done at once
void SdVoiceTransWrite(u32 address, const void* data, u32 size);
// sceSdBlockTrans's write in loop mode into a core's input (AutoDMA): the buffer (in the IOP's memory) played round a half at a
// time, the transfer's interrupt (sceSdSetTransIntrHandler's handler) as each half has been taken and the other one starts.
// Stop ends it and clears the input
void SdBlockTransLoop(s32 core, u32 iopAddress, u32 size, std::function<void(s32 core)> interrupt);
void SdBlockTransStop(s32 core);
// sceSdBlockTransStatus: the half being taken (bit 24) and the address it's taken from
u32 SdBlockTransStatus(s32 core);
// sceSdSetEffectAttr: a core's reverb, from its sceSdEffectAttr's mode (a preset 0-9 in the low byte; 0x100 asks for the work
// area cleared, 0x200 to clear it through DMA channel 1), depths, and the echo and delay presets' delay and feedback. The
// presets are the game's LIBSD.IRX's own tables (none: only the depths are set, and it's logged). Returns libsd's result
s32 SdSetEffectAttr(s32 core, u32 mode, u16 depthLeft, u16 depthRight, u32 delay, u32 feedback);
// sceSdGetEffectAttr: a core's reverb as sceSdSetEffectAttr left it (its preset, delay and feedback) and its depths' registers
struct SdEffectAttr
{
    u32 mode;
    u16 depthLeft;
    u16 depthRight;
    u32 delay;
    u32 feedback;
};
SdEffectAttr SdGetEffectAttr(s32 core);
// sceSdClearEffectWorkArea: a preset's work area zeroed below the core's end address (EEA)
s32 SdClearEffectWorkArea(s32 core, s32 channel, u32 mode);
// sceSdNote2Pitch: the pitch register's value playing a note (and fine tune, 1/128 of a semitone) of a sample recorded at a
// centre note (and fine tune) at 48 kHz. Its tables are the game's LIBSD.IRX's, taken from the module as it's loaded
u16 SdNote2Pitch(u16 centreNote, u16 centreFine, u16 note, s16 fine);

// The disc (any thread): a file by its path ("\\SFX.DAT" or "/SFX.DAT"), its first sector and size; sectors of 2048 bytes
bool DiscFind(const std::string& path, u32& lsn, u32& size);
bool DiscReadSectors(u32 lsn, u32 count, u8* out);
}

// libsd.h's entries
enum : unsigned short
{
    SD_VP_VOLL = 0x0000,
    SD_VP_VOLR = 0x0100,
    SD_VP_PITCH = 0x0200,
    SD_VP_ADSR1 = 0x0300,
    SD_VP_ADSR2 = 0x0400,
    SD_VP_ENVX = 0x0500,
    SD_VP_VOLXL = 0x0600,
    SD_VP_VOLXR = 0x0700,
    SD_P_MMIX = 0x0800,
    SD_P_MVOLL = 0x0980,
    SD_P_MVOLR = 0x0A80,
    SD_P_EVOLL = 0x0B80,
    SD_P_EVOLR = 0x0C80,
    SD_P_AVOLL = 0x0D80,
    SD_P_AVOLR = 0x0E80,
    SD_P_BVOLL = 0x0F80,
    SD_P_BVOLR = 0x1080,
    SD_S_PMON = 0x1300,
    SD_S_NON = 0x1400,
    SD_S_KON = 0x1500,
    SD_S_KOFF = 0x1600,
    SD_S_ENDX = 0x1700,
    SD_S_VMIXL = 0x1800,
    SD_S_VMIXEL = 0x1900,
    SD_S_VMIXR = 0x1A00,
    SD_S_VMIXER = 0x1B00,
    SD_A_ESA = 0x1C00,
    SD_A_EEA = 0x1D00,
    SD_A_TSA = 0x1E00,
    SD_A_IRQA = 0x1F00,
    SD_VA_SSA = 0x2040,
    SD_VA_LSAX = 0x2140,
    SD_VA_NAX = 0x2240,
    SD_C_EFFECT_ENABLE = 2,
    SD_C_IRQ_ENABLE = 4,
    SD_C_MUTE_ENABLE = 6,
    SD_C_NOISE_CLK = 8,
    SD_C_SPDIF_MODE = 10,
};
