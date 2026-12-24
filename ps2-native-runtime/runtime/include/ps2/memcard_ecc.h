// A memory card page's ECC, as the card driver makes it (mc2_s1 3020's 0x2AEC): three bytes for each 128 bytes of data, kept in the
// page's spare area. Shared by the driver's high-level stand-in (runtime/src/iop/mc2.cpp) and by code that builds a card image.
#pragma once

#include <cstdint>

namespace Ps2
{
// A column parity byte (each bit the parity of some of a byte's bits: 0x55, 0x33, 0x0F, -, 0xAA, 0xCC, 0xF0, all; the driver's table
// at 0x34E4)
inline uint8_t MemcardColumnParity(uint8_t b)
{
    static const uint8_t masks[8] = {0x55, 0x33, 0x0F, 0x00, 0xAA, 0xCC, 0xF0, 0xFF};
    uint8_t v = 0;
    for (int bit = 0; bit < 8; bit++)
    {
        v |= static_cast<uint8_t>((__builtin_popcount(b & masks[bit]) & 1) << bit);
    }
    return v;
}

// The ECC of `size` bytes (a multiple of 128): the column parity and two line parities of each 128
inline void MemcardEcc(const uint8_t* data, uint32_t size, uint8_t* ecc)
{
    for (uint32_t chunk = 0; chunk < size; chunk += 128, ecc += 3)
    {
        uint8_t column = 0, line0 = 0, line1 = 0;
        for (uint32_t i = 0; i < 128; i++)
        {
            uint8_t p = MemcardColumnParity(data[chunk + i]);
            column ^= p;
            if (p & 0x80)
            {
                line0 ^= static_cast<uint8_t>(~i);
                line1 ^= static_cast<uint8_t>(i);
            }
        }
        ecc[0] = ~column & 0x77;
        ecc[1] = ~line0 & 0x7F;
        ecc[2] = ~line1 & 0x7F;
    }
}
}
