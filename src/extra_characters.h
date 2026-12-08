// The extra characters on the character select (both games). The select already has a place for them (the wheel's ninth slot): it lists every
// NPC whose bit is set in a 128-bit mask in the save block, and a chosen NPC plays as the character named by the first stat byte of its entry in
// the game's table (its abilities and moves) wearing the NPC's model. The game sets those bits from the collection (40 NPCs, File 2) and a title
// button code (28 more); 25 entries nothing sets. A row of the PC settings (Gameplay: Extra characters) sets bits in the mask while the game is in
// single play, so those NPCs appear on the select. docs/research/characters-on-disc.md has the table and the evidence.
#pragma once

namespace ExtraCharacters
{
// The row in the PC settings, before the game starts; `game` is "file1" or "file2" (the mask's place and size differ)
void AddSettings(const char* game);
// Once a game frame: the chosen NPCs' bits set in the save block's mask
void Frame();
}
