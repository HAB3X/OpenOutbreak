// The content packs: extra content the player has put in the launcher's Packs folder (beside the games' settings folders), each
// a button in Game settings, Off or On. The RE4 pack (what the player's own Resident Evil 4 disc gives the game, src/re4_pack.h)
// is the folder named re4; any other folder is a texture pack (PCSX2's replacement pictures, named by the texture's hash) the
// renderer lays over the game's own. A choice takes effect the next time the game starts: the packs are read as it starts.
#pragma once

#include <string>

namespace Packs
{
// The buttons, one per pack folder found (before Mods::Install collects the rows)
void AddSettings();
// The settings folder is known, as the game starts: the choices saved are read, and the texture packs that are on are listed in
// the settings folder's textures.txt for the renderer
void Prepare(const char* settingsDir);
// Whether the pack named is on (true for none: a pack the player never switched is on only if it is the RE4 pack)
bool On(const std::string& name);
}
