#pragma once

// The hardware renderer's Vulkan device (gpudevice.h), built when PS2_VULKAN is on (docs/vulkan.md). Step V1 of
// docs/research/vulkan-renderer-plan.md: it starts, makes colour targets, clears one and reads a pixel back. What isn't built
// yet fails where it is called, with a line saying so in the log: it returns false or nothing, never a made-up result.

#include "gpudevice.h"
#include "vulkanapi.h"
#include "vulkanbarriers.h"

#include <string>
#include <unordered_map>

namespace NativeGraphics
{
// How a batch's blend could be read from the destination on this GPU (the plan's ladder, best first)
enum class BlendPath : u32
{
    PixelInterlock,
    RasterizationOrder,
    CopyOfTarget,
};

class VulkanDevice : public GpuDevice
{
public:
    explicit VulkanDevice(HardwareStats& stats) : stats_(stats) {}
    ~VulkanDevice() override;

    // PS2_VULKAN_VALIDATION=1: the validation layer (with synchronisation validation) on, and Init fails where it isn't there
    bool Init() override;
    void MakeCurrent() override {}
    // False until V3's shader reads the destination
    bool ReadsDestination() const override { return false; }
    u32 MaxTargetSize() const override { return maxImageSize_; }

    bool MakeTarget(Target& target) override;
    void FreeTarget(Target& target) override;
    void ClearDepth(Target& target) override;
    bool Pending(const Target&) override { return false; }
    void Resolve(Target&) override {}
    TextureId CopyTarget(Target& target) override;
    bool ReadTargetPixel(Target& target, u32 x, u32 y, u32* value) override;
    void ReadTargetScaled(Target& target, std::vector<u32>& pixels) override;
    void DropCopies() override {}

    void InitMemory(const LayoutTables& tables) override;
    void UploadMemory(const Gs::PageSet& pages, const u8* memory) override;
    void ReadMemory(const Gs::PageSet& pages, u8* out) override;
    void MemoryFromTarget(Target& target, const Gs::PageSet& pages) override;
    void TargetFromMemory(Target& target, const Gs::PageSet& pages, const Rect& rect) override;
    void MergeWrites(const Gs::PageSet& pages, const u8* memory, const std::vector<MergeGroup>& groups) override;

    TextureId MakeTexture(const u32* widths, const u32* heights, u32 levels) override;
    void UploadTexture(TextureId texture, u32 level, const Rect& rect, const u32* texels, u32 stride) override;
    TextureId MakeImage(u32 width, u32 height, const u32* pixels) override;
    void FreeTexture(TextureId texture) override;
    void DecodeLevels(TextureId texture, const DecodeJob& job) override;
    TextureId MakeUpscaled(TextureId source, u32 width, u32 height, u32 scale) override;

    void DrawBatch(const BatchKey& key, const std::vector<HwVertex>& vertexes, const std::vector<BatchShape>& shapes) override;

    TextureId MergeCircuits(const CircuitPicture* circuits, u32 width, u32 height, f32 alp, bool ownAlpha, u32 background) override;
    void ReadPicture(const Picture& picture, std::vector<u32>& pixels) override;
    bool CopyPicture(const Picture& picture, u32 slot, void* drawnFence, ShownTexture* shown) override;
    void PictureDone() override {}
    void Finish() override;
    double GpuSeconds() const override { return -1.0; }

    // V1's own: a colour target set to one colour (red, green, blue, alpha, 0 to 1)
    bool ClearColour(Target& target, const f32 rgba[4]);

    // Why Init failed when this machine has no usable Vulkan (no library, no driver, no device that can do it); empty for any
    // other failure, and when Init has worked
    const std::string& SkipReason() const { return skipReason_; }
    const std::string& DeviceName() const { return deviceName_; }
    BlendPath Blending() const { return blendPath_; }
    static const char* BlendPathName(BlendPath path);
    // What the device found about blending (logged by Init too)
    bool HasPixelInterlock() const { return pixelInterlock_; }
    bool HasRasterizationOrder() const { return rasterizationOrder_; }
    bool HasDualSource() const { return dualSource_; }
    // Barriers the tracker has recorded, and calls of methods that aren't built yet (each also logged)
    u32 BarriersRecorded() const { return barriers_ != nullptr ? barriers_->Recorded() : 0; }
    u32 NotBuiltCalls() const { return notBuilt_; }
    // The validation layer's warnings and errors since the process started (any device; each was also logged)
    static u32 ValidationMessages();

private:
    struct Image
    {
        VkImage image = VK_NULL_HANDLE;
        VkDeviceMemory memory = VK_NULL_HANDLE;
        u32 width = 0;
        u32 height = 0;
    };

    struct Staging
    {
        VkBuffer buffer = VK_NULL_HANDLE;
        VkDeviceMemory memory = VK_NULL_HANDLE;
        void* mapped = nullptr;
    };

    bool LoadLibrary();
    bool MakeInstance();
    bool ChoosePhysicalDevice();
    bool MakeLogicalDevice();
    void QueryBlending(const std::vector<std::string>& extensions);
    bool MakeCommands();
    void Destroy();

    bool Check(VkResult result, const char* what);
    bool AllocateMemory(const VkMemoryRequirements& need, VkMemoryPropertyFlags wanted, VkMemoryPropertyFlags required,
                        VkDeviceMemory* memory);
    bool MakeStaging(VkDeviceSize bytes, Staging& staging);
    void FreeStaging(Staging& staging);
    void FreeImage(TextureId id);
    Image* ImageOf(TextureId id);
    bool BeginCommands();
    bool SubmitAndWait();
    bool ReadRegion(Image& image, u32 x, u32 y, u32 width, u32 height, u32* pixels);
    void NotBuilt(const char* what, const char* step);

    HardwareStats& stats_;
    Vk::Functions fn_;
    // The Vulkan library: SDL's (SDL_Vulkan_LoadLibrary, when SDL's video is up) or one this opened itself
    bool sdlLibrary_ = false;
    void* library_ = nullptr;

    VkInstance instance_ = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT messenger_ = VK_NULL_HANDLE;
    bool validation_ = false;
    VkPhysicalDevice physical_ = VK_NULL_HANDLE;
    VkPhysicalDeviceMemoryProperties memory_{};
    VkDevice device_ = VK_NULL_HANDLE;
    u32 queueFamily_ = 0;
    VkQueue queue_ = VK_NULL_HANDLE;
    VkCommandPool pool_ = VK_NULL_HANDLE;
    VkCommandBuffer commands_ = VK_NULL_HANDLE;
    VkFence fence_ = VK_NULL_HANDLE;
    std::unique_ptr<Vk::BarrierTracker> barriers_;

    u32 maxImageSize_ = 0;
    std::string deviceName_;
    std::string skipReason_;
    bool pixelInterlock_ = false;
    bool rasterizationOrder_ = false;
    bool dualSource_ = false;
    BlendPath blendPath_ = BlendPath::CopyOfTarget;

    std::unordered_map<TextureId, Image> images_;
    TextureId nextImage_ = 1;
    u32 notBuilt_ = 0;
};
}
