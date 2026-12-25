// GS memory's copy (a buffer of its words) and the layouts that say where each pixel is in it. The same arithmetic as the Metal
// kernels (metalshaders.h) and the software GS (gs/gsmemory.cpp): a layout's table gives where each pixel of a page is (its block
// in the page, its unit in the block) and the inverse (a page's units' pixels). The including shader declares `mem` (binding 0),
// the parameters block with LAYOUT_PARAMS in it (binding 1) and `table` (binding 2) first.

uint UnitMask()
{
    return unitBits == 32 ? 0xFFFFFFFFu : ((1u << uint(unitBits)) - 1u);
}

// The unit at an address (units from the start of memory)
uint MemUnit(uint address)
{
    uint word = mem[(address >> uint(unitShift)) & 0xFFFFFu];
    uint sub = address & ((1u << uint(unitShift)) - 1u);
    return (word >> (sub * uint(unitBits))) & UnitMask();
}

// The address of a pixel's unit (table: the layout's forward table)
uint UnitAddress(ivec2 p)
{
    uint page = uint((p.y / pageHeight) * pagesAcross + p.x / pageWidth);
    uint f = table[(p.y % pageHeight) * pageWidth + p.x % pageWidth];
    uint block = uint(basePointer) + page * 32u + (f >> 16);
    if (xorZ != 0)
    {
        block ^= 24u;
    }
    return (block & 16383u) * uint(unitsPerBlock) + (f & 0xFFFFu);
}

// The pixel a unit of memory is (table: the layout's inverse table); false: none of the buffer's
bool UnitPixel(uint address, out ivec2 p)
{
    uint block = address / uint(unitsPerBlock);
    uint inBlock = address % uint(unitsPerBlock);
    if (xorZ != 0)
    {
        block ^= 24u;
    }
    uint rel = (block - uint(basePointer)) & 16383u;
    uint page = rel >> 5;
    if (page >= uint(pagesAcross * pagesDown))
    {
        p = ivec2(0);
        return false;
    }
    uint v = table[(rel & 31u) * uint(unitsPerBlock) + inBlock];
    p = ivec2(int(page % uint(pagesAcross)) * pageWidth + int(v & 0xFFFFu), int(page / uint(pagesAcross)) * pageHeight + int(v >> 16));
    return true;
}
