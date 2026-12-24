// IVF files (ps2/movie.h IvfReader): the simplest holder of AV1 video. Little-endian throughout.
//   header, 32 bytes: "DKIF", version (2 bytes), header length (2), codec "AV01", width (2), height (2), rate (4),
//                     scale (4), frame count (4), unused (4)
//   each frame:       its size (4), its time stamp (8), then that many bytes
#include "ps2/movie.h"

#include <cstring>

namespace Ps2::Movie
{
namespace
{
constexpr long HeaderBytes = 32;
// No real frame of a 512 x 448 movie is near this; a bigger size means a damaged file, not a picture to make room for
constexpr uint32_t MostFrameBytes = 16u << 20;

uint32_t Get16(const uint8_t* p) { return p[0] | p[1] << 8; }
uint32_t Get32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24; }
}

bool IvfReader::Open(const Info& info, std::string& why)
{
    Close();
    m_file = std::fopen(info.path.c_str(), "rb");
    if (m_file == nullptr)
    {
        why = info.path + " can't be opened";
        return false;
    }
    uint8_t header[HeaderBytes];
    if (std::fread(header, 1, sizeof header, m_file) != sizeof header || std::memcmp(header, "DKIF", 4) != 0 ||
        Get16(header + 6) != HeaderBytes)
    {
        why = info.path + " is not an IVF file";
    }
    else if (std::memcmp(header + 8, "AV01", 4) != 0)
    {
        why = info.path + " does not hold AV1 video";
    }
    else if (Get16(header + 12) != info.width || Get16(header + 14) != info.height)
    {
        // The game's picture memory was sized from the list: a file of another size would be drawn wrong
        why = info.path + " is " + std::to_string(Get16(header + 12)) + " x " + std::to_string(Get16(header + 14)) +
              " and the list says " + std::to_string(info.width) + " x " + std::to_string(info.height);
    }
    else
    {
        return true;
    }
    Close();
    return false;
}

void IvfReader::Close()
{
    if (m_file != nullptr)
    {
        std::fclose(m_file);
        m_file = nullptr;
    }
}

bool IvfReader::Next(std::vector<uint8_t>& frame, std::string& why)
{
    uint8_t header[12];
    const size_t got = std::fread(header, 1, sizeof header, m_file);
    if (got == 0)
    {
        // The clean end of the file: no error
        return false;
    }
    const uint32_t size = Get32(header);
    if (got != sizeof header || size == 0 || size > MostFrameBytes)
    {
        why = "the movie file is cut short or damaged (a frame header)";
        return false;
    }
    frame.resize(size);
    if (std::fread(frame.data(), 1, size, m_file) != size)
    {
        why = "the movie file is cut short (a frame's data)";
        return false;
    }
    return true;
}

void IvfReader::Rewind() { std::fseek(m_file, HeaderBytes, SEEK_SET); }
}
