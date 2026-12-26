// Leon S. Kennedy as a character of his own on File 1's character select, through the game's own special characters: the
// collection's unlockable NPCs (the table at 0x358F00, a 12-byte row each: its NPC number, the character type whose abilities
// it plays with, its stats, its size) are offered as the carousel's ninth figure once any is unlocked, an up/down list of their
// names under it (f_001c0180 the name of an entry). Leon is that list's entry 127, an unlock bit no NPC row reaches (the
// table's rows and the name table's 90 end well before it): set in the collection's mask (0x301D60 + 12, bit 127) only while
// the select screens are up, so the select's own list holds him and no save ever does.
// Chosen, he plays as character type 0 (Kevin's abilities) in costume 1, the slot his model is built into; the setup block's
// NPC number is left 0, so the game loads his model as a character's, not an NPC's. His model and his figure in the
// carousel's ninth slot are on the disc through his patch (tools/guest/re4_leon.py: built from the player's RE4 disc into the
// RE4 pack's folder). Off in the original game (MOD_OVERRIDE, and his patch isn't laid).
//
// HE IS OUT OF THE GAME FOR NOW. To bring him back, build with the CMake option OO_LEON on (cmake -DOO_LEON=ON): that is the one
// switch. With it off src/leon.cpp is not compiled, and each hook below is the game's own function and nothing more: his patch is
// never laid (a leon-file1.patch left in the RE4 pack's folder is not looked for) and he is never offered. File 1's hooks and
// config/file1.toml are the same either way.
#pragma once

#include "ps2/recomp.h"

#ifndef OO_LEON
#error "OO_LEON is not defined: CMakeLists.txt gives it to every file that includes leon.h (1 with Leon, 0 without)"
#endif

namespace Leon
{
#if OO_LEON
// His patch (Ps2GameInfo's patch): the RE4 pack's leon-file1.patch, when it's there and the game isn't the original. A
// given patch that moves the disc's files (a Studio build) moves the one his patch moves too, so his isn't laid over it: he's
// on when it carries his marker (the Studio's build made with him), off when it doesn't
const char* Patch(const char* const* given, int count);
// The select's step (the overlay's 0x545AB0: a0 the select's control block, a1 its state): his unlock bit kept while the
// character select is up, and the setup block made his when his entry is chosen
void SelectStep(Ps2Cpu* c, Ps2Function original);
// A character's motion started (0x55B6D0: a0 the record, a1 its bank's pointer, a2 the motion id, a3 the half): his RE4
// motion in place of Kevin's while he plays
void MotionStart(Ps2Cpu* c, Ps2Function original);
// A screen's pictures loaded (0x1D5500: a0 the table of where each is, a2 how many): his portrait added to the select's
void TexturesLoad(Ps2Cpu* c, Ps2Function original);
// A voice's stream started (CRI's ADXT_StartAfs, 0x1331D0: a0 the stream, a1 the partition, a2 its file): his line in place
// of Kevin's ad-lib while he plays
void VoiceStart(Ps2Cpu* c, Ps2Function original);
// An NPC's name (0x1C0180: a0 the entry): "LEON" for his
void NpcName(Ps2Cpu* c, Ps2Function original);
// Each game frame: type 0's status screen name label (KEVIN) pointed at his (LEON, his patch's) while he's the one playing
// (the setup block's type 0 in costume 1, his slot), back at KEVIN otherwise
void Frame();
// Whether he is the character picked: the setup block the select filled is his (type 0 in costume 1 with his patch laid). True
// from his choice on the select through the scenario played. The Classic (PS2) row is not offered then (src/original.h)
bool Chosen();
// A string drawn (the text function's a0 the string): while his entry is chosen, his card's lines for the special
// characters' card's ("NPC", "Age: ?"...); then `next`
void Text(Ps2Cpu* c, Ps2Function next);
#else
inline const char* Patch(const char* const*, int) { return nullptr; }
inline void SelectStep(Ps2Cpu* c, Ps2Function original) { original(c); }
inline void MotionStart(Ps2Cpu* c, Ps2Function original) { original(c); }
inline void TexturesLoad(Ps2Cpu* c, Ps2Function original) { original(c); }
inline void VoiceStart(Ps2Cpu* c, Ps2Function original) { original(c); }
inline void NpcName(Ps2Cpu* c, Ps2Function original) { original(c); }
inline void Frame() {}
inline bool Chosen() { return false; }
inline void Text(Ps2Cpu* c, Ps2Function next) { next(c); }
#endif
}
