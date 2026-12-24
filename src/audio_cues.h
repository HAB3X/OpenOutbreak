// Audio cues for players who can't see the screen well: a short tone from the side a door or a thing to pick up is on, faster and
// louder the nearer it is. Doors (to another room, exits and the doors that open in a room) have a low single tone, things to take
// a high double one. Read each game frame from the room's trigger areas (docs/research/rdt-format.md), the player's place and facing;
// single play, while the game is played (not in menus or cutscenes). Each is a switch of the Audio tab, off at first
#pragma once

#include "partner_ai.h"
#include "ps2/recomp.h"

namespace AudioCues
{
// The rows (before the game starts)
void Use();
// Each game frame, after the game's own work: areaList is the word holding the room's first trigger area (File 1 0x23BD90), or 0 to take
// it from the CPU's gp register as File 2 has it (gp - 25000)
void Frame(Ps2Cpu* c, const PartnerAi::Layout& game, uint32_t areaList);
}
