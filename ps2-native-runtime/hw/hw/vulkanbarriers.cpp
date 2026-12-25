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
    std::lock_guard<std::mutex> lock(lock_);
    State state;
    state.aspect = aspect;
    images_[image] = state;
}

void BarrierTracker::Forget(VkImage image)
{
    std::lock_guard<std::mutex> lock(lock_);
    images_.erase(image);
}

// What the use after the ones before it must wait for. The hazard is updated to include the use, whether or not a barrier is
// recorded for it
bool BarrierTracker::Plan(Hazard& hazard, bool layoutChange, VkPipelineStageFlags2 stages, VkAccessFlags2 access,
                          VkPipelineStageFlags2* srcStages, VkAccessFlags2* srcAccess)
{
    const bool writes = Writes(access);

    // A read of what an earlier read has already made visible, in the same layout: nothing to wait for
    if (!layoutChange && !writes && (stages & ~hazard.readStages) == 0 && (access & ~hazard.readAccess) == 0)
    {
        return false;
    }

    // Wait for the last write (made available), and for every read since it when this use changes the resource
    *srcStages = hazard.writeStages | (writes || layoutChange ? hazard.readStages : 0);
    *srcAccess = hazard.writeAccess & WriteAccesses;

    if (writes || layoutChange)
    {
        // The next use waits for this one (a layout change is a write of the image); the reads start again from here
        hazard.writeStages = stages;
        hazard.writeAccess = access;
        hazard.readStages = writes ? 0 : stages;
        hazard.readAccess = writes ? 0 : access;
    }
    else
    {
        hazard.readStages |= stages;
        hazard.readAccess |= access;
    }
    return true;
}

bool BarrierTracker::Use(VkCommandBuffer commands, VkImage image, const ImageUse& next)
{
    std::lock_guard<std::mutex> lock(lock_);
    auto found = images_.find(image);
    if (found == images_.end())
    {
        std::fprintf(stderr, "graphics: Vulkan: a barrier for an image the tracker doesn't know\n");
        return false;
    }

    State& state = found->second;
    VkPipelineStageFlags2 srcStages = 0;
    VkAccessFlags2 srcAccess = 0;
    if (!Plan(state.hazard, state.layout != next.layout, next.stages, next.access, &srcStages, &srcAccess))
    {
        return true;
    }

    VkImageMemoryBarrier2 barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
    barrier.srcStageMask = srcStages;
    barrier.srcAccessMask = srcAccess;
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
    return true;
}

void BarrierTracker::AddBuffer(VkBuffer buffer)
{
    std::lock_guard<std::mutex> lock(lock_);
    buffers_[buffer] = Hazard{};
}

void BarrierTracker::ForgetBuffer(VkBuffer buffer)
{
    std::lock_guard<std::mutex> lock(lock_);
    buffers_.erase(buffer);
}

bool BarrierTracker::UseBuffer(VkCommandBuffer commands, VkBuffer buffer, VkPipelineStageFlags2 stages, VkAccessFlags2 access)
{
    std::lock_guard<std::mutex> lock(lock_);
    auto found = buffers_.find(buffer);
    if (found == buffers_.end())
    {
        std::fprintf(stderr, "graphics: Vulkan: a barrier for a buffer the tracker doesn't know\n");
        return false;
    }

    VkPipelineStageFlags2 srcStages = 0;
    VkAccessFlags2 srcAccess = 0;
    if (!Plan(found->second, false, stages, access, &srcStages, &srcAccess) || srcStages == 0)
    {
        // Nothing before this use that it has to wait for (a buffer has no layout to change)
        return true;
    }

    VkBufferMemoryBarrier2 barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2;
    barrier.srcStageMask = srcStages;
    barrier.srcAccessMask = srcAccess;
    barrier.dstStageMask = stages;
    barrier.dstAccessMask = access;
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
    return true;
}

void BarrierTracker::BufferToHost(VkCommandBuffer commands, VkBuffer buffer)
{
    std::lock_guard<std::mutex> lock(lock_);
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
