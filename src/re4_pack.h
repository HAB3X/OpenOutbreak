// The RE4 pack: what the player's own Resident Evil 4 disc gives the game, read from it at build time (tools/guest) into a
// folder on their machine and read from there by the runtime's RE4 pieces (nothing of RE4 is in the repository or the patch).
// Each piece keeps its data in its own subfolder: em10/ (the Ganado: src/re4_enemies.h), sound/ (the sound banks).
#pragma once

#include <filesystem>

namespace Re4Pack
{
// The pack's folder ($BH_RE4_PACK for now), empty when there is none
std::filesystem::path Folder();
}
