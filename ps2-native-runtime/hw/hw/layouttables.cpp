// GS memory's layout tables for the GPU devices (gpudevice.h), made from the software GS's own functions (gs/gsmemory.cpp). In
// a file of its own so a test can make the same tables HwGs gives a device without the rest of HwGs.
#include "gpudevice.h"

#include <algorithm>
#include <cstdio>

namespace NativeGraphics
{
// A layout's family (0 32 bit, 1 16, 2 16S, 3 8, 4 4) and whether it's a Z format's (its blocks XOR 0x18)
void LayoutOf(u32 psm, u32* family, bool* xorZ)
{
    *xorZ = false;
    switch (psm)
    {
    case Gs::PSMZ32:
    case Gs::PSMZ24:
        *xorZ = true;
        *family = 0;
        break;
    case Gs::PSMCT16:
        *family = 1;
        break;
    case Gs::PSMZ16:
        *xorZ = true;
        *family = 1;
        break;
    case Gs::PSMCT16S:
        *family = 2;
        break;
    case Gs::PSMZ16S:
        *xorZ = true;
        *family = 2;
        break;
    case Gs::PSMT8:
        *family = 3;
        break;
    case Gs::PSMT4:
        *family = 4;
        break;
    default:
        *family = 0;
        break;
    }
}

// The tables, from the software GS's own layouts (a page at block 0)
LayoutTables MakeLayoutTables()
{
    LayoutTables tables;
    for (u32 f = 0; f < 5; f++)
    {
        const FamilyInfo& info = Families[f];
        u32 units = info.unitsPerBlock * 32;
        std::vector<u32>& forward = tables.forward[f];
        std::vector<u32>& inverse = tables.inverse[f];
        forward.assign(info.pageWidth * info.pageHeight, 0);
        inverse.assign(units, 0xFFFFFFFFu);
        for (u32 y = 0; y < info.pageHeight; y++)
        {
            for (u32 x = 0; x < info.pageWidth; x++)
            {
                u32 a = 0;
                switch (f)
                {
                case 0:
                    a = Gs::PixelAddress32(x, y, 0, 1);
                    break;
                case 1:
                    a = Gs::PixelAddress16(x, y, 0, 1);
                    break;
                case 2:
                    a = Gs::PixelAddress16S(x, y, 0, 1);
                    break;
                case 3:
                    a = Gs::PixelAddress8(x, y, 0, 2);
                    break;
                default:
                    a = Gs::PixelAddress4(x, y, 0, 2);
                    break;
                }

                u32 block = a / info.unitsPerBlock;
                u32 unit = a % info.unitsPerBlock;
                forward[y * info.pageWidth + x] = block << 16 | unit;
                inverse[a] = x | y << 16;
            }
        }

        if (std::count(inverse.begin(), inverse.end(), 0xFFFFFFFFu) != 0)
        {
            std::fprintf(stderr, "graphics: hardware renderer: layout %u's table isn't whole\n", f);
        }
    }

    return tables;
}
}
