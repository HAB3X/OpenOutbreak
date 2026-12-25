#pragma once

// The one place that records Vulkan barriers and image layout changes (docs/vulkan.md). Every image the Vulkan device makes is
// known here; the device says how it is about to use it (a layout, the pipeline stages, the memory access) and the tracker
// records the barrier that use needs after the last one, or none. Nothing else calls vkCmdPipelineBarrier2.
//
// The renderer's thread and the window's presenter (the render thread's and the main thread's command buffers) use the one tracker:
// each call is locked, so the tables are never touched by two at once. Which order the two threads' command buffers run in is
// the queue's, set by the timeline semaphores between them (vulkangpu.h), not this class's.
//
// An image is tracked whole (all its levels and layers move together): the device keeps a mipmapped texture in one layout for
// all its levels (a compute pass writes any level in GENERAL, a draw reads every level in SHADER_READ_ONLY), so one state is
// enough. A buffer is tracked the same way without a layout.

#include "common.h"
#include "vulkanapi.h"

#include <mutex>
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

    // Several images' next uses at once (a draw's texture, targets and copies): each image's barrier is worked out as Use does, and
    // all of them are recorded in one vkCmdPipelineBarrier2, which is the same dependency as one call each and costs the driver
    // one. A request names an image once. False (and nothing recorded) when an image isn't known
    struct Request
    {
        VkImage image;
        ImageUse use;
    };
    bool UseMany(VkCommandBuffer commands, const Request* requests, u32 count);

    // The same for a buffer (a new one has nothing before it; a use after nothing at all records no barrier)
    void AddBuffer(VkBuffer buffer);
    void ForgetBuffer(VkBuffer buffer);
    bool UseBuffer(VkCommandBuffer commands, VkBuffer buffer, VkPipelineStageFlags2 stages, VkAccessFlags2 access);

    // A buffer the GPU's copy wrote, for the CPU to read once the queue's fence has been waited for
    void BufferToHost(VkCommandBuffer commands, VkBuffer buffer);

    // Barrier commands recorded so far (tests), and the image and buffer barriers they held (a UseMany's one command has several)
    u32 Recorded() const
    {
        std::lock_guard<std::mutex> lock(lock_);
        return recorded_;
    }
    u32 RecordedBarriers() const
    {
        std::lock_guard<std::mutex> lock(lock_);
        return recordedBarriers_;
    }
    // Whether an access mask has any write in it
    static bool Writes(VkAccessFlags2 access);

private:
    // What the uses of one resource so far leave for the next to wait for
    struct Hazard
    {
        // The last write (or layout change) and what it is made visible to since: later uses wait for it
        VkPipelineStageFlags2 writeStages = 0;
        VkAccessFlags2 writeAccess = 0;
        // The reads since that write, with the access each made visible to: a write waits for them, and a read inside what
        // has been made visible needs no barrier
        VkPipelineStageFlags2 readStages = 0;
        VkAccessFlags2 readAccess = 0;
    };

    struct State
    {
        VkImageAspectFlags aspect = 0;
        VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
        Hazard hazard;
    };

    // The wait a use needs (false: none) and the hazard as it stands after the use
    static bool Plan(Hazard& hazard, bool layoutChange, VkPipelineStageFlags2 stages, VkAccessFlags2 access,
                     VkPipelineStageFlags2* srcStages, VkAccessFlags2* srcAccess);

    PFN_vkCmdPipelineBarrier2 record_;
    mutable std::mutex lock_;
    std::unordered_map<VkImage, State> images_;
    std::unordered_map<VkBuffer, Hazard> buffers_;
    u32 recorded_ = 0;
    u32 recordedBarriers_ = 0;
};
}
