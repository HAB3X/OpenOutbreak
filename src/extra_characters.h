// The extra characters on the character select (File 1). Its select already has a place for them (the wheel's ninth slot): it lists every NPC
// whose bit is set in a 128-bit mask in the save block, and a chosen NPC plays as the character named by the first stat byte of its entry in the
// game's table (its abilities and moves) wearing the NPC's model. A row of the PC settings (Gameplay: Extra characters) sets all 90 bits in the
// mask while the game is in single play, so those NPCs appear on the select. File 2's select tick does not read the mask, so the row is only
// offered in File 1. docs/research/characters-on-disc.md has the table and the evidence.
#pragma once

namespace ExtraCharacters
{
// The row in the PC settings, before the game starts, when `game` ("file1" or "file2") has the place for it
void AddSettings(const char* game);
// Once a game frame: the chosen NPCs' bits set in the save block's mask
void Frame();
}
