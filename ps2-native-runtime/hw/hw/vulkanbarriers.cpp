#include "vulkanbarriers.h"

#include <cstdio>

namespace NativeGraphics::Vk
{
namespace
{
constexpr VkAccessFlags2 WriteAccesses = VK_ACCESS_2_SHADER_WRITE_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT |
                                         VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT |
                                         VK_ACCESS_2_TRANSFER_WRITE_BIT | VK_ACCESS_2_HOST_WRITE_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;
}

bool BarrierTracker::Writes(VkAccessFlags2 access) { return (access & WriteAccesses) != 0; }

void BarrierTracker::Add(VkImage image, VkImageAspectFlags aspect)
{
    State state;
    state.aspect = aspect;
    images_[image] = state;
}

void BarrierTracker::Forget(VkImage image) { images_.erase(image); }

bool BarrierTracker::Use(VkCommandBuffer commands, VkImage image, const ImageUse& next)
{
    auto found = images_.find(image);
    if (found == images_.end())
    {
        std::fprintf(stderr, "graphics: Vulkan: a barrier for an image the tracker doesn't know\n");
        return false;
    }

    State& state = found->second;
    const bool layoutChange = state.layout != next.layout;
    const bool writes = Writes(next.access);

    // A read of what an earlier read has already made visible, in the same layout: nothing to wait for
    if (!layoutChange && !writes && (next.stages & ~state.readStages) == 0 && (next.access & ~state.readAccess) == 0)
    {
        return true;
    }

    VkImageMemoryBarrier2 barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
    // Wait for the last write (made available), and for every read since it when this use changes the image
    barrier.srcStageMask = state.writeStages | (writes || layoutChange ? state.readStages : 0);
    barrier.srcAccessMask = state.writeAccess & WriteAccesses;
    barrier.dstStageMask = next.stages;
    barrier.dstAccessMask = next.access;
    barrier.oldLayout = state.layout;
    barrier.newLayout = next.layout;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image;
    barrier.subresourceRange = {state.aspect, 0, VK_REMAINING_MIP_LEVELS, 0, VK_REMAINING_ARRAY_LAYERS};

    VkDependencyInfo dependency{};
    dependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    dependency.imageMemoryBarrierCount = 1;
    dependency.pImageMemoryBarriers = &barrier;
    record_(commands, &dependency);
    recorded_++;

    state.layout = next.layout;
    if (writes || layoutChange)
    {
        // The next use waits for this one (a layout change is a write of the image); the reads start again from here
        state.writeStages = next.stages;
        state.writeAccess = next.access;
        state.readStages = writes ? 0 : next.stages;
        state.readAccess = writes ? 0 : next.access;
    }
    else
    {
        state.readStages |= next.stages;
        state.readAccess |= next.access;
    }
    return true;
}

void BarrierTracker::BufferToHost(VkCommandBuffer commands, VkBuffer buffer)
{
    VkBufferMemoryBarrier2 barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2;
    barrier.srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT;
    barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
    barrier.dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT;
    barrier.dstAccessMask = VK_ACCESS_2_HOST_READ_BIT;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.buffer = buffer;
    barrier.offset = 0;
    barrier.size = VK_WHOLE_SIZE;

    VkDependencyInfo dependency{};
    dependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    dependency.bufferMemoryBarrierCount = 1;
    dependency.pBufferMemoryBarriers = &barrier;
    record_(commands, &dependency);
    recorded_++;
}
}
