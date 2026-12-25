// The Vulkan device's textures (vulkandevice.h, docs/vulkan.md): RGBA8 images with a chain of levels, written by the CPU
// (UploadTexture, MakeImage), decoded from GS memory's copy by a compute shader (DecodeLevels) or made from another texture
// (MakeUpscaled). The shaders are hw/hw/shaders/vulkan: decode_level.comp follows the software GS's DecodeTexel, upscale.comp the
// Metal kernel's Catmull-Rom cubic, mip_down.comp a plain 2 x 2 average.
#include "vulkandevice.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstring>

namespace NativeGraphics
{
namespace
{
constexpr VkFormat TextureFormat = VK_FORMAT_R8G8B8A8_UNORM;
// What a texture is used for: sampled by the draws, written by the compute shaders, written by copies from staging, read back
constexpr VkImageUsageFlags TextureUsage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                                           VK_IMAGE_USAGE_TRANSFER_DST_BIT;
constexpr VkPipelineStageFlags2 Compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;

// The same blocks as vulkanmemory.cpp's, for decode_level.comp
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

struct DecodeParams
{
    LayoutParams layout;
    s32 psm;
    s32 cpsm;
    s32 csa;
    u32 ta0;
    u32 ta1;
    u32 aem;
    u32 padding;
    s32 rect[4];
};

static_assert(offsetof(DecodeParams, rect) == 64 && sizeof(DecodeParams) == 80);

// How many levels a full chain of a size has (down to 1 x 1)
u32 FullChain(u32 width, u32 height)
{
    u32 levels = 1;
    for (u32 side = std::max(width, height); side > 1; side >>= 1)
    {
        levels++;
    }
    return levels;
}

u32 GroupsOf(u32 count, u32 groupSize) { return (count + groupSize - 1) / groupSize; }
}

// Levels made empty. The levels halve from the first (the sizes of the others are not read: a level is half the one above, down to
// 1 x 1, as the GS's mip chain is and as the Metal device makes them)
TextureId VulkanDevice::MakeTexture(const u32* widths, const u32* heights, u32 levels)
{
    if (widths[0] == 0 || heights[0] == 0 || widths[0] > maxImageSize_ || heights[0] > maxImageSize_ || levels == 0)
    {
        return 0;
    }
    const u32 possible = FullChain(widths[0], heights[0]);
    if (levels > possible)
    {
        std::fprintf(stderr, "graphics: Vulkan: a %ux%u texture asked for %u levels (it has %u): made with %u\n", widths[0], heights[0],
                     levels, possible, possible);
        levels = possible;
    }
    TextureId id = 0;
    return MakeImageObject(widths[0], heights[0], levels, TextureFormat, TextureUsage, true, false, &id) ? id : 0;
}

// A rectangle of a level written (RGBA bytes, the PS2's alpha), from rows stride texels apart
void VulkanDevice::UploadTexture(TextureId texture, u32 level, const Rect& rect, const u32* texels, u32 stride)
{
    OperationScope scope(*this);
    Image* image = ImageOf(texture);
    if (image == nullptr || level >= image->levels || rect.right < rect.left || rect.bottom < rect.top)
    {
        std::fprintf(stderr, "graphics: Vulkan: an upload to a texture or level the device doesn't have\n");
        return;
    }
    const u32 width = static_cast<u32>(rect.right - rect.left + 1);
    const u32 height = static_cast<u32>(rect.bottom - rect.top + 1);
    if (rect.left < 0 || rect.top < 0 || static_cast<u32>(rect.right) >= std::max(image->width >> level, 1u) ||
        static_cast<u32>(rect.bottom) >= std::max(image->height >> level, 1u))
    {
        std::fprintf(stderr, "graphics: Vulkan: an upload outside level %u of its texture\n", level);
        return;
    }

    // The rectangle's rows packed into staging, then copied into the level in command order
    u8* where = nullptr;
    Staged staged;
    if (!StageSpace(static_cast<size_t>(width) * height * 4, &where, &staged))
    {
        return;
    }
    for (u32 y = 0; y < height; y++)
    {
        std::memcpy(where + static_cast<size_t>(y) * width * 4, texels + static_cast<size_t>(y) * stride, static_cast<size_t>(width) * 4);
    }
    if (!UseImage(*image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT))
    {
        return;
    }
    VkBufferImageCopy copy{};
    copy.bufferOffset = staged.offset;
    copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, level, 0, 1};
    copy.imageOffset = {rect.left, rect.top, 0};
    copy.imageExtent = {width, height, 1};
    fn_.vkCmdCopyBufferToImage(slots_[recording_].commands, staged.buffer, image->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
}

// Each level made from the one above: the 2 x 2 average, in a compute pass a level
bool VulkanDevice::MakeMipmaps(const Image& image)
{
    for (u32 level = 0; level + 1 < image.levels; level++)
    {
        Bind binds[2];
        binds[0] = ImageBind(VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, image.levelViews[level], VK_IMAGE_LAYOUT_GENERAL);
        binds[1] = ImageBind(VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, image.levelViews[level + 1], VK_IMAGE_LAYOUT_GENERAL);
        // The image in one layout for the pass: the level above read, the one below written
        if (!UseImage(image, VK_IMAGE_LAYOUT_GENERAL, Compute, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT) ||
            !Dispatch(KernelMipDown, binds, 2, GroupsOf(std::max(image.width >> (level + 1), 1u), 8),
                      GroupsOf(std::max(image.height >> (level + 1), 1u), 8)))
        {
            return false;
        }
    }
    return true;
}

// An image (a replacement) with its whole chain of levels
TextureId VulkanDevice::MakeImage(u32 width, u32 height, const u32* pixels)
{
    OperationScope scope(*this);
    if (width == 0 || height == 0 || width > maxImageSize_ || height > maxImageSize_)
    {
        return 0;
    }
    TextureId id = 0;
    if (!MakeImageObject(width, height, FullChain(width, height), TextureFormat, TextureUsage, true, false, &id))
    {
        return 0;
    }
    UploadTexture(id, 0, Rect{0, 0, static_cast<s32>(width) - 1, static_cast<s32>(height) - 1}, pixels, width);
    if (!MakeMipmaps(*ImageOf(id)))
    {
        FreeImage(id);
        return 0;
    }
    return id;
}

void VulkanDevice::FreeTexture(TextureId texture) { FreeImage(texture); }

// Levels decoded from GS memory's copy: each level's rectangle, as the software GS decodes a texel (TEXA, the CLUT)
void VulkanDevice::DecodeLevels(TextureId texture, const DecodeJob& job)
{
    OperationScope scope(*this);
    Image* image = ImageOf(texture);
    if (!memoryReady_ || image == nullptr)
    {
        std::fprintf(stderr, "graphics: Vulkan: DecodeLevels with no memory or no texture\n");
        return;
    }

    // The CLUT staged once for the job; a job with no CLUT binds GS memory in its place (the shader doesn't read it then)
    Bind clut = BufferBind(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, gsMemory_.buffer, 0, VK_WHOLE_SIZE);
    if (job.indexed)
    {
        Staged staged;
        if (!Stage(job.clut, 512 * sizeof(u16), &staged))
        {
            return;
        }
        clut = BufferBind(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, staged.buffer, staged.offset, 512 * sizeof(u16));
    }

    for (u32 i = 0; i < job.levelCount; i++)
    {
        const Rect& rect = job.rects[i];
        if (rect.right < rect.left)
        {
            continue;
        }
        if (i >= image->levels)
        {
            std::fprintf(stderr, "graphics: Vulkan: a decode of level %u of a texture that has %u\n", i, image->levels);
            return;
        }

        const Gs::TextureLevel& lv = job.levels[i];
        bool xorZ = false;
        u32 family = 0;
        LayoutOf(lv.psm, &family, &xorZ);
        const FamilyInfo& info = Families[family];
        DecodeParams d = {};
        d.layout.unitsPerBlock = static_cast<s32>(info.unitsPerBlock);
        d.layout.unitShift = static_cast<s32>(info.unitShift);
        d.layout.unitBits = static_cast<s32>(info.bits);
        d.layout.pageWidth = static_cast<s32>(info.pageWidth);
        d.layout.pageHeight = static_cast<s32>(info.pageHeight);
        d.layout.pagesAcross = static_cast<s32>(std::max<u32>(info.halfWidth ? lv.bw >> 1 : lv.bw, 1));
        d.layout.pagesDown = 1;
        d.layout.basePointer = static_cast<s32>(lv.bp);
        d.layout.xorZ = xorZ ? 1 : 0;
        d.psm = static_cast<s32>(lv.psm);
        d.cpsm = static_cast<s32>(job.cpsm);
        d.csa = static_cast<s32>(job.csa);
        d.ta0 = job.ta0;
        d.ta1 = job.ta1;
        d.aem = job.aem;
        d.rect[0] = rect.left;
        d.rect[1] = rect.top;
        d.rect[2] = rect.right;
        d.rect[3] = rect.bottom;

        Bind binds[5];
        binds[0] = BufferBind(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, gsMemory_.buffer, 0, VK_WHOLE_SIZE);
        binds[2] = BufferBind(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, forward_[family].buffer, 0, VK_WHOLE_SIZE);
        binds[3] = clut;
        binds[4] = ImageBind(VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, image->levelViews[i], VK_IMAGE_LAYOUT_GENERAL);
        if (!UseBuffer(gsMemory_, Compute, VK_ACCESS_2_SHADER_STORAGE_READ_BIT) ||
            !UseBuffer(forward_[family], Compute, VK_ACCESS_2_SHADER_STORAGE_READ_BIT) ||
            !UseImage(*image, VK_IMAGE_LAYOUT_GENERAL, Compute, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT) ||
            !StageUniform(&d, sizeof(d), &binds[1]) ||
            !Dispatch(KernelDecodeLevel, binds, 5, GroupsOf(static_cast<u32>(rect.right - rect.left + 1), 8),
                      GroupsOf(static_cast<u32>(rect.bottom - rect.top + 1), 8)))
        {
            return;
        }
    }
}

// Level 0 of a texture upscaled by Catmull-Rom's cubic into a new texture (scale times the size) with its whole chain of levels
TextureId VulkanDevice::MakeUpscaled(TextureId source, u32 width, u32 height, u32 scale)
{
    OperationScope scope(*this);
    const Image* in = ImageOf(source);
    if (in == nullptr || scale == 0 || width * scale > maxImageSize_ || height * scale > maxImageSize_)
    {
        std::fprintf(stderr, "graphics: Vulkan: an upscale of a texture the device doesn't have, or past the biggest image\n");
        return 0;
    }
    const u32 outWidth = width * scale;
    const u32 outHeight = height * scale;
    TextureId id = 0;
    if (!MakeImageObject(outWidth, outHeight, FullChain(outWidth, outHeight), TextureFormat, TextureUsage, true, false, &id))
    {
        return 0;
    }
    const Image* out = ImageOf(id);

    const f32 factor = static_cast<f32>(scale);
    Bind binds[3];
    binds[1] = ImageBind(VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, in->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    binds[2] = ImageBind(VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, out->levelViews[0], VK_IMAGE_LAYOUT_GENERAL);
    if (!UseImage(*in, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, Compute, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT) ||
        !UseImage(*out, VK_IMAGE_LAYOUT_GENERAL, Compute, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT) ||
        !StageUniform(&factor, sizeof(factor), &binds[0]) ||
        !Dispatch(KernelUpscale, binds, 3, GroupsOf(outWidth, 8), GroupsOf(outHeight, 8)) || !MakeMipmaps(*out))
    {
        FreeImage(id);
        return 0;
    }
    return id;
}
}
