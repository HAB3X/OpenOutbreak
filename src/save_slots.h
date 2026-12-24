// The save files of one game and profile, in one folder: each "<name>.obsave" (save_file.h) is a save slot, as many as the player
// likes; "Backups" beside them holds dated copies; "imported.txt" records the one-time import of the memory card image the game
// used before. Also the two conversions the game needs to play from a slot: a slot's save laid out as a card image for the game's
// own memory card code, and that image's saves taken back out into the slot. Folders and times are given by the caller, so all of
// this runs (and is tested) without a game.
#pragma once

#include "save_file.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace SaveSlots
{
// The slots' names (the files' names without ".obsave"), in order. A folder that is not there has none
std::vector<std::string> List(const std::filesystem::path& folder);
std::filesystem::path Path(const std::filesystem::path& folder, const std::string& slot);
// A name no slot has yet: `base`, else "base 2", "base 3"...
std::string FreeName(const std::filesystem::path& folder, const std::string& base);

// A new slot holding a formatted, empty card
bool NewSlot(const std::filesystem::path& folder, const std::string& slot, uint32_t game, int64_t now, std::string& why);
// A slot's save as a card image file (written safely)
bool SlotToImage(const std::filesystem::path& slot, const std::filesystem::path& image, std::string& why);
// A card image's saves into a slot (written safely; not written at all when the slot already holds exactly them: `wrote` says).
// An image that does not read as a whole card leaves the slot as it was
bool ImageToSlot(const std::filesystem::path& image, const std::filesystem::path& slot, uint32_t game, int64_t now, bool& wrote,
                 std::string& why);

// A card image brought in as a new slot named from `base`; the image itself is only read
bool ImportCard(const std::filesystem::path& image, const std::filesystem::path& folder, const std::string& base, uint32_t game,
                int64_t now, std::string& slot, std::string& why);
// The same, once for a folder: after it has succeeded (or found no card, or a blank one) "imported.txt" says so and later calls do
// nothing. A card that could not be read is tried again next time
enum class Import { Imported, NothingToImport, DoneBefore, Failed };
Import ImportOnce(const std::filesystem::path& image, const std::filesystem::path& folder, uint32_t game, int64_t now, std::string& slot,
                  std::string& why);

// A dated copy of a slot in Backups ("<slot> 2026-12-24 20-11-42.obsave"), unless the newest copy is already the same; the oldest
// past `keep` are removed. `made` says whether a copy was made
bool BackUp(const std::filesystem::path& folder, const std::string& slot, int64_t now, size_t keep, bool& made, std::string& why);
// A slot's backups, oldest first
std::vector<std::filesystem::path> Backups(const std::filesystem::path& folder, const std::string& slot);
// The newest backup put back as the slot, the slot as it is backed up first (so putting back can itself be undone)
bool RestoreNewest(const std::filesystem::path& folder, const std::string& slot, int64_t now, std::string& restored, std::string& why);

// "2026-12-24 20-11-42" (local time)
std::string Stamp(int64_t now);
}
