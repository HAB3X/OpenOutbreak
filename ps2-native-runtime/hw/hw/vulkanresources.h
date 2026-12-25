#pragma once

// What the window's presenter and the PC menus' overlay make for themselves on the shared device (vulkangpu.h): images and buffers
// with memory from an allocator of their own (the renderer's belongs to the render thread), textures filled and ready to sample,
// shader modules from the embedded SPIR-V. Main thread only. Every image is in the one barrier tracker.

#include "vulkanalloc.h"
#include "vulkangpu.h"

#include <memory>

namespace NativeGraphics::Vk
{
struct ImageObject
{
    VkImage image = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    MemoryPiece memory;
    VkFormat format = VK_FORMAT_UNDEFINED;
    u32 width = 0;
    u32 height = 0;
    bool Valid() const { return image != VK_NULL_HANDLE; }
};

struct BufferObject
{
    VkBuffer buffer = VK_NULL_HANDLE;
    MemoryPiece memory;
    VkDeviceSize size = 0;
    // The CPU's address of host memory
    u8* mapped = nullptr;
    bool Valid() const { return buffer != VK_NULL_HANDLE; }
};

class Resources
{
public:
    explicit Resources(std::shared_ptr<VulkanGpu> gpu);
    ~Resources();
    Resources(const Resources&) = delete;
    Resources& operator=(const Resources&) = delete;

    bool Ok() const { return allocator_ != nullptr && pool_ != VK_NULL_HANDLE; }

    // A 2D image of one level (sampled, and what else the usage says) with a view of it; false (and the image left empty) when it
    // can't be made. FreeImage: let go of now (the GPU must be done with it)
    bool MakeImage(u32 width, u32 height, VkFormat format, VkImageUsageFlags usage, ImageObject* image);
    void FreeImage(ImageObject* image);
    bool MakeBuffer(VkDeviceSize size, VkBufferUsageFlags usage, MemoryUse use, BufferObject* buffer);
    void FreeBuffer(BufferObject* buffer);
    // A texture made, filled with these texels (rows of width x bytes per pixel, top first) and left in SHADER_READ_ONLY_OPTIMAL:
    // sent and waited for, so for something made a few times a run
    bool MakeTexture(u32 width, u32 height, VkFormat format, u32 bytesPerPixel, const void* texels, ImageObject* image);
    // A shader module of the embedded blob of this name (null when there is none)
    VkShaderModule MakeShader(const char* name);

private:
    std::shared_ptr<VulkanGpu> gpu_;
    std::unique_ptr<DeviceAllocator> allocator_;
    VkCommandPool pool_ = VK_NULL_HANDLE;
};
}
