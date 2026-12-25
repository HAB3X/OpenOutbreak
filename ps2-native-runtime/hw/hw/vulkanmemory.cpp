// The Vulkan device's GS memory (vulkandevice.h, docs/vulkan.md): a 4 MB copy of local memory on the GPU, the CPU's pages written
// into it and read back from it, a target's pixels written into it and its pixels into a target, and the CPU's rectangles merged
// into it. The conversions are compute shaders (hw/hw/shaders/vulkan) doing the arithmetic of the Metal kernels (metalshaders.h)
// and the software GS's layouts (gs/gsmemory.cpp).
#include "vulkandevice.h"

#include "pageruns.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstring>

namespace NativeGraphics
{
namespace
{
// The shaders' parameter blocks (std140): the same fields in the same order as the blocks in the .comp files. Scalars follow each
// other with no gaps; an array or vector of four starts at a multiple of 16
struct LayoutParams
{
    s32 unitsPerBlock;
    s32 unitShift;
    s32 unitBits;
    s32 pageWidth;
    s32 pageHeight;
    s32 pagesAcross;
    s32 pagesDown;
    s32 basePointer;
    s32 xorZ;
};

struct ConversionParams
{
    LayoutParams layout;
    u32 targetScale;
    u32 firstWord;
    u32 words;
    u32 pageMask[16];
    s32 rect[4];
};

struct MergeParams
{
    LayoutParams layout;
    u32 firstWord;
    u32 words;
    u32 rectCount;
    u32 unitMask;
    u32 padding[3];
    u32 pageMask[16];
    s32 rects[8][4];
};

static_assert(sizeof(LayoutParams) == 36);
static_assert(offsetof(ConversionParams, pageMask) == 48 && offsetof(ConversionParams, rect) == 112 && sizeof(ConversionParams) == 128);
static_assert(offsetof(MergeParams, pageMask) == 64 && offsetof(MergeParams, rects) == 128 && sizeof(MergeParams) == 256);

constexpr VkDeviceSize GsMemoryBytes = Gs::LocalMemoryBytes;
constexpr u32 WordsPerPage = 8192 / 4;
constexpr VkPipelineStageFlags2 Compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
constexpr VkPipelineStageFlags2 Transfer = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;

// A layout's parameters (the layout of a format at a base and width; pagesDown from the caller)
LayoutParams LayoutFor(u32 psm, u32 bp, u32 bw, u32 pagesDown, u32* family)
{
    bool xorZ = false;
    LayoutOf(psm, family, &xorZ);
    const FamilyInfo& info = Families[*family];
    LayoutParams l;
    l.unitsPerBlock = static_cast<s32>(info.unitsPerBlock);
    l.unitShift = static_cast<s32>(info.unitShift);
    l.unitBits = static_cast<s32>(info.bits);
    l.pageWidth = static_cast<s32>(info.pageWidth);
    l.pageHeight = static_cast<s32>(info.pageHeight);
    l.pagesAcross = static_cast<s32>(std::max<u32>(info.halfWidth ? bw >> 1 : bw, 1));
    l.pagesDown = static_cast<s32>(pagesDown);
    l.basePointer = static_cast<s32>(bp);
    l.xorZ = xorZ ? 1 : 0;
    return l;
}

u32 GroupsOf(u32 count, u32 groupSize) { return (count + groupSize - 1) / groupSize; }
}

void VulkanDevice::FreeMemoryObjects()
{
    FreeBuffer(gsMemory_, true, false);
    for (u32 f = 0; f < 5; f++)
    {
        FreeBuffer(forward_[f], true, false);
        FreeBuffer(inverse_[f], true, false);
    }
    memoryReady_ = false;
}

// GS memory's copy (zeroed) and the layouts' tables
void VulkanDevice::InitMemory(const LayoutTables& tables)
{
    OperationScope scope(*this);
    FreeMemoryObjects();
    constexpr VkBufferUsageFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    if (!MakeBuffer(GsMemoryBytes, usage, Vk::MemoryUse::Device, true, gsMemory_))
    {
        return;
    }
    for (u32 f = 0; f < 5; f++)
    {
        if (!MakeBuffer(tables.forward[f].size() * 4, usage, Vk::MemoryUse::Device, true, forward_[f]) ||
            !MakeBuffer(tables.inverse[f].size() * 4, usage, Vk::MemoryUse::Device, true, inverse_[f]))
        {
            FreeMemoryObjects();
            return;
        }
    }

    // Memory starts as zeros (a fill), and each table is copied in from staging
    if (!UseBuffer(gsMemory_, Transfer, VK_ACCESS_2_TRANSFER_WRITE_BIT))
    {
        return;
    }
    fn_.vkCmdFillBuffer(slots_[recording_].commands, gsMemory_.buffer, 0, VK_WHOLE_SIZE, 0);
    for (u32 f = 0; f < 5; f++)
    {
        const std::vector<u32>* lists[2] = {&tables.forward[f], &tables.inverse[f]};
        const Buffer* targets[2] = {&forward_[f], &inverse_[f]};
        for (u32 i = 0; i < 2; i++)
        {
            Staged staged;
            if (!Stage(lists[i]->data(), lists[i]->size() * 4, &staged) ||
                !UseBuffer(*targets[i], Transfer, VK_ACCESS_2_TRANSFER_WRITE_BIT))
            {
                return;
            }
            const VkBufferCopy copy{staged.offset, 0, lists[i]->size() * 4};
            fn_.vkCmdCopyBuffer(slots_[recording_].commands, staged.buffer, targets[i]->buffer, 1, &copy);
        }
    }
    memoryReady_ = true;
}

// Pages of local memory written into the copy
void VulkanDevice::UploadMemory(const Gs::PageSet& pages, const u8* memory)
{
    OperationScope scope(*this);
    if (!memoryReady_)
    {
        std::fprintf(stderr, "graphics: Vulkan: UploadMemory before InitMemory\n");
        return;
    }
    if (!UseBuffer(gsMemory_, Transfer, VK_ACCESS_2_TRANSFER_WRITE_BIT))
    {
        return;
    }
    for (const auto& run : PageRuns(pages))
    {
        const size_t at = static_cast<size_t>(run.first) * 8192;
        const size_t bytes = static_cast<size_t>(run.second - run.first + 1) * 8192;
        Staged staged;
        if (!Stage(memory + at, bytes, &staged))
        {
            return;
        }
        const VkBufferCopy copy{staged.offset, at, bytes};
        fn_.vkCmdCopyBuffer(slots_[recording_].commands, staged.buffer, gsMemory_.buffer, 1, &copy);
    }
}

// Pages of the copy read back (the GPU's work waited for)
void VulkanDevice::ReadMemory(const Gs::PageSet& pages, u8* out)
{
    if (!memoryReady_)
    {
        std::fprintf(stderr, "graphics: Vulkan: ReadMemory before InitMemory\n");
        return;
    }
    const auto runs = PageRuns(pages);
    if (runs.empty())
    {
        WaitIdle();
        return;
    }

    std::vector<VkBufferCopy> copies;
    for (const auto& run : runs)
    {
        const VkDeviceSize at = static_cast<VkDeviceSize>(run.first) * 8192;
        copies.push_back({at, at, static_cast<VkDeviceSize>(run.second - run.first + 1) * 8192});
    }
    if (!EnsureReadback(GsMemoryBytes) || !UseBuffer(gsMemory_, Transfer, VK_ACCESS_2_TRANSFER_READ_BIT))
    {
        return;
    }
    fn_.vkCmdCopyBuffer(slots_[recording_].commands, gsMemory_.buffer, readback_.buffer, static_cast<u32>(copies.size()), copies.data());
    barriers_->BufferToHost(slots_[recording_].commands, readback_.buffer);
    if (!WaitIdle())
    {
        return;
    }
    for (const VkBufferCopy& copy : copies)
    {
        std::memcpy(out + copy.dstOffset, readback_.mapped + copy.srcOffset, static_cast<size_t>(copy.size));
    }
}

// A target's pixels written into the pages of the copy (a unit of no pixel of the target keeps the copy's)
void VulkanDevice::MemoryFromTarget(Target& target, const Gs::PageSet& pages)
{
    OperationScope scope(*this);
    const Image* image = ImageOf(target.texture);
    if (!memoryReady_ || image == nullptr)
    {
        std::fprintf(stderr, "graphics: Vulkan: MemoryFromTarget with no memory or no target\n");
        return;
    }

    u32 family = 0;
    LayoutParams layout = LayoutFor(target.psm, target.bp, target.bw, target.height / 32, &family);
    layout.pagesDown = static_cast<s32>(target.height / Families[family].pageHeight);
    const KernelId kernel = target.depth ? KernelMemoryFromTargetDepth
                                         : (Is32Class(target.cls) ? KernelMemoryFromTarget32 : KernelMemoryFromTarget16);
    if (!UseImage(*image, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, Compute, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT) ||
        !UseBuffer(inverse_[family], Compute, VK_ACCESS_2_SHADER_STORAGE_READ_BIT))
    {
        return;
    }
    for (const auto& run : PageRuns(pages))
    {
        ConversionParams c = {};
        c.layout = layout;
        c.targetScale = target.scale;
        c.firstWord = run.first * WordsPerPage;
        c.words = (run.second - run.first + 1) * WordsPerPage;

        Bind binds[4];
        binds[0] = BufferBind(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, gsMemory_.buffer, 0, VK_WHOLE_SIZE);
        binds[2] = BufferBind(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, inverse_[family].buffer, 0, VK_WHOLE_SIZE);
        binds[3] = ImageBind(VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, image->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        if (!UseBuffer(gsMemory_, Compute, VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT) ||
            !StageUniform(&c, sizeof(c), &binds[1]) || !Dispatch(kernel, binds, 4, GroupsOf(c.words, 256), 1))
        {
            return;
        }
    }
}

// The copy's pixels written into a target: every sample of the rectangle (the PS2's pixels), in the pages asked for
void VulkanDevice::TargetFromMemory(Target& target, const Gs::PageSet& pages, const Rect& all)
{
    OperationScope scope(*this);
    if (all.right < all.left)
    {
        return;
    }
    const Image* image = ImageOf(target.texture);
    if (!memoryReady_ || image == nullptr)
    {
        std::fprintf(stderr, "graphics: Vulkan: TargetFromMemory with no memory or no target\n");
        return;
    }

    u32 family = 0;
    LayoutParams layout = LayoutFor(target.psm, target.bp, target.bw, 1, &family);
    layout.pagesDown = static_cast<s32>(target.height / Families[family].pageHeight);
    const s32 n = static_cast<s32>(target.scale);
    ConversionParams c = {};
    c.layout = layout;
    c.targetScale = target.scale;
    PageMask(pages, c.pageMask);
    c.rect[0] = all.left * n;
    c.rect[1] = all.top * n;
    c.rect[2] = (all.right + 1) * n;
    c.rect[3] = (all.bottom + 1) * n;

    const KernelId kernel = target.depth ? KernelTargetFromMemoryDepth
                                         : (Is32Class(target.cls) ? KernelTargetFromMemory32 : KernelTargetFromMemory16);
    Bind binds[4];
    binds[0] = BufferBind(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, gsMemory_.buffer, 0, VK_WHOLE_SIZE);
    binds[2] = BufferBind(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, forward_[family].buffer, 0, VK_WHOLE_SIZE);
    binds[3] = ImageBind(VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, image->levelViews[0], VK_IMAGE_LAYOUT_GENERAL);
    if (!UseBuffer(gsMemory_, Compute, VK_ACCESS_2_SHADER_STORAGE_READ_BIT) ||
        !UseBuffer(forward_[family], Compute, VK_ACCESS_2_SHADER_STORAGE_READ_BIT) ||
        !UseImage(*image, VK_IMAGE_LAYOUT_GENERAL, Compute, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT) ||
        !StageUniform(&c, sizeof(c), &binds[1]))
    {
        return;
    }
    Dispatch(kernel, binds, 4, GroupsOf(static_cast<u32>(c.rect[2] - c.rect[0]), 16), GroupsOf(static_cast<u32>(c.rect[3] - c.rect[1]), 16));
}

// The CPU's rectangles of one layout each merged into the copy, from local memory's pages (staged once): each group sees what the
// one before wrote
void VulkanDevice::MergeWrites(const Gs::PageSet& pages, const u8* memory, const std::vector<MergeGroup>& groups)
{
    OperationScope scope(*this);
    if (!memoryReady_)
    {
        std::fprintf(stderr, "graphics: Vulkan: MergeWrites before InitMemory\n");
        return;
    }

    struct Run
    {
        u32 first;
        u32 pages;
        Staged staged;
    };
    std::vector<Run> staged;
    for (const auto& run : PageRuns(pages))
    {
        Run entry{run.first, run.second - run.first + 1, {}};
        if (!Stage(memory + static_cast<size_t>(run.first) * 8192, static_cast<size_t>(entry.pages) * 8192, &entry.staged))
        {
            return;
        }
        staged.push_back(entry);
    }

    for (const MergeGroup& group : groups)
    {
        if (group.rects.size() > 8)
        {
            std::fprintf(stderr, "graphics: Vulkan: a merge of %zu rectangles (the kernel takes 8)\n", group.rects.size());
            return;
        }
        u32 family = 0;
        const LayoutParams layout = LayoutFor(group.psm, group.bp, group.bw, group.pagesDown, &family);
        if (!UseBuffer(inverse_[family], Compute, VK_ACCESS_2_SHADER_STORAGE_READ_BIT))
        {
            return;
        }
        for (const Run& run : staged)
        {
            MergeParams m = {};
            m.layout = layout;
            m.firstWord = run.first * WordsPerPage;
            m.words = run.pages * WordsPerPage;
            m.rectCount = static_cast<u32>(group.rects.size());
            m.unitMask = group.unitMask;
            PageMask(group.pages, m.pageMask);
            for (size_t r = 0; r < group.rects.size(); r++)
            {
                m.rects[r][0] = group.rects[r].left;
                m.rects[r][1] = group.rects[r].top;
                m.rects[r][2] = group.rects[r].right;
                m.rects[r][3] = group.rects[r].bottom;
            }

            Bind binds[4];
            binds[0] = BufferBind(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, gsMemory_.buffer, 0, VK_WHOLE_SIZE);
            binds[2] = BufferBind(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, inverse_[family].buffer, 0, VK_WHOLE_SIZE);
            binds[3] = BufferBind(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, run.staged.buffer, run.staged.offset,
                                  static_cast<VkDeviceSize>(run.pages) * 8192);
            if (!UseBuffer(gsMemory_, Compute, VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT) ||
                !StageUniform(&m, sizeof(m), &binds[1]) || !Dispatch(KernelMergeWrites, binds, 4, GroupsOf(m.words, 256), 1))
            {
                return;
            }
        }
    }
}
}
