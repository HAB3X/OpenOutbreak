// Leon S. Kennedy as a character of his own on File 1's character select, through the game's own special characters: the
// collection's unlockable NPCs (the table at 0x358F00, a 12-byte row each: its NPC number, the character type whose abilities
// it plays with, its stats, its size) are offered as the carousel's ninth figure once any is unlocked, an up/down list of their
// names under it (f_001c0180 the name of an entry). Leon is that list's entry 127, an unlock bit no NPC row reaches (the
// table's rows and the name table's 90 end well before it): set in the collection's mask (0x301D60 + 12, bit 127) only while
// the select screens are up, so the select's own list holds him and no save ever does.
// Chosen, he plays as character type 0 (Kevin's abilities) in costume 1, the slot his model is built into (tools/guest/
// re4_costumes.py's "leon-nojacket" in P00_01.nbd and EP00_01.nbd); the setup block's NPC number is left 0, so the game
// loads his model as a character's, not an NPC's. Off in the original game (MOD_OVERRIDE).
#pragma once

#include "ps2/recomp.h"

namespace Leon
{
// The select's step (the overlay's 0x545AB0: a0 the select's control block, a1 its state): his unlock bit kept while the
// character select is up, and the setup block made his when his entry is chosen
void SelectStep(Ps2Cpu* c, Ps2Function original);
// An NPC's name (0x1C0180: a0 the entry): "LEON" for his
void NpcName(Ps2Cpu* c, Ps2Function original);
}
