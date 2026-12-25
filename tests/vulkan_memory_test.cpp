// The Vulkan device's GS memory (ps2-native-runtime/docs/vulkan.md, step V2 part b) against the CPU: random pages of local memory
// put on the GPU, turned into targets and back, and the CPU's rectangles merged, each compared with what the software GS's own
// layouts (gs/gsmemory.cpp, through Gs::ReadPixel and Gs::WritePixel) give. The validation layer and synchronisation validation
// are on; any message from them fails the test. Exit 77 (ctest's skip) when the machine has no usable Vulkan.
//
//   PS2_VULKAN_VALIDATION=1 vulkan_memory_test
#include "vulkan_test_support.h"

#include <algorithm>
#include <memory>

namespace
{
using namespace NativeGraphics;
using VkTest::Random;

constexpr u32 PageBytes = 8192;
constexpr u32 PageCount = Gs::LocalMemoryBytes / PageBytes;

// A kind of target: its format, whether it is a depth buffer, its class, and how its pixels decode from a memory unit
struct Kind
{
    const char* name;
    u32 psm;
    bool depth;
    u32 cls;
};

const Kind Kinds[] = {
    {"CT32 colour", Gs::PSMCT32, false, ClassColour32},
    {"CT24 colour", Gs::PSMCT24, false, ClassColour32},
    {"CT16 colour", Gs::PSMCT16, false, ClassColour16},
    {"CT16S colour", Gs::PSMCT16S, false, ClassColour16S},
    {"Z32 depth", Gs::PSMZ32, true, ClassDepth32},
    {"Z24 depth", Gs::PSMZ24, true, ClassDepth32},
    {"Z16 depth", Gs::PSMZ16, true, ClassDepth16},
    {"Z16S depth", Gs::PSMZ16S, true, ClassDepth16S},
    // A frame in a Z format: colour kept, laid out as the Z format
    {"Z32 frame", Gs::PSMZ32, false, ClassColourZ32},
    {"Z16 frame", Gs::PSMZ16, false, ClassColourZ16},
    {"Z16S frame", Gs::PSMZ16S, false, ClassColourZ16S},
};

bool Is32(const Kind& k) { return k.psm == Gs::PSMCT32 || k.psm == Gs::PSMCT24 || k.psm == Gs::PSMZ32 || k.psm == Gs::PSMZ24; }

// The 32 bit family's units are the whole word of a pixel (24 bit formats too: the top byte is whatever the page holds, and
// both sides keep it), so a 32 bit format reads as its 32 bit twin
u32 UnitPsm(const Kind& k)
{
    switch (k.psm)
    {
    case Gs::PSMCT24: return Gs::PSMCT32;
    case Gs::PSMZ24: return Gs::PSMZ32;
    default: return k.psm;
    }
}

// What the target holds for a unit of memory: the whole word for a 32 bit colour, 5 bits of each colour shifted up and the alpha
// bit as 0x80 for 16 bit, and the GS's depth value itself
u32 TargetValue(const Kind& k, u32 unit)
{
    if (k.depth || Is32(k))
    {
        return unit;
    }
    return (unit & 31u) << 3 | ((unit >> 5) & 31u) << 11 | ((unit >> 10) & 31u) << 19 | ((unit & 0x8000u) != 0 ? 0x80000000u : 0u);
}

// The memory unit a target's value goes back to
u32 UnitOf(const Kind& k, u32 value)
{
    if (k.depth || Is32(k))
    {
        return k.depth && !Is32(k) ? value & 0xFFFFu : value;
    }
    const u32 r = value & 255u;
    const u32 g = (value >> 8) & 255u;
    const u32 b = (value >> 16) & 255u;
    const u32 a = value >> 24;
    return (r >> 3) | (g >> 3) << 5 | (b >> 3) << 10 | (a >= 128u ? 0x8000u : 0u);
}

void FillRandom(Gs::Gs& gs, Random& random)
{
    u32* words = reinterpret_cast<u32*>(gs.memory());
    for (u32 i = 0; i < Gs::LocalMemoryBytes / 4; i++)
    {
        words[i] = random.Next();
    }
}

Gs::PageSet AllPages()
{
    Gs::PageSet pages;
    pages.set();
    return pages;
}

Target MakeRecord(const Kind& k, u32 bp, u32 bw, u32 width, u32 height, u32 scale)
{
    Target target;
    target.bp = bp;
    target.bw = bw;
    target.cls = k.cls;
    target.psm = k.psm;
    target.depth = k.depth;
    target.width = width;
    target.height = height;
    target.scale = scale;
    return target;
}

// A target as the CPU would decode it from memory at every sample
std::vector<u32> CpuTarget(Gs::Gs& gs, const Kind& k, const Target& t)
{
    const u32 n = t.scale;
    std::vector<u32> pixels(static_cast<size_t>(t.width) * n * t.height * n);
    for (u32 y = 0; y < t.height * n; y++)
    {
        for (u32 x = 0; x < t.width * n; x++)
        {
            pixels[static_cast<size_t>(y) * t.width * n + x] = TargetValue(k, gs.ReadPixel(UnitPsm(k), x / n, y / n, t.bp, t.bw));
        }
    }
    return pixels;
}

// Memory put on the GPU, the target filled from it, compared with the CPU's decode: whole, at the scale; then a rectangle of
// another memory's contents over it (a page set and a rectangle: nothing outside them changes)
void TestTargetFromMemory(VulkanDevice& device, const Kind& k, u32 bp, u32 bw, u32 width, u32 height, u32 scale, Random& random)
{
    char what[160];
    std::snprintf(what, sizeof(what), "%s at bp %u bw %u %ux%u scale %u", k.name, bp, bw, width, height, scale);

    auto gs = std::make_unique<Gs::Gs>();
    FillRandom(*gs, random);
    device.UploadMemory(AllPages(), gs->memory());

    Target target = MakeRecord(k, bp, bw, width, height, scale);
    CHECK(device.MakeTarget(target));
    Gs::PageSet pages;
    Gs::PagesOfRect(k.psm, bp, bw, 0, 0, static_cast<s32>(width) - 1, static_cast<s32>(height) - 1, pages);
    device.TargetFromMemory(target, pages, Rect{0, 0, static_cast<s32>(width) - 1, static_cast<s32>(height) - 1});
    std::vector<u32> got;
    device.ReadTargetScaled(target, got);
    const std::vector<u32> expected = CpuTarget(*gs, k, target);
    CHECK(got.size() == expected.size());
    if (got.size() == expected.size())
    {
        VkTest::SameWords(what, got.data(), expected.data(), got.size(), static_cast<size_t>(width) * scale);
    }

    // Other memory over part of it: the pixels in the rectangle and the pages asked for change, no other
    auto other = std::make_unique<Gs::Gs>();
    FillRandom(*other, random);
    device.UploadMemory(AllPages(), other->memory());
    const Rect part{static_cast<s32>(width / 4) + 3, static_cast<s32>(height / 4) + 1, static_cast<s32>(width) - 7, static_cast<s32>(height / 2) + 9};
    // Every other page of the target
    Gs::PageSet some;
    bool take = false;
    for (u32 page = 0; page < PageCount; page++)
    {
        if (pages.test(page))
        {
            take = !take;
            if (take)
            {
                some.set(page);
            }
        }
    }
    device.TargetFromMemory(target, some, part);
    device.ReadTargetScaled(target, got);
    std::vector<u32> merged = expected;
    const std::vector<u32> fresh = CpuTarget(*other, k, target);
    for (u32 y = part.top * scale; y < static_cast<u32>(part.bottom + 1) * scale; y++)
    {
        for (u32 x = part.left * scale; x < static_cast<u32>(part.right + 1) * scale; x++)
        {
            if (some.test(Gs::PixelPage(k.psm, x / scale, y / scale, bp, bw) & (PageCount - 1)))
            {
                merged[static_cast<size_t>(y) * width * scale + x] = fresh[static_cast<size_t>(y) * width * scale + x];
            }
        }
    }
    std::snprintf(what, sizeof(what), "%s, a rectangle of some pages", k.name);
    CHECK(got.size() == merged.size());
    if (got.size() == merged.size())
    {
        VkTest::SameWords(what, got.data(), merged.data(), got.size(), static_cast<size_t>(width) * scale);
    }
    device.FreeTarget(target);
}

// A target filled from memory A, memory B put over the GPU's copy, the target written into memory: the pages hold the CPU's
// encode of the target over B (and, since the target came from A, A again: memory to target to memory is the identity)
void TestMemoryFromTarget(VulkanDevice& device, const Kind& k, u32 bp, u32 bw, u32 width, u32 height, u32 scale, Random& random)
{
    char what[160];
    std::snprintf(what, sizeof(what), "%s at bp %u bw %u %ux%u scale %u, back into memory", k.name, bp, bw, width, height, scale);

    auto a = std::make_unique<Gs::Gs>();
    FillRandom(*a, random);
    device.UploadMemory(AllPages(), a->memory());
    Target target = MakeRecord(k, bp, bw, width, height, scale);
    CHECK(device.MakeTarget(target));
    Gs::PageSet pages;
    Gs::PagesOfRect(k.psm, bp, bw, 0, 0, static_cast<s32>(width) - 1, static_cast<s32>(height) - 1, pages);
    device.TargetFromMemory(target, pages, Rect{0, 0, static_cast<s32>(width) - 1, static_cast<s32>(height) - 1});

    auto b = std::make_unique<Gs::Gs>();
    FillRandom(*b, random);
    device.UploadMemory(AllPages(), b->memory());
    device.MemoryFromTarget(target, pages);

    // The CPU's encode: each pixel of the target (at its sample point) written into B's memory as its unit
    std::vector<u32> picture;
    device.ReadTargetScaled(target, picture);
    for (u32 y = 0; y < height; y++)
    {
        for (u32 x = 0; x < width; x++)
        {
            const u32 value = picture[static_cast<size_t>(y * scale) * width * scale + x * scale];
            b->WritePixel(UnitPsm(k), x, y, bp, bw, UnitOf(k, value));
        }
    }
    std::vector<u8> read(Gs::LocalMemoryBytes, 0);
    device.ReadMemory(pages, read.data());
    bool same = true;
    bool identity = true;
    for (u32 page = 0; page < PageCount; page++)
    {
        if (!pages.test(page))
        {
            continue;
        }
        const size_t at = static_cast<size_t>(page) * PageBytes;
        same = same && VkTest::SameWords(what, reinterpret_cast<const u32*>(&read[at]), reinterpret_cast<const u32*>(b->memory() + at), PageBytes / 4);
        identity = identity && std::memcmp(&read[at], a->memory() + at, PageBytes) == 0;
    }
    CHECK(same);
    CHECK(identity);
    if (!identity)
    {
        std::fprintf(stderr, "  %s: memory to target to memory is not the identity\n", what);
    }
    device.FreeTarget(target);
}

// The memory and the way back: pages uploaded and read back (the pages asked for only, others left)
void TestUploadRead(VulkanDevice& device, Random& random)
{
    auto gs = std::make_unique<Gs::Gs>();
    FillRandom(*gs, random);
    device.UploadMemory(AllPages(), gs->memory());

    Gs::PageSet some;
    for (const u32 page : {0u, 1u, 2u, 7u, 100u, 101u, 300u, 511u})
    {
        some.set(page);
    }
    std::vector<u8> out(Gs::LocalMemoryBytes, 0xEE);
    device.ReadMemory(some, out.data());
    for (u32 page = 0; page < PageCount; page++)
    {
        const size_t at = static_cast<size_t>(page) * PageBytes;
        if (some.test(page))
        {
            CHECK(std::memcmp(&out[at], gs->memory() + at, PageBytes) == 0);
        }
        else
        {
            // A page not asked for isn't touched
            CHECK(out[at] == 0xEE && out[at + PageBytes - 1] == 0xEE);
        }
    }

    // Pages uploaded over part of it: the others stay
    auto other = std::make_unique<Gs::Gs>();
    FillRandom(*other, random);
    Gs::PageSet over;
    over.set(1);
    over.set(2);
    over.set(300);
    device.UploadMemory(over, other->memory());
    Gs::PageSet all = AllPages();
    device.ReadMemory(all, out.data());
    for (u32 page = 0; page < PageCount; page++)
    {
        const size_t at = static_cast<size_t>(page) * PageBytes;
        const u8* expected = over.test(page) ? other->memory() + at : gs->memory() + at;
        if (std::memcmp(&out[at], expected, PageBytes) != 0)
        {
            std::fprintf(stderr, "FAIL: page %u after a partial upload\n", page);
            VkTest::g_failures++;
            break;
        }
    }
}

// The CPU's merge of one group: each pixel of its rectangles, the unit's bits the write sets taken from the fresh pages
struct MergeCase
{
    u32 psm;
    u32 unitMask;
};

void CpuMerge(Gs::Gs& memory, Gs::Gs& fresh, const MergeGroup& group)
{
    for (const Rect& r : group.rects)
    {
        for (s32 y = r.top; y <= r.bottom; y++)
        {
            for (s32 x = r.left; x <= r.right; x++)
            {
                memory.WritePixel(group.psm, x, y, group.bp, group.bw, fresh.ReadPixel(group.psm, x, y, group.bp, group.bw));
            }
        }
    }
}

MergeGroup MakeGroup(u32 psm, u32 unitMask, u32 bp, u32 bw, u32 pagesDown, const std::vector<Rect>& rects)
{
    MergeGroup group;
    group.psm = psm;
    group.bp = bp;
    group.bw = bw;
    group.pagesDown = pagesDown;
    group.rects = rects;
    group.unitMask = unitMask;
    for (const Rect& r : rects)
    {
        Gs::PagesOfRect(psm, bp, bw, r.left, r.top, r.right, r.bottom, group.pages);
    }
    return group;
}

// Rectangle groups of every format merged into memory's copy, each compared with the CPU's write of the same pixels
void TestMergeWrites(VulkanDevice& device, Random& random)
{
    struct Format
    {
        const char* name;
        u32 psm;
        u32 unitMask;
        u32 bw;
        u32 pageWidth;
        u32 pageHeight;
    };
    const Format formats[] = {
        {"CT32", Gs::PSMCT32, 0xFFFFFFFFu, 2, 64, 32},    {"CT24", Gs::PSMCT24, 0x00FFFFFFu, 2, 64, 32},
        {"CT16", Gs::PSMCT16, 0xFFFFFFFFu, 2, 64, 64},    {"CT16S", Gs::PSMCT16S, 0xFFFFFFFFu, 2, 64, 64},
        {"T8", Gs::PSMT8, 0xFFFFFFFFu, 2, 128, 64},       {"T4", Gs::PSMT4, 0xFFFFFFFFu, 2, 128, 128},
        {"T8H", Gs::PSMT8H, 0xFF000000u, 2, 64, 32},      {"T4HL", Gs::PSMT4HL, 0x0F000000u, 2, 64, 32},
        {"T4HH", Gs::PSMT4HH, 0xF0000000u, 2, 64, 32},    {"Z32", Gs::PSMZ32, 0xFFFFFFFFu, 2, 64, 32},
        {"Z24", Gs::PSMZ24, 0x00FFFFFFu, 2, 64, 32},      {"Z16", Gs::PSMZ16, 0xFFFFFFFFu, 2, 64, 64},
        {"Z16S", Gs::PSMZ16S, 0xFFFFFFFFu, 2, 64, 64},
    };

    for (const Format& format : formats)
    {
        auto memory = std::make_unique<Gs::Gs>();
        auto fresh = std::make_unique<Gs::Gs>();
        FillRandom(*memory, random);
        FillRandom(*fresh, random);
        device.UploadMemory(AllPages(), memory->memory());

        // The buffer is bw pages wide and two pages down; three rectangles, each inside it, some overlapping
        const u32 bp = 96;
        const u32 pagesAcross = format.psm == Gs::PSMT8 || format.psm == Gs::PSMT4 ? format.bw / 2 : format.bw;
        const s32 width = static_cast<s32>(pagesAcross * format.pageWidth);
        const s32 height = static_cast<s32>(2 * format.pageHeight);
        std::vector<Rect> rects;
        for (int i = 0; i < 3; i++)
        {
            const s32 left = static_cast<s32>(random.Below(static_cast<u32>(width) - 1));
            const s32 top = static_cast<s32>(random.Below(static_cast<u32>(height) - 1));
            const s32 right = std::min(width - 1, left + 1 + static_cast<s32>(random.Below(static_cast<u32>(width) / 2)));
            const s32 bottom = std::min(height - 1, top + 1 + static_cast<s32>(random.Below(static_cast<u32>(height) / 2)));
            rects.push_back({left, top, right, bottom});
        }
        const MergeGroup group = MakeGroup(format.psm, format.unitMask, bp, format.bw, 2, rects);
        device.MergeWrites(group.pages, fresh->memory(), {group});
        CpuMerge(*memory, *fresh, group);

        std::vector<u8> read(Gs::LocalMemoryBytes);
        device.ReadMemory(AllPages(), read.data());
        char what[96];
        std::snprintf(what, sizeof(what), "merge of %s rectangles", format.name);
        VkTest::SameWords(what, reinterpret_cast<const u32*>(read.data()), reinterpret_cast<const u32*>(memory->memory()),
                          Gs::LocalMemoryBytes / 4);
    }

    // Several groups in one call, in different layouts over the same pages: each sees what the one before wrote, and the pages
    // of local memory are staged once
    auto memory = std::make_unique<Gs::Gs>();
    auto fresh = std::make_unique<Gs::Gs>();
    FillRandom(*memory, random);
    FillRandom(*fresh, random);
    device.UploadMemory(AllPages(), memory->memory());
    std::vector<MergeGroup> groups;
    groups.push_back(MakeGroup(Gs::PSMCT32, 0xFFFFFFFFu, 0, 2, 2, {{3, 2, 90, 40}, {100, 10, 120, 60}}));
    groups.push_back(MakeGroup(Gs::PSMT8, 0xFFFFFFFFu, 0, 2, 2, {{10, 5, 120, 100}}));
    groups.push_back(MakeGroup(Gs::PSMCT16, 0xFFFFFFFFu, 0, 2, 2, {{0, 0, 63, 63}, {70, 70, 127, 127}}));
    groups.push_back(MakeGroup(Gs::PSMT8H, 0xFF000000u, 0, 2, 2, {{20, 20, 70, 50}}));
    Gs::PageSet all;
    for (const MergeGroup& group : groups)
    {
        all |= group.pages;
        CpuMerge(*memory, *fresh, group);
    }
    device.MergeWrites(all, fresh->memory(), groups);
    std::vector<u8> read(Gs::LocalMemoryBytes);
    device.ReadMemory(AllPages(), read.data());
    VkTest::SameWords("merge of four groups", reinterpret_cast<const u32*>(read.data()), reinterpret_cast<const u32*>(memory->memory()),
                      Gs::LocalMemoryBytes / 4);

    // A merge of nothing changes nothing
    device.MergeWrites(Gs::PageSet(), fresh->memory(), {});
    device.ReadMemory(AllPages(), read.data());
    VkTest::SameWords("merge of nothing", reinterpret_cast<const u32*>(read.data()), reinterpret_cast<const u32*>(memory->memory()),
                      Gs::LocalMemoryBytes / 4);
}
}

int main()
{
    VkTest::Context context;
    if (const int rc = context.Start())
    {
        return rc;
    }
    VulkanDevice& device = *context.device;
    device.InitMemory(MakeLayoutTables());

    Random random(20260101);
    TestUploadRead(device, random);

    for (const Kind& k : Kinds)
    {
        const bool wide = Is32(k);
        // Page aligned buffers of whole pages: 2 x 2 pages of 32 bit pixels, 2 x 2 of 16 bit; a base off the first page, and
        // one that wraps round the end of memory
        const u32 pageHeight = wide ? 32 : 64;
        TestTargetFromMemory(device, k, 64 * 32, 2, 128, 2 * pageHeight, 1, random);
        TestTargetFromMemory(device, k, 64 * 32, 2, 128, 2 * pageHeight, 2, random);
        TestTargetFromMemory(device, k, 511 * 32, 3, 192, pageHeight, 1, random);
        TestMemoryFromTarget(device, k, 64 * 32, 2, 128, 2 * pageHeight, 1, random);
        TestMemoryFromTarget(device, k, 64 * 32, 2, 128, 2 * pageHeight, 2, random);
        TestMemoryFromTarget(device, k, 511 * 32, 3, 192, pageHeight, 1, random);
    }
    TestMergeWrites(device, random);
    return context.End("vulkan_memory_test");
}
