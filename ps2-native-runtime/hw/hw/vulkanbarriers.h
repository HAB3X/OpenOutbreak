#pragma once

// The one place that records Vulkan barriers and image layout changes (docs/vulkan.md). Every image the Vulkan device makes is
// known here; the device says how it is about to use it (a layout, the pipeline stages, the memory access) and the tracker
// records the barrier that use needs after the last one, or none. Nothing else calls vkCmdPipelineBarrier2.
//
// An image is tracked whole (all its levels and layers move together): enough while targets have one level and one layer.

#include "common.h"
#include "vulkanapi.h"

#include <unordered_map>

namespace NativeGraphics::Vk
{
// How an image is about to be used
struct ImageUse
{
    VkImageLayout layout;
    VkPipelineStageFlags2 stages;
    VkAccessFlags2 access;
};

class BarrierTracker
{
public:
    explicit BarrierTracker(PFN_vkCmdPipelineBarrier2 record) : record_(record) {}

    // A new image (its contents and layout undefined), and let go of
    void Add(VkImage image, VkImageAspectFlags aspect);
    void Forget(VkImage image);

    // The barrier the image's next use needs, recorded in the command buffer, which also makes the layout change. False for an
    // image the tracker doesn't know
    bool Use(VkCommandBuffer commands, VkImage image, const ImageUse& next);

    // A buffer the GPU's copy wrote, for the CPU to read once the queue's fence has been waited for
    void BufferToHost(VkCommandBuffer commands, VkBuffer buffer);

    // Barriers recorded so far (tests)
    u32 Recorded() const { return recorded_; }
    // Whether an access mask has any write in it
    static bool Writes(VkAccessFlags2 access);

private:
    struct State
    {
        VkImageAspectFlags aspect = 0;
        VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
        // The last write (or layout change) and what it is made visible to since: later uses wait for it
        VkPipelineStageFlags2 writeStages = 0;
        VkAccessFlags2 writeAccess = 0;
        // The reads since that write, with the access each made visible to: a write waits for them, and a read inside what
        // has been made visible needs no barrier
        VkPipelineStageFlags2 readStages = 0;
        VkAccessFlags2 readAccess = 0;
    };

    PFN_vkCmdPipelineBarrier2 record_;
    std::unordered_map<VkImage, State> images_;
    u32 recorded_ = 0;
};
}
