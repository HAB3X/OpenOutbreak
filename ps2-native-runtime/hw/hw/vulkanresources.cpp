// The window's own images, buffers and textures on the shared Vulkan device (vulkanresources.h, docs/vulkan.md).
#include "vulkanresources.h"

#include "vulkanshaders.h"

#include <cstdio>
#include <cstring>

namespace NativeGraphics::Vk
{
namespace
{
constexpr VkDeviceSize BlockSize = 16ull * 1024 * 1024;

bool Check(VkResult result, const char* what)
{
    if (result != VK_SUCCESS)
    {
        std::fprintf(stderr, "graphics: Vulkan: %s failed (VkResult %d)\n", what, static_cast<int>(result));
        return false;
    }
    return true;
}
}

const ShaderBlob* FindShader(const char* name)
{
    for (size_t i = 0; i < ShaderBlobCount; i++)
    {
        if (std::strcmp(ShaderBlobs[i].name, name) == 0)
        {
            return &ShaderBlobs[i];
        }
    }
    return nullptr;
}

Resources::Resources(std::shared_ptr<VulkanGpu> gpu) : gpu_(std::move(gpu))
{
    Functions& fn = gpu_->fn;
    VkDevice device = gpu_->device;
    MemoryBackend backend;
    backend.allocate = [&fn, device](u32 type, VkDeviceSize size, VkDeviceMemory* memory) {
        VkMemoryAllocateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        info.allocationSize = size;
        info.memoryTypeIndex = type;
        return Check(fn.vkAllocateMemory(device, &info, nullptr, memory), "vkAllocateMemory");
    };
    backend.release = [&fn, device](VkDeviceMemory memory) { fn.vkFreeMemory(device, memory, nullptr); };
    backend.map = [&fn, device](VkDeviceMemory memory, void** mapped) {
        return Check(fn.vkMapMemory(device, memory, 0, VK_WHOLE_SIZE, 0, mapped), "vkMapMemory");
    };
    allocator_ = std::make_unique<DeviceAllocator>(gpu_->memory, std::move(backend), BlockSize);

    VkCommandPoolCreateInfo pool{};
    pool.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    pool.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
    pool.queueFamilyIndex = gpu_->queueFamily;
    if (!Check(fn.vkCreateCommandPool(device, &pool, nullptr, &pool_), "vkCreateCommandPool"))
    {
        pool_ = VK_NULL_HANDLE;
    }
}

Resources::~Resources()
{
    if (pool_ != VK_NULL_HANDLE)
    {
        gpu_->fn.vkDestroyCommandPool(gpu_->device, pool_, nullptr);
    }
    // (the allocator's blocks are given back before the gpu, which this holds, goes)
    allocator_.reset();
}

bool Resources::MakeImage(u32 width, u32 height, VkFormat format, VkImageUsageFlags usage, ImageObject* image)
{
    *image = ImageObject{};
    Functions& fn = gpu_->fn;
    VkDevice device = gpu_->device;
    VkImageCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    info.imageType = VK_IMAGE_TYPE_2D;
    info.format = format;
    info.extent = {width, height, 1};
    info.mipLevels = 1;
    info.arrayLayers = 1;
    info.samples = VK_SAMPLE_COUNT_1_BIT;
    info.tiling = VK_IMAGE_TILING_OPTIMAL;
    info.usage = usage;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    ImageObject made;
    made.format = format;
    made.width = width;
    made.height = height;
    if (!Check(fn.vkCreateImage(device, &info, nullptr, &made.image), "vkCreateImage"))
    {
        return false;
    }
    VkMemoryRequirements need{};
    fn.vkGetImageMemoryRequirements(device, made.image, &need);
    VkImageViewCreateInfo view{};
    view.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    view.image = made.image;
    view.viewType = VK_IMAGE_VIEW_TYPE_2D;
    view.format = format;
    view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    if (!allocator_->Allocate(need, MemoryUse::Device, true, &made.memory) ||
        !Check(fn.vkBindImageMemory(device, made.image, made.memory.memory, made.memory.offset), "vkBindImageMemory") ||
        !Check(fn.vkCreateImageView(device, &view, nullptr, &made.view), "vkCreateImageView"))
    {
        FreeImage(&made);
        return false;
    }
    gpu_->Barriers().Add(made.image, VK_IMAGE_ASPECT_COLOR_BIT);
    *image = made;
    return true;
}

void Resources::FreeImage(ImageObject* image)
{
    Functions& fn = gpu_->fn;
    if (image->view != VK_NULL_HANDLE)
    {
        fn.vkDestroyImageView(gpu_->device, image->view, nullptr);
    }
    if (image->image != VK_NULL_HANDLE)
    {
        gpu_->Barriers().Forget(image->image);
        fn.vkDestroyImage(gpu_->device, image->image, nullptr);
    }
    if (image->memory.memory != VK_NULL_HANDLE)
    {
        allocator_->Free(image->memory);
    }
    *image = ImageObject{};
}

bool Resources::MakeBuffer(VkDeviceSize size, VkBufferUsageFlags usage, MemoryUse use, BufferObject* buffer)
{
    *buffer = BufferObject{};
    Functions& fn = gpu_->fn;
    VkDevice device = gpu_->device;
    VkBufferCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    info.size = size;
    info.usage = usage;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    BufferObject made;
    made.size = size;
    if (!Check(fn.vkCreateBuffer(device, &info, nullptr, &made.buffer), "vkCreateBuffer"))
    {
        return false;
    }
    VkMemoryRequirements need{};
    fn.vkGetBufferMemoryRequirements(device, made.buffer, &need);
    if (!allocator_->Allocate(need, use, false, &made.memory) ||
        !Check(fn.vkBindBufferMemory(device, made.buffer, made.memory.memory, made.memory.offset), "vkBindBufferMemory"))
    {
        FreeBuffer(&made);
        return false;
    }
    made.mapped = static_cast<u8*>(made.memory.mapped);
    *buffer = made;
    return true;
}

void Resources::FreeBuffer(BufferObject* buffer)
{
    if (buffer->buffer != VK_NULL_HANDLE)
    {
        gpu_->fn.vkDestroyBuffer(gpu_->device, buffer->buffer, nullptr);
    }
    if (buffer->memory.memory != VK_NULL_HANDLE)
    {
        allocator_->Free(buffer->memory);
    }
    *buffer = BufferObject{};
}

bool Resources::MakeTexture(u32 width, u32 height, VkFormat format, u32 bytesPerPixel, const void* texels, ImageObject* image)
{
    Functions& fn = gpu_->fn;
    VkDevice device = gpu_->device;
    const VkDeviceSize bytes = static_cast<VkDeviceSize>(width) * height * bytesPerPixel;
    BufferObject staging;
    if (!Ok() || !MakeImage(width, height, format, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, image))
    {
        return false;
    }
    if (!MakeBuffer(bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, MemoryUse::Upload, &staging))
    {
        FreeImage(image);
        return false;
    }
    std::memcpy(staging.mapped, texels, static_cast<size_t>(bytes));

    VkCommandBuffer commands = VK_NULL_HANDLE;
    VkFence fence = VK_NULL_HANDLE;
    VkCommandBufferAllocateInfo allocate{};
    allocate.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocate.commandPool = pool_;
    allocate.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocate.commandBufferCount = 1;
    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    VkCommandBufferBeginInfo begin{};
    begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    bool ok = Check(fn.vkAllocateCommandBuffers(device, &allocate, &commands), "vkAllocateCommandBuffers") &&
              Check(fn.vkCreateFence(device, &fenceInfo, nullptr, &fence), "vkCreateFence") &&
              Check(fn.vkBeginCommandBuffer(commands, &begin), "vkBeginCommandBuffer");
    if (ok)
    {
        BarrierTracker& barriers = gpu_->Barriers();
        ok = barriers.Use(commands, image->image,
                          {VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT});
        if (ok)
        {
            VkBufferImageCopy copy{};
            copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            copy.imageExtent = {width, height, 1};
            fn.vkCmdCopyBufferToImage(commands, staging.buffer, image->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
            ok = barriers.Use(commands, image->image,
                              {VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                               VK_ACCESS_2_SHADER_SAMPLED_READ_BIT}) &&
                 Check(fn.vkEndCommandBuffer(commands), "vkEndCommandBuffer");
        }
    }
    if (ok)
    {
        VkCommandBufferSubmitInfo commandInfo{};
        commandInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
        commandInfo.commandBuffer = commands;
        VkSubmitInfo2 submit{};
        submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
        submit.commandBufferInfoCount = 1;
        submit.pCommandBufferInfos = &commandInfo;
        {
            std::lock_guard<std::mutex> lock(gpu_->queueLock);
            ok = Check(fn.vkQueueSubmit2(gpu_->queue, 1, &submit, fence), "vkQueueSubmit2");
        }
        ok = ok && Check(fn.vkWaitForFences(device, 1, &fence, VK_TRUE, UINT64_MAX), "vkWaitForFences");
    }
    if (fence != VK_NULL_HANDLE)
    {
        fn.vkDestroyFence(device, fence, nullptr);
    }
    if (commands != VK_NULL_HANDLE)
    {
        fn.vkFreeCommandBuffers(device, pool_, 1, &commands);
    }
    FreeBuffer(&staging);
    if (!ok)
    {
        FreeImage(image);
    }
    return ok;
}

VkShaderModule Resources::MakeShader(const char* name)
{
    const ShaderBlob* blob = FindShader(name);
    if (blob == nullptr)
    {
        std::fprintf(stderr, "graphics: Vulkan: the shader %s isn't in this build\n", name);
        return VK_NULL_HANDLE;
    }
    VkShaderModuleCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    info.codeSize = blob->count * sizeof(u32);
    info.pCode = blob->words;
    VkShaderModule module = VK_NULL_HANDLE;
    return Check(gpu_->fn.vkCreateShaderModule(gpu_->device, &info, nullptr, &module), "vkCreateShaderModule") ? module : VK_NULL_HANDLE;
}
}
