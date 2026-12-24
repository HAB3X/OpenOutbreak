// A save as one plain file (".obsave"): everything one memory card held for the game (its save folders and their files, exactly as
// the game wrote them), with a check on every file and on the whole. A copy of the file is a whole backup. Written so that a crash,
// a full disk or a power cut can never damage the save that was there: the new bytes go to a temporary file beside it, are flushed
// to the disk, checked, and only then take the save's name in one step.
//
// The file, low byte first:
//   0  "OBSAVE\x1A\n"    8  version (1)    12  the game (1 File 1, 2 File 2)    16  when it was saved (seconds since 1970, 8 bytes)
//   24 1 when the card was formatted, then 3 zero bytes    28 the card's format time (8)    36 how many folders
//   each folder: name (32, zero padded), mode (2), zero (2), created (8), modified (8), how many files
//   each file:   name (32), mode (2), zero (2), created (8), modified (8), size, CRC-32 of its data, its data
//   last: CRC-32 of every byte before it
#pragma once

#include "save_card.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace SaveFile
{
constexpr const char* Extension = ".obsave";

struct Save
{
    uint32_t game = 0;
    int64_t savedAt = 0;
    SaveCard::Card card;
};

std::vector<uint8_t> Encode(const Save& save);
// False with the reason for anything but a whole, unchanged save file of this version
bool Decode(const std::vector<uint8_t>& bytes, Save& save, std::string& why);

bool Load(const std::filesystem::path& path, Save& save, std::string& why);
bool Store(const std::filesystem::path& path, const Save& save, std::string& why);

// A whole file read; false with the reason
bool ReadAll(const std::filesystem::path& path, std::vector<uint8_t>& bytes, std::string& why);
// The bytes as the file `path`, safely: written to "<path>.tmp", flushed to the disk, read back and compared, then renamed over
// `path` (one step: a reader sees the old file or the new one, never a part). On any failure `path` is as it was
bool WriteSafely(const std::filesystem::path& path, const std::vector<uint8_t>& bytes, std::string& why);
}
