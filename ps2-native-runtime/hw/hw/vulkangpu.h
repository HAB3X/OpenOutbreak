#pragma once

// The Vulkan instance and device the renderer and the window's presenter share (docs/vulkan.md), one for the program as Metal's
// is (metalshared.h): the renderer (vulkandevice.h) draws the game and copies each shown picture into a texture of its own, and
// the presenter (the runtime's presentvk.cpp) draws that texture into the window. They run on two threads and one queue, so the
// queue has a lock, the one barrier tracker has a lock, and the order between the renderer's copy and the presenter's drawing
// goes through a timeline semaphore (the renderer's: the copy is done) and one here (the presenter's: the drawing is done).
//
// Made the first time it's asked for (any thread), by the presenter when there is a window (so the instance has the window
// system's extensions and the queue can present to the window's surface) or by the renderer when there isn't (a replay with no
// window). Everything it makes is let go of with the last one that holds it.

#include "common.h"
#include "vulkanapi.h"
#include "vulkanbarriers.h"
#include "vulkanblend.h"

#include <SDL3/SDL.h>

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace NativeGraphics
{
// What a ShownTexture's `vulkan` points at (hwgs.h): a copy of the shown picture the renderer made for the window. The presenter
// samples it in the layout SHADER_READ_ONLY_OPTIMAL once `copied` (the renderer's timeline semaphore) has reached `copiedValue`,
// and the renderer leaves it alone until the presenter's own semaphore (VulkanGpu::presented) has reached the value Present gave
struct VulkanShown
{
    VkImage image = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    u32 width = 0;
    u32 height = 0;
    VkSemaphore copied = VK_NULL_HANDLE;
    u64 copiedValue = 0;
};

class VulkanGpu
{
public:
    // The instance, the device and its queue. renderer: it is for the hardware renderer, which draws with it, so it isn't made
    // (and says why) where the GPU has no blending path (vulkanblend.h); the tests make it without, to run the rest of the device
    // on any GPU. window: the window whose surface the queue must be
    // able to present to (null: no window, no swapchain). Null when it can't be made; skipReason says why when this machine has no
    // usable Vulkan
    static std::shared_ptr<VulkanGpu> Make(bool renderer, SDL_Window* window, std::string* skipReason);
    // The one for the program: the one alive if there is one, else made (and kept for the next to ask)
    static std::shared_ptr<VulkanGpu> Shared(SDL_Window* window, std::string* skipReason);
    ~VulkanGpu();
    VulkanGpu(const VulkanGpu&) = delete;
    VulkanGpu& operator=(const VulkanGpu&) = delete;

    // The validation layer's warnings and errors since the process started (any device; each was also logged)
    static u32 ValidationMessages();
    static const char* BlendPathName(BlendPath path) { return NativeGraphics::BlendPathName(path); }
    // The settings folder, given before the gpu is made: the pipeline cache is kept in it (vulkan_pipelines.cache; $PS2_VULKAN_CACHE
    // names another file) and so is the note that the GPU was lost (vulkan_lost.txt)
    static void SetSettingsFolder(const std::string& folder);
    // Whether the note is there, and what it says (when and where the GPU stopped answering); the note is taken away
    static bool LostLastTime(const std::string& folder, std::string* what);
    static void ForgetLost(const std::string& folder);
    // The GPU stopped answering (VK_ERROR_DEVICE_LOST, in `where`): said once on the log with what happens next, the note written, and
    // from then on the renderer's device and the presenter do nothing and wait for nothing. The program goes on (no picture) and the
    // next start uses OpenGL. The tests can cause it: PS2_VULKAN_LOSE_AFTER=n sends no more command buffers after the n-th
    void MarkLost(const char* where);
    std::atomic<bool> lost{false};

    // The pipeline cache the draw's and the kernels' pipelines are made with: filled from the cache file when this GPU and driver wrote
    // it (SetPipelineCacheFile, or $PS2_VULKAN_CACHE), written back when the program's Vulkan is let go of and now and then in
    // between (SavePipelineCache), so a later start makes no pipeline from nothing. Null with no file: the cache is made empty, in
    // memory only
    VkPipelineCache pipelineCache = VK_NULL_HANDLE;
    // Written to the file now when it has pipelines it didn't have when it was read or last written (false: nothing to write, or no file)
    bool SavePipelineCache();
    // The bytes the cache held when it was read (0: no file, or not this GPU's)
    size_t pipelineCacheLoaded = 0;

    // The window's surface, destroyed now (the presenter does it before its window goes: SDL's rule); no-op when there is none
    void DestroySurface();

    Vk::Functions fn;
    VkInstance instance = VK_NULL_HANDLE;
    VkPhysicalDevice physical = VK_NULL_HANDLE;
    VkPhysicalDeviceMemoryProperties memory{};
    // The most bytes of push constants a pipeline may have (the window's drawing uses 128: the minimum any device has)
    u32 maxPushConstants = 0;
    VkDevice device = VK_NULL_HANDLE;
    u32 queueFamily = 0;
    VkQueue queue = VK_NULL_HANDLE;
    // The window's surface (null: none) and what the device can do with it
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    bool swapchain = false;
    bool validation = false;

    std::string deviceName;
    u32 maxImageSize = 0;
    bool fragmentStores = false;
    bool drawReady = false;
    bool pixelInterlock = false;
    bool rasterizationOrder = false;
    // VK_KHR_dynamic_rendering_local_read: input attachments inside dynamic rendering (the attachment path needs it)
    bool localRead = false;
    bool dualSource = false;
    // The path chosen (vulkanblend.h): None when the GPU has none, and then drawReady is false
    BlendPath blendPath = BlendPath::None;
    u32 vendorId = 0;
    // Why there is no path (when blendPath is None)
    std::string blendReason;
    u32 timestampBits = 0;
    f32 timestampPeriod = 0.0f;
    VkDeviceSize stagingAlignment = 256;
    // The most a storage buffer descriptor can cover (a draw's vertexes are read from the staging buffer through one)
    VkDeviceSize maxStorageRange = 0;

    // The queue is one: whoever submits or presents holds this (the renderer on the render thread, the presenter on the main one)
    std::mutex queueLock;
    // Every image and buffer's barriers (locked inside): the renderer's, the presenter's, and the hand-over's pictures in between
    Vk::BarrierTracker& Barriers() { return *barriers_; }
    // A timeline semaphore the presenter signals as its drawing of a frame is done (its value is the frame's number, and the
    // Present's fence); the renderer waits for it before it copies into a picture slot the window was drawing
    VkSemaphore presented = VK_NULL_HANDLE;

private:
    VulkanGpu() = default;
    bool LoadLibrary();
    bool MakeInstance(SDL_Window* window);
    bool ChoosePhysicalDevice(bool renderer);
    void QueryBlending(const std::vector<std::string>& extensions);
    bool MakeLogicalDevice(bool renderer);
    void MakePipelineCache();
    bool Check(VkResult result, const char* what);

    // The Vulkan library: SDL's (SDL_Vulkan_LoadLibrary, when SDL's video is up) or one this opened itself
    bool sdlLibrary_ = false;
    void* library_ = nullptr;
    VkDebugUtilsMessengerEXT messenger_ = VK_NULL_HANDLE;
    std::string skipReason_;
    std::unique_ptr<Vk::BarrierTracker> barriers_;
    std::string cacheFile_;
    std::mutex cacheLock_;
    bool cacheDirty_ = false;
    size_t cacheSaved_ = 0;
    u32 vendorForCache_ = 0;
    u32 deviceForCache_ = 0;
    u8 cacheUuid_[16] = {};
};
}
