// A decoded picture in the game's layout (ps2/movie.h WriteMacroblocks).
//
// Sofdec hands the game each picture as the PS2's picture chip (the IPU) made it: one 16 x 16 block of RGBA at a time, 1024
// bytes each, the blocks of the left column first from the top down, then the next column. The game's upload packet sends
// each block to the screen memory by that order (the decompiled point_movie_upload_at_frame), so a converted picture laid
// out the same way needs no change to the game's drawing
#include "ps2/movie.h"

#include "../ipu/colour.h"

#include <algorithm>

namespace Ps2::Movie
{
namespace
{
constexpr uint32_t BlockSide = 16;
constexpr size_t BlockBytes = 1024;
}

size_t MacroblockBytes(uint32_t width, uint32_t height)
{
    return static_cast<size_t>(width / BlockSide) * (height / BlockSide) * BlockBytes;
}

void WriteMacroblocks(const Picture& picture, uint8_t* out)
{
    const uint32_t columns = picture.width / BlockSide, rows = picture.height / BlockSide;
    const uint32_t chromaWidth = picture.width / 2;
    for (uint32_t column = 0; column < columns; column++)
    {
        for (uint32_t row = 0; row < rows; row++)
        {
            // The block's samples gathered as the IPU takes them: 16 rows of 16 brightness samples, then 8 rows of 8 for
            // each of the two colour planes
            Ipu::Raw8 block;
            for (uint32_t y = 0; y < BlockSide; y++)
            {
                const uint8_t* from = picture.y.data() + (row * BlockSide + y) * picture.width + column * BlockSide;
                std::copy(from, from + BlockSide, block.y + y * BlockSide);
            }
            for (uint32_t y = 0; y < BlockSide / 2; y++)
            {
                const size_t at = (row * (BlockSide / 2) + y) * chromaWidth + column * (BlockSide / 2);
                std::copy(picture.cb.data() + at, picture.cb.data() + at + BlockSide / 2, block.cb + y * (BlockSide / 2));
                std::copy(picture.cr.data() + at, picture.cr.data() + at + BlockSide / 2, block.cr + y * (BlockSide / 2));
            }
            // The IPU's own colour arithmetic, with no transparency thresholds: every pixel opaque (alpha 0x80)
            Ipu::YcbcrToRgb32(block, {}, false, out + (static_cast<size_t>(column) * rows + row) * BlockBytes);
        }
    }
}
}
