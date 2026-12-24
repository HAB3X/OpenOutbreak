// A PS2 memory card's image read and built: the file system libmc2 keeps on the card (on the EE, inside both games), so the saves on
// a card can be taken out as plain files and put back. The image is the runtime's and PCSX2's: 16384 pages of 528 bytes (512 of data,
// then the spare area with the page's ECC). No game or runtime code is needed: this is the format only.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace SaveCard
{
constexpr size_t ImageBytes = 528 * 16384;

// A directory entry's time, as the card keeps it: unused, second, minute, hour, day, month, year (two bytes, low first)
using Time = std::array<uint8_t, 8>;

struct File
{
    std::string name; // at most 31 bytes
    uint16_t mode = 0x8497;
    Time created{}, modified{};
    std::vector<uint8_t> data;
    bool operator==(const File&) const = default;
};

// A save: a folder in the card's root (the game's own, "BISLPM-65428"...) and the files in it
struct Folder
{
    std::string name;
    uint16_t mode = 0x8427;
    Time created{}, modified{};
    std::vector<File> files;
    bool operator==(const Folder&) const = default;
};

struct Card
{
    bool formatted = false; // false: a blank card (every byte FF), which the game formats itself
    Time formatTime{};      // the root directory's time
    std::vector<Folder> folders;
    bool operator==(const Card&) const = default;
};

// The card in an image. False with the reason when the image is not a card this code reads fully (another size, a damaged file
// system, a file outside a save folder, a folder in a folder): nothing is guessed
bool Read(const std::vector<uint8_t>& image, Card& card, std::string& why);
// An image of the card, laid out as libmc2 formats and fills one. False with the reason when it does not fit or a name is too long
bool Build(const Card& card, std::vector<uint8_t>& image, std::string& why);
}
