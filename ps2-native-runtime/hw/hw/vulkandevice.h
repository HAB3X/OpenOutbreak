#pragma once

// The hardware renderer's Vulkan device (gpudevice.h), built when PS2_VULKAN is on (docs/vulkan.md). Steps V2 and V3 of
// docs/research/vulkan-renderer-plan.md: targets, GS memory and its conversions, textures, and the draw (through the fragment
// shader pixel interlock) with the picture read back. What isn't built yet (the window: CopyPicture) fails where it is called,
// with a line saying so in the log: it returns false or nothing, never a made-up result.
//
// The work is recorded into a ring of command buffers with a fence each: the render thread records without waiting, a read back
// or Finish waits, and anything let go of is destroyed once the fence of the last command buffer that could use it has passed.
// Device memory comes from vulkanalloc.h's blocks. Every barrier and layout change goes through the one tracker
// (vulkanbarriers.h). The code is in four files: vulkandevice.cpp (start-up, the ring, memory, targets), vulkanmemory.cpp (GS
// memory and its conversions), vulkantexture.cpp (textures), vulkandraw.cpp (the draw, the circuits, the picture).

#include "gpudevice.h"
#include "vulkanalloc.h"
#include "vulkanapi.h"
#include "vulkanbarriers.h"
#include "vulkangpu.h"

#include <algorithm>
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <unordered_map>

namespace NativeGraphics
{
// What the device has done, for the whole run (docs/vulkan.md, "V5, part b"): what carries over from a CPU driver to a real GPU,
// since milliseconds on lavapipe say nothing about one. Logged when the device is let go of; the tests read it
struct VulkanCounts
{
    // Pictures finished (PictureDone), draws recorded, and how many used a specialised pipeline
    u64 frames = 0;
    u64 draws = 0;
    u64 drawsSpecialised = 0;
    // Command buffers sent to the queue
    u64 submits = 0;
    // Barrier commands recorded (vkCmdPipelineBarrier2) and the image and buffer barriers they held
    u64 barrierCommands = 0;
    u64 barriers = 0;
    // Pipelines made: all the draw's, and of those the specialised ones; the time they took (all threads added up), and the
    // specialised ones asked for that were not ready when their draw came (it used the general pipeline)
    u64 pipelinesBuilt = 0;
    u64 pipelinesSpecialised = 0;
    u64 pipelineMicroseconds = 0;
    u64 drawsWaitingForPipeline = 0;
    // Descriptor sets allocated, and draws that used one a draw before them had made
    u64 descriptorSets = 0;
    u64 descriptorSetsReused = 0;
    // Bytes the CPU wrote into staging, and the uniform bytes a draw didn't write because the draw before it had the same
    u64 bytesStaged = 0;
    u64 bytesNotStaged = 0;
};

class VulkanDevice : public GpuDevice
{
public:
    // renderer: this device is for the hardware renderer, which draws with it: Init then fails (and says why) where the GPU has no
    // blending path (vulkanblend.h). The tests make it without, to run the rest of the device on any GPU
    // gpu: the instance and device to use (the window's presenter shares them: vulkangpu.h); none: the device makes its own
    explicit VulkanDevice(HardwareStats& stats, bool renderer = false, std::shared_ptr<VulkanGpu> gpu = nullptr)
        : stats_(stats), renderer_(renderer), gpu_(std::move(gpu))
    {
    }
    ~VulkanDevice() override;

    // PS2_VULKAN_VALIDATION=1: the validation layer (with synchronisation validation) on, and Init fails where it isn't there
    bool Init() override;
    void MakeCurrent() override {}
    // Whether the draw shader reads the pixel it draws: by whichever blending path the GPU has (vulkanblend.h). The renderer's Init
    // refuses a GPU with none, so a renderer's device always says yes
    bool ReadsDestination() const override { return drawReady_; }
    // The feedback and copy paths don't order two fragments of one pixel: HwGs cuts a batch where two primitives can overlap
    bool SplitsAtOverlap() const override { return blendPath_ == BlendPath::Feedback || blendPath_ == BlendPath::CopyOfTarget; }
    u32 MaxTargetSize() const override { return maxImageSize_; }

    bool MakeTarget(Target& target) override;
    void FreeTarget(Target& target) override;
    // Depth is kept as the GS's own value (R32 uint), never as a float: there is no encoding to reverse, so nothing to do
    void ClearDepth(Target&) override {}
    // This device keeps no sums aside for a target (colour wrap is the shader's): nothing is ever pending
    bool Pending(const Target&) override { return false; }
    void Resolve(Target&) override {}
    TextureId CopyTarget(Target& target) override;
    bool ReadTargetPixel(Target& target, u32 x, u32 y, u32* value) override;
    void ReadTargetScaled(Target& target, std::vector<u32>& pixels) override;
    void DropCopies() override;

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
    // A picture's end: the work of its vblank sent to the GPU (nothing waits for it)
    void PictureDone() override;
    // Everything recorded so far done by the GPU (waited for)
    void Finish() override;
    // The GPU's busy time on the command buffers sent, from timestamps (negative where the queue has none)
    double GpuSeconds() const override;

    // V1's own: a colour target set to one colour (red, green, blue, alpha, 0 to 1)
    bool ClearColour(Target& target, const f32 rgba[4]);
    // V2's own: the command buffer being recorded sent to the GPU without waiting for it (the ring's submit; a read back, Finish and
    // a full buffer send it too)
    bool Flush() { return Submit(); }
    // V2's own: a level of a texture read back (GpuDevice has no read of a texture: the tests need one)
    bool ReadTexture(TextureId texture, u32 level, std::vector<u32>& pixels);

    // Why Init failed when this machine has no usable Vulkan (no library, no driver, no device that can do it); empty for any
    // other failure, and when Init has worked
    const std::string& SkipReason() const { return skipReason_; }
    const std::string& DeviceName() const { return deviceName_; }
    BlendPath Blending() const { return blendPath_; }
    static const char* BlendPathName(BlendPath path) { return VulkanGpu::BlendPathName(path); }
    // What the device found about blending (logged by Init too)
    bool HasPixelInterlock() const { return pixelInterlock_; }
    bool HasRasterizationOrder() const { return rasterizationOrder_; }
    bool HasDualSource() const { return dualSource_; }
    // Barriers the tracker has recorded, calls refused for what they were given
    // (each also logged)
    u32 BarriersRecorded() const { return barriers_ != nullptr ? barriers_->Recorded() : 0; }
    u32 RefusedCalls() const { return refused_; }
    // The descriptor pools the open slots hold in all (tests: a draw-heavy run makes more), and the sets a pool holds (tests make
    // it small to see the pools grow; the default is PoolSets)
    u32 DescriptorPools() const;
    void SetPoolSets(u32 sets) { poolSets_ = std::max(sets, 1u); }
    // Draws recorded (tests)
    u32 DrawsRecorded() const { return draws_; }
    // The counts so far (the pipelines made on the background thread are included as far as they have finished)
    VulkanCounts Counts() const;
    // The counts on the log (at the end, and every PS2_VULKAN_COUNTS pictures when that is set: the program leaves without letting the
    // device go, so a run's counts are read from the last of these)
    void LogCounts() const;
    // Whether the specialised pipelines are made as a draw first needs them and waited for (PS2_VULKAN_SPECIALISE=sync: the tests), made on
    // a background thread while the general pipeline draws (the default), or not at all (=off)
    bool SpecialisesInBackground() const { return specialise_ == Specialise::Background; }
    bool Specialises() const { return specialise_ != Specialise::Off; }
    // Whether the graphics card was lost (the log says when and where)
    bool GpuLost() const { return Lost(); }
    // Whether a draw reuses the descriptor set and the constants of the draw before it when they are the same (on; PS2_VULKAN_REUSE=off
    // turns it off, to measure what it saves and to test the pools with a set for each draw)
    void SetReuse(bool on) { reuse_ = on; }
    // Waits until every specialised pipeline asked for has been made (tests: so the next draws use them)
    void WaitForPipelines();
    // The validation layer's warnings and errors since the process started (any device; each was also logged)
    static u32 ValidationMessages() { return VulkanGpu::ValidationMessages(); }

    // What the ring and the memory have done (tests): command buffers submitted, how many are in flight now, the ring's size,
    // destroys waiting for a fence, the device memory allocator's memory objects and pieces, and all it asked the device for
    u32 Submits() const { return static_cast<u32>(serial_); }
    u32 InFlight() const;
    static constexpr u32 RingSize = 3;
    u32 PendingDestroys() const { return static_cast<u32>(retired_.size()); }
    u32 MemoryObjects() const { return allocator_ != nullptr ? allocator_->MemoryObjects() : 0; }
    u32 MemoryPieces() const { return allocator_ != nullptr ? allocator_->Pieces() : 0; }
    u32 MemoryAllocations() const { return allocator_ != nullptr ? allocator_->TotalAllocations() : 0; }
    // The texture's number of levels (tests; 0 for a texture the device doesn't have), and the textures and targets held
    u32 TextureLevels(TextureId texture) const;
    u32 ImageCount() const { return static_cast<u32>(images_.size()); }

private:
    struct Image
    {
        VkImage image = VK_NULL_HANDLE;
        Vk::MemoryPiece memory;
        // All the levels (sampling), and each level alone (a compute shader writing it)
        VkImageView view = VK_NULL_HANDLE;
        std::vector<VkImageView> levelViews;
        VkFormat format = VK_FORMAT_UNDEFINED;
        u32 width = 0;
        u32 height = 0;
        u32 levels = 1;
        bool depth = false;
    };

    struct Buffer
    {
        VkBuffer buffer = VK_NULL_HANDLE;
        Vk::MemoryPiece memory;
        VkDeviceSize size = 0;
        // The CPU's address when it is host memory
        u8* mapped = nullptr;
    };

    // One command buffer of the ring, with what it owns until its fence has passed: the staging the CPU wrote for it and the
    // descriptor sets it uses
    struct Slot
    {
        VkCommandBuffer commands = VK_NULL_HANDLE;
        VkFence fence = VK_NULL_HANDLE;
        bool inFlight = false;
        // The submission it holds (or last held)
        u64 serial = 0;
        // The descriptor sets this recording has made for draws, by what they bind (the pools are reset with the slot), and the
        // uniforms the last draw staged (the next draw's are the same often)
        std::unordered_map<std::string, VkDescriptorSet> drawSets;
        VkBuffer lastUniformBuffer = VK_NULL_HANDLE;
        VkDeviceSize lastUniformOffset = 0;
        std::string lastUniform;
        Buffer staging;
        VkDeviceSize stagingUsed = 0;
        std::vector<VkDescriptorPool> pools;
        u32 pool = 0;
        u32 setsInPool = 0;
        // What has been recorded into it since it was opened (barriers, dispatches): a full one is sent
        u32 operations = 0;
        // Its two timestamps (the start and the end of the buffer), and whether this submission wrote them
        VkQueryPool timestamps = VK_NULL_HANDLE;
        bool timed = false;
    };

    // A public method's work in the open command buffer: when the outermost one ends and the buffer is full, it is sent
    class OperationScope
    {
    public:
        explicit OperationScope(VulkanDevice& device) : device_(device) { device_.scopes_++; }
        ~OperationScope()
        {
            if (--device_.scopes_ == 0)
            {
                device_.SubmitIfFull();
            }
        }
        OperationScope(const OperationScope&) = delete;
        OperationScope& operator=(const OperationScope&) = delete;

    private:
        VulkanDevice& device_;
    };

    // A compute kernel: its pipeline and the layout of its descriptors
    struct Kernel
    {
        VkDescriptorSetLayout layout = VK_NULL_HANDLE;
        VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
        VkPipeline pipeline = VK_NULL_HANDLE;
    };

    // One descriptor of a dispatch
    struct Bind
    {
        VkDescriptorType type = VK_DESCRIPTOR_TYPE_MAX_ENUM;
        VkBuffer buffer = VK_NULL_HANDLE;
        VkDeviceSize offset = 0;
        VkDeviceSize range = 0;
        VkImageView view = VK_NULL_HANDLE;
        VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
    };

    enum KernelId : u32
    {
        KernelMemoryFromTarget32,
        KernelMemoryFromTarget16,
        KernelMemoryFromTargetDepth,
        KernelTargetFromMemory32,
        KernelTargetFromMemory16,
        KernelTargetFromMemoryDepth,
        KernelMergeWrites,
        KernelDecodeLevel,
        KernelUpscale,
        KernelMipDown,
        KernelMergeCircuits,
        KernelCount,
    };

    // Where staged bytes are (a buffer and the offset in it)
    struct Staged
    {
        VkBuffer buffer = VK_NULL_HANDLE;
        VkDeviceSize offset = 0;
        // The buffer's size
        VkDeviceSize bufferSize = 0;
    };

    // Start-up (vulkandevice.cpp)
    bool MakeCommands();
    bool MakeKernels();
    bool MakeKernel(KernelId id, const char* shader, std::initializer_list<VkDescriptorType> bindings);
    // The draw's parts (vulkandraw.cpp): its descriptor layout, shaders, blank images and timestamps
    bool MakeDraw();
    void DestroyDraw();
    void Destroy();
    bool Check(VkResult result, const char* what);
    // The graphics card stopped answering (VulkanGpu::MarkLost)
    bool Lost() const { return gpu_ != nullptr && gpu_->lost.load(); }

    // The ring: commands are recorded into the open slot; Submit sends it; WaitIdle waits for everything sent
    VkCommandBuffer Commands();
    bool Submit();
    bool WaitIdle();
    void SubmitIfFull();
    void Collect();
    bool WaitSlot(Slot& slot);
    // Destroy something once the commands recorded so far (and any in flight) have finished
    void Retire(std::function<void()> release);
    u64 RetireSerial() const;

    // Memory and objects
    bool MakeBuffer(VkDeviceSize size, VkBufferUsageFlags usage, Vk::MemoryUse use, bool tracked, Buffer& buffer);
    void FreeBuffer(Buffer& buffer, bool tracked, bool now);
    bool MakeImageObject(u32 width, u32 height, u32 levels, VkFormat format, VkImageUsageFlags usage, bool storageViews, bool depth,
                         TextureId* id);
    void FreeImage(TextureId id);
    Image* ImageOf(TextureId id);
    const Image* ImageOf(TextureId id) const;
    // The staging offset is a multiple of the alignment (0: the staging alignment, which is a power of two)
    bool Stage(const void* data, size_t bytes, Staged* staged, VkDeviceSize alignment = 0);
    bool StageSpace(size_t bytes, u8** where, Staged* staged, VkDeviceSize alignment = 0);
    bool EnsureReadback(VkDeviceSize bytes);

    // Barriers through the tracker (vulkanbarriers.h), for the open command buffer
    bool UseImage(const Image& image, VkImageLayout layout, VkPipelineStageFlags2 stages, VkAccessFlags2 access);
    bool UseBuffer(const Buffer& buffer, VkPipelineStageFlags2 stages, VkAccessFlags2 access);

    // A compute dispatch: its descriptors made and bound
    bool Dispatch(KernelId kernel, const Bind* binds, u32 count, u32 groupsX, u32 groupsY);
    static Bind BufferBind(VkDescriptorType type, VkBuffer buffer, VkDeviceSize offset, VkDeviceSize range);
    static Bind ImageBind(VkDescriptorType type, VkImageView view, VkImageLayout layout);
    // A block of uniform bytes staged and bound
    bool StageUniform(const void* data, size_t bytes, Bind* bind);

    bool ReadRegion(Image& image, u32 level, u32 x, u32 y, u32 width, u32 height, u32* pixels);
    void Refused(const char* what);
    // A descriptor set of a layout from the open slot's pools (a new pool when the pool is full)
    bool AllocateSet(VkDescriptorSetLayout layout, VkDescriptorSet* set);

    // GS memory's copy and tables let go of (vulkanmemory.cpp)
    void FreeMemoryObjects();
    // A texture's mipmap levels made from level 0 (vulkantexture.cpp)
    bool MakeMipmaps(const Image& image);
    // A sampler for a batch's filters and wrap modes (made once), and the draw's pipeline for a topology (made when first drawn)
    VkSampler SamplerFor(const BatchKey& key);
    // The general pipeline for a topology (an attachment path's has a depth attachment or not): made when the draw is made, so no
    // draw waits for it. A specialised one (the draw's features compiled in) when it is ready, else the general one, which is
    // asked for in the background (vulkandraw.cpp)
    VkPipeline PipelineFor(Topology topology, bool withDepth);
    VkPipeline BuildDrawPipeline(u32 topologyIndex, bool withDepth, const u32* specialisation);
    VkPipeline SpecialisedPipeline(u32 topologyIndex, bool withDepth, const u32* specialisation, VkPipeline general);
    void StopPipelineThread();
    // The timestamps of a slot's command buffer read once its fence has passed
    void ReadTimestamps(Slot& slot);

    HardwareStats& stats_;
    Vk::Functions fn_;
    // The instance and device (shared with the window's presenter); what follows is its handles and limits, copied at Init
    std::shared_ptr<VulkanGpu> gpu_;
    VkPhysicalDevice physical_ = VK_NULL_HANDLE;
    VkPhysicalDeviceMemoryProperties memory_{};
    VkDevice device_ = VK_NULL_HANDLE;
    u32 queueFamily_ = 0;
    VkQueue queue_ = VK_NULL_HANDLE;
    VkCommandPool pool_ = VK_NULL_HANDLE;
    // The one tracker (the gpu's: the presenter's images are in it too)
    Vk::BarrierTracker* barriers_ = nullptr;
    std::unique_ptr<Vk::DeviceAllocator> allocator_;

    // The ring. serial_ counts the submissions made; the open slot (recording_) will hold submission serial_ + 1; completed_ is
    // the newest submission every earlier one of which has finished
    Slot slots_[RingSize];
    struct DrawPipelines;
    std::shared_ptr<DrawPipelines> pipelines_;
    enum class Specialise : u32
    {
        Off,
        Sync,
        Background,
    };
    Specialise specialise_ = Specialise::Background;
    bool reuse_ = true;
    // Command buffers sent before PS2_VULKAN_LOSE_AFTER stops them (0: never)
    u64 loseAfter_ = 0;
    int recording_ = -1;
    u32 scopes_ = 0;
    u32 next_ = 0;
    u64 serial_ = 0;
    u64 completed_ = 0;
    struct Retired
    {
        u64 serial;
        std::function<void()> release;
    };
    std::vector<Retired> retired_;
    // The alignment staged data is given (a uniform or storage buffer's offset must be a multiple of the device's)
    VkDeviceSize stagingAlignment_ = 256;
    VkDeviceSize maxStorageRange_ = 0;
    Buffer readback_;

    // The timeline semaphore each submission signals with its serial: the presenter waits for a copy's value before it draws it
    VkSemaphore timeline_ = VK_NULL_HANDLE;
    // What the next submission waits for first (the presenter's drawing of a slot a copy is about to overwrite)
    std::vector<VkSemaphoreSubmitInfo> waits_;
    // The hand-over's three slots (CopyPicture): a texture each and what the presenter is given of it
    struct ShownSlot
    {
        TextureId image = 0;
        VulkanShown shown;
    };
    ShownSlot shownSlots_[3];

    Kernel kernels_[KernelCount];

    u32 maxImageSize_ = 0;
    std::string deviceName_;
    std::string skipReason_;
    bool renderer_ = false;
    bool drawReady_ = false;
    bool fragmentStores_ = false;
    bool pixelInterlock_ = false;
    bool rasterizationOrder_ = false;
    bool dualSource_ = false;
    BlendPath blendPath_ = BlendPath::None;

    std::unordered_map<TextureId, Image> images_;
    TextureId nextImage_ = 1;
    // CopyTarget's textures by size and kind: (width, height, depth) -> texture
    std::map<std::tuple<u32, u32, bool>, TextureId> copies_;
    u32 refused_ = 0;
    u32 draws_ = 0;
    // Log the counts every this many pictures (0: not)
    u32 countsEvery_ = 0;
    // The pictures between saves of the pipeline cache
    static constexpr u64 SaveCacheEvery = 600;
    // The counts (VulkanCounts), the ones the compile thread adds to atomic
    VulkanCounts counts_;
    std::atomic<u64> pipelinesBuilt_{0};
    std::atomic<u64> pipelinesSpecialised_{0};
    std::atomic<u64> pipelineMicroseconds_{0};
    u32 poolSets_ = 256;
    // Timestamps: the queue's valid bits (0: none), the tick's length in nanoseconds, and the busy time added up
    u32 timestampBits_ = 0;
    f32 timestampPeriod_ = 0.0f;
    std::atomic<u64> busyNanoseconds_{0};

    // The draw (vulkandraw.cpp): one descriptor layout and pipeline layout, the shaders, a pipeline for each topology, the
    // samplers made, and the images a draw binds when it has no texture, no depth target or no depth copy
    VkDescriptorSetLayout drawLayout_ = VK_NULL_HANDLE;
    VkPipelineLayout drawPipelineLayout_ = VK_NULL_HANDLE;
    VkShaderModule drawVertex_ = VK_NULL_HANDLE;
    // The fragment shader of the path (the attachment path has one with the depth target and one without)
    VkShaderModule drawFragment_[2] = {};
    // A pipeline for each topology (triangles, lines) and, for the attachment path, with and without the depth target
    VkPipeline drawPipelines_[2][2] = {};
    // The compute kernels' and the draw's pipelines are made with the gpu's cache
    VkPipelineCache pipelineCache_ = VK_NULL_HANDLE;
    std::map<u32, VkSampler> samplers_;
    TextureId blank_ = 0;
    TextureId blankWords_ = 0;
    TextureId blankDepth_ = 0;
    // The merged picture of MergeCircuits
    TextureId merged_ = 0;

    // GS memory's copy and the layout tables (InitMemory)
    Buffer gsMemory_;
    Buffer forward_[5];
    Buffer inverse_[5];
    bool memoryReady_ = false;
};
}
