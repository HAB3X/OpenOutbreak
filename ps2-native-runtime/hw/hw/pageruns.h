#pragma once

// Helpers the GPU devices share for sets of GS memory pages (8 KB each, gs/backend.h's PageSet).

#include "common.h"

#include "../gs/backend.h"

#include <cstring>
#include <utility>
#include <vector>

namespace NativeGraphics
{
// The runs of pages in a set (first, last)
inline std::vector<std::pair<u32, u32>> PageRuns(const Gs::PageSet& pages)
{
    std::vector<std::pair<u32, u32>> runs;
    for (u32 page = 0; page < Gs::PageCount; page++)
    {
        if (!pages.test(page))
        {
            continue;
        }

        u32 end = page;
        while (end + 1 < Gs::PageCount && pages.test(end + 1))
        {
            end++;
        }

        runs.emplace_back(page, end);
        page = end;
    }

    return runs;
}

// A set of pages as 16 words of bits (page p is bit p & 31 of word p >> 5), the way a shader tests it
inline void PageMask(const Gs::PageSet& pages, u32* mask)
{
    std::memset(mask, 0, 16 * sizeof(u32));
    for (u32 page = 0; page < Gs::PageCount; page++)
    {
        if (pages.test(page))
        {
            mask[page >> 5] |= 1u << (page & 31);
        }
    }
}
}
