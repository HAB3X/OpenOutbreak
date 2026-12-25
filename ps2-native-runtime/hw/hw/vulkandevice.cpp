// The hardware renderer's Vulkan device, steps V2 and V3 (vulkandevice.h, docs/vulkan.md): start-up, the command buffer ring,
// device memory, targets and the V1 reads. Everything here is written from the Vulkan specification and headers.
#include "vulkandevice.h"

#include "vulkanshaders.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace NativeGraphics
{
namespace
{
constexpr VkFormat TargetFormat = VK_FORMAT_R8G8B8A8_UNORM;
// A depth target holds the GS's depth value itself (up to 32 bits), as Metal's does
constexpr VkFormat DepthFormat = VK_FORMAT_R32_UINT;
// What a target is used for: drawn into (V3), sampled, written and read by the conversions' shaders, copied and read back
// (also read as an input attachment: the attachment path)
constexpr VkImageUsageFlags TargetUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT |
                                          VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT |
                                          VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
// The device memory blocks the allocator cuts up
constexpr VkDeviceSize MemoryBlockSize = 32ull * 1024 * 1024;
// The staging buffer's first size
constexpr VkDeviceSize FirstStagingSize = 2ull * 1024 * 1024;
// A command buffer is sent to the GPU when this much has been recorded into it (operations: barriers and dispatches) or staged
constexpr u32 MaxOperations = 128;
constexpr VkDeviceSize MaxStagedBytes = 32ull * 1024 * 1024;
}

VulkanDevice::~VulkanDevice() { Destroy(); }

bool VulkanDevice::Check(VkResult result, const char* what)
{
    if (result == VK_ERROR_DEVICE_LOST && gpu_ != nullptr)
    {
        gpu_->MarkLost(what);
    }
    // (once the card is lost every call after it fails too: the one line said why)
    if (result != VK_SUCCESS && !Lost())
    {
        std::fprintf(stderr, "graphics: Vulkan: %s failed (VkResult %d)\n", what, static_cast<int>(result));
        return false;
    }
    return result == VK_SUCCESS;
}

// ---- Start-up

bool VulkanDevice::MakeCommands()
{
    VkCommandPoolCreateInfo pool{};
    pool.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    pool.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    pool.queueFamilyIndex = queueFamily_;
    if (!Check(fn_.vkCreateCommandPool(device_, &pool, nullptr, &pool_), "vkCreateCommandPool"))
    {
        return false;
    }
    for (Slot& slot : slots_)
    {
        VkCommandBufferAllocateInfo allocate{};
        allocate.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocate.commandPool = pool_;
        allocate.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocate.commandBufferCount = 1;
        VkFenceCreateInfo fence{};
        fence.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        if (!Check(fn_.vkAllocateCommandBuffers(device_, &allocate, &slot.commands), "vkAllocateCommandBuffers") ||
            !Check(fn_.vkCreateFence(device_, &fence, nullptr, &slot.fence), "vkCreateFence"))
        {
            return false;
        }
        if (timestampBits_ != 0 && timestampPeriod_ > 0.0f)
        {
            VkQueryPoolCreateInfo query{};
            query.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
            query.queryType = VK_QUERY_TYPE_TIMESTAMP;
            query.queryCount = 2;
            if (!Check(fn_.vkCreateQueryPool(device_, &query, nullptr, &slot.timestamps), "vkCreateQueryPool"))
            {
                return false;
            }
        }
    }
    barriers_ = &gpu_->Barriers();
    // The timeline semaphore every submission signals with its number (a copy for the window is ready when it reaches the copy's)
    VkSemaphoreTypeCreateInfo timeline{};
    timeline.sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO;
    timeline.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE;
    VkSemaphoreCreateInfo semaphore{};
    semaphore.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    semaphore.pNext = &timeline;
    if (!Check(fn_.vkCreateSemaphore(device_, &semaphore, nullptr, &timeline_), "vkCreateSemaphore"))
    {
        return false;
    }

    Vk::MemoryBackend backend;
    backend.allocate = [this](u32 type, VkDeviceSize size, VkDeviceMemory* memory) {
        VkMemoryAllocateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        info.allocationSize = size;
        info.memoryTypeIndex = type;
        return Check(fn_.vkAllocateMemory(device_, &info, nullptr, memory), "vkAllocateMemory");
    };
    backend.release = [this](VkDeviceMemory memory) { fn_.vkFreeMemory(device_, memory, nullptr); };
    backend.map = [this](VkDeviceMemory memory, void** mapped) {
        return Check(fn_.vkMapMemory(device_, memory, 0, VK_WHOLE_SIZE, 0, mapped), "vkMapMemory");
    };
    allocator_ = std::make_unique<Vk::DeviceAllocator>(memory_, std::move(backend), MemoryBlockSize);
    return true;
}

// A compute kernel from the embedded shader of the name: its descriptors are the bindings in order (set 0, binding 0, 1, ...)
bool VulkanDevice::MakeKernel(KernelId id, const char* shader, std::initializer_list<VkDescriptorType> bindings)
{
    const Vk::ShaderBlob* blob = nullptr;
    for (size_t i = 0; i < Vk::ShaderBlobCount; i++)
    {
        if (std::strcmp(Vk::ShaderBlobs[i].name, shader) == 0)
        {
            blob = &Vk::ShaderBlobs[i];
        }
    }
    if (blob == nullptr)
    {
        std::fprintf(stderr, "graphics: Vulkan: the shader %s isn't in this build\n", shader);
        return false;
    }

    std::vector<VkDescriptorSetLayoutBinding> layoutBindings;
    for (const VkDescriptorType type : bindings)
    {
        VkDescriptorSetLayoutBinding binding{};
        binding.binding = static_cast<u32>(layoutBindings.size());
        binding.descriptorType = type;
        binding.descriptorCount = 1;
        binding.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
        layoutBindings.push_back(binding);
    }
    Kernel& kernel = kernels_[id];
    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = static_cast<u32>(layoutBindings.size());
    layoutInfo.pBindings = layoutBindings.data();
    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 1;
    VkShaderModuleCreateInfo moduleInfo{};
    moduleInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    moduleInfo.codeSize = blob->count * sizeof(u32);
    moduleInfo.pCode = blob->words;

    VkShaderModule module = VK_NULL_HANDLE;
    bool ok = Check(fn_.vkCreateDescriptorSetLayout(device_, &layoutInfo, nullptr, &kernel.layout), "vkCreateDescriptorSetLayout");
    if (ok)
    {
        pipelineLayoutInfo.pSetLayouts = &kernel.layout;
        ok = Check(fn_.vkCreatePipelineLayout(device_, &pipelineLayoutInfo, nullptr, &kernel.pipelineLayout), "vkCreatePipelineLayout") &&
             Check(fn_.vkCreateShaderModule(device_, &moduleInfo, nullptr, &module), "vkCreateShaderModule");
    }
    if (ok)
    {
        VkComputePipelineCreateInfo pipeline{};
        pipeline.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
        pipeline.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        pipeline.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
        pipeline.stage.module = module;
        pipeline.stage.pName = "main";
        pipeline.layout = kernel.pipelineLayout;
        ok = Check(fn_.vkCreateComputePipelines(device_, pipelineCache_, 1, &pipeline, nullptr, &kernel.pipeline), shader);
    }
    if (module != VK_NULL_HANDLE)
    {
        fn_.vkDestroyShaderModule(device_, module, nullptr);
    }
    return ok;
}

bool VulkanDevice::MakeKernels()
{
    constexpr VkDescriptorType Storage = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    constexpr VkDescriptorType Uniform = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    constexpr VkDescriptorType Sampled = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    constexpr VkDescriptorType StorageImage = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    return MakeKernel(KernelMemoryFromTarget32, "memory_from_target_0", {Storage, Uniform, Storage, Sampled}) &&
           MakeKernel(KernelMemoryFromTarget16, "memory_from_target_1", {Storage, Uniform, Storage, Sampled}) &&
           MakeKernel(KernelMemoryFromTargetDepth, "memory_from_target_2", {Storage, Uniform, Storage, Sampled}) &&
           MakeKernel(KernelTargetFromMemory32, "target_from_memory_0", {Storage, Uniform, Storage, StorageImage}) &&
           MakeKernel(KernelTargetFromMemory16, "target_from_memory_1", {Storage, Uniform, Storage, StorageImage}) &&
           MakeKernel(KernelTargetFromMemoryDepth, "target_from_memory_2", {Storage, Uniform, Storage, StorageImage}) &&
           MakeKernel(KernelMergeWrites, "merge_writes", {Storage, Uniform, Storage, Storage}) &&
           MakeKernel(KernelDecodeLevel, "decode_level", {Storage, Uniform, Storage, Storage, StorageImage}) &&
           MakeKernel(KernelUpscale, "upscale", {Uniform, Sampled, StorageImage}) &&
           MakeKernel(KernelMipDown, "mip_down", {Sampled, StorageImage}) &&
           MakeKernel(KernelMergeCircuits, "merge_circuits", {Sampled, Sampled, StorageImage, Uniform});
}

bool VulkanDevice::Init()
{
    if (device_ != VK_NULL_HANDLE)
    {
        return true;
    }
    if (gpu_ == nullptr)
    {
        // The renderer's device uses the program's one (the window's presenter made it if there is a window); a test's own is its own
        gpu_ = renderer_ ? VulkanGpu::Shared(nullptr, &skipReason_) : VulkanGpu::Make(false, nullptr, &skipReason_);
    }
    else if (renderer_ && !gpu_->drawReady)
    {
        skipReason_ = gpu_->blendReason;
    }
    if (gpu_ != nullptr && skipReason_.empty())
    {
        // (the instance's and the device's, made by the gpu: this device keeps its handles and limits)
        fn_ = gpu_->fn;
        physical_ = gpu_->physical;
        memory_ = gpu_->memory;
        device_ = gpu_->device;
        queueFamily_ = gpu_->queueFamily;
        queue_ = gpu_->queue;
        deviceName_ = gpu_->deviceName;
        maxImageSize_ = gpu_->maxImageSize;
        fragmentStores_ = gpu_->fragmentStores;
        drawReady_ = gpu_->drawReady;
        pixelInterlock_ = gpu_->pixelInterlock;
        rasterizationOrder_ = gpu_->rasterizationOrder;
        dualSource_ = gpu_->dualSource;
        blendPath_ = gpu_->blendPath;
        timestampBits_ = gpu_->timestampBits;
        timestampPeriod_ = gpu_->timestampPeriod;
        stagingAlignment_ = gpu_->stagingAlignment;
        maxStorageRange_ = gpu_->maxStorageRange;
        pipelineCache_ = gpu_->pipelineCache;
    }
    if (device_ == VK_NULL_HANDLE || !MakeCommands() || !MakeKernels() || !MakeDraw())
    {
        const std::string why = skipReason_;
        Destroy();
        skipReason_ = why;
        std::fprintf(stderr, "graphics: Vulkan: not available%s%s\n", why.empty() ? "" : ": ", why.c_str());
        return false;
    }
    return true;
}

// The counts (VulkanCounts) on the log, the form docs/vulkan.md's measurements are read from
void VulkanDevice::LogCounts() const
{
    const VulkanCounts c = Counts();
    std::fprintf(stderr,
                 "graphics: Vulkan: counts: frames %llu, draws %llu (%llu with a specialised pipeline, %llu with the general one while "
                 "the specialised one was made), command buffers sent %llu, barrier commands %llu holding %llu barriers, pipelines made "
                 "%llu (%llu specialised, %llu ms in all), descriptor sets made %llu and reused %llu, bytes staged %llu (%llu bytes of "
                 "constants not written again)\n",
                 static_cast<unsigned long long>(c.frames), static_cast<unsigned long long>(c.draws),
                 static_cast<unsigned long long>(c.drawsSpecialised), static_cast<unsigned long long>(c.drawsWaitingForPipeline),
                 static_cast<unsigned long long>(c.submits), static_cast<unsigned long long>(c.barrierCommands),
                 static_cast<unsigned long long>(c.barriers), static_cast<unsigned long long>(c.pipelinesBuilt),
                 static_cast<unsigned long long>(c.pipelinesSpecialised), static_cast<unsigned long long>(c.pipelineMicroseconds / 1000),
                 static_cast<unsigned long long>(c.descriptorSets), static_cast<unsigned long long>(c.descriptorSetsReused),
                 static_cast<unsigned long long>(c.bytesStaged), static_cast<unsigned long long>(c.bytesNotStaged));
}

void VulkanDevice::Destroy()
{
    if (device_ != VK_NULL_HANDLE)
    {
        // Everything given to the GPU done, then everything let go of destroyed and everything left held
        fn_.vkDeviceWaitIdle(device_);
        recording_ = -1;
        for (Slot& slot : slots_)
        {
            slot.inFlight = false;
        }
        completed_ = serial_;
        Collect();
        if (draws_ != 0)
        {
            LogCounts();
        }
        // (what waited for the commands that were being recorded when the device went)
        for (Retired& retired : retired_)
        {
            retired.release();
        }
        retired_.clear();
        copies_.clear();
        DestroyDraw();
        while (!images_.empty())
        {
            FreeImage(images_.begin()->first);
        }
        FreeMemoryObjects();
        FreeBuffer(readback_, false, true);
        for (Slot& slot : slots_)
        {
            FreeBuffer(slot.staging, false, true);
            for (const VkDescriptorPool pool : slot.pools)
            {
                fn_.vkDestroyDescriptorPool(device_, pool, nullptr);
            }
            if (slot.fence != VK_NULL_HANDLE)
            {
                fn_.vkDestroyFence(device_, slot.fence, nullptr);
            }
            if (slot.timestamps != VK_NULL_HANDLE)
            {
                fn_.vkDestroyQueryPool(device_, slot.timestamps, nullptr);
            }
        }
        for (Kernel& kernel : kernels_)
        {
            if (kernel.pipeline != VK_NULL_HANDLE)
            {
                fn_.vkDestroyPipeline(device_, kernel.pipeline, nullptr);
            }
            if (kernel.pipelineLayout != VK_NULL_HANDLE)
            {
                fn_.vkDestroyPipelineLayout(device_, kernel.pipelineLayout, nullptr);
            }
            if (kernel.layout != VK_NULL_HANDLE)
            {
                fn_.vkDestroyDescriptorSetLayout(device_, kernel.layout, nullptr);
            }
            kernel = Kernel{};
        }
        if (pool_ != VK_NULL_HANDLE)
        {
            fn_.vkDestroyCommandPool(device_, pool_, nullptr);
        }
        if (timeline_ != VK_NULL_HANDLE)
        {
            fn_.vkDestroySemaphore(device_, timeline_, nullptr);
            timeline_ = VK_NULL_HANDLE;
        }
        // The memory blocks go with the device that made them (the gpu's device goes with the last that holds it)
        allocator_.reset();
    }
    barriers_ = nullptr;
    allocator_.reset();
    device_ = VK_NULL_HANDLE;
    pool_ = VK_NULL_HANDLE;
    physical_ = VK_NULL_HANDLE;
    gpu_.reset();
}

// ---- The ring of command buffers

u32 VulkanDevice::InFlight() const
{
    u32 count = 0;
    for (const Slot& slot : slots_)
    {
        count += slot.inFlight ? 1 : 0;
    }
    return count;
}

// What a destroy must wait for: the commands being recorded (they will be submission serial_ + 1) or, with none open, everything
// submitted so far
u64 VulkanDevice::RetireSerial() const { return recording_ >= 0 ? serial_ + 1 : serial_; }

void VulkanDevice::Retire(std::function<void()> release)
{
    if (RetireSerial() <= completed_)
    {
        release();
        return;
    }
    retired_.push_back({RetireSerial(), std::move(release)});
}

// Look at the fences without waiting: a slot whose fence has signalled is free again, and the submissions every earlier one of
// which has finished let go of what was waiting for them
void VulkanDevice::Collect()
{
    u64 done = serial_;
    for (Slot& slot : slots_)
    {
        if (slot.inFlight && fn_.vkGetFenceStatus(device_, slot.fence) == VK_SUCCESS)
        {
            ReadTimestamps(slot);
            Check(fn_.vkResetFences(device_, 1, &slot.fence), "vkResetFences");
            slot.inFlight = false;
        }
        if (slot.inFlight)
        {
            done = std::min(done, slot.serial - 1);
        }
    }
    completed_ = std::max(completed_, done);

    size_t kept = 0;
    for (size_t i = 0; i < retired_.size(); i++)
    {
        if (retired_[i].serial <= completed_)
        {
            retired_[i].release();
        }
        else
        {
            retired_[kept++] = std::move(retired_[i]);
        }
    }
    retired_.resize(kept);
}

// The two timestamps a slot's buffer wrote, as busy time (its fence has passed)
void VulkanDevice::ReadTimestamps(Slot& slot)
{
    if (!slot.timed)
    {
        return;
    }
    slot.timed = false;
    u64 ticks[2] = {};
    if (fn_.vkGetQueryPoolResults(device_, slot.timestamps, 0, 2, sizeof(ticks), ticks, sizeof(u64), VK_QUERY_RESULT_64_BIT) == VK_SUCCESS)
    {
        // (only the valid bits count: a counter narrower than 64 bits wraps)
        const u64 mask = timestampBits_ >= 64 ? ~0ull : ((1ull << timestampBits_) - 1);
        const u64 busy = ((ticks[1] - ticks[0]) & mask);
        busyNanoseconds_ += static_cast<u64>(static_cast<double>(busy) * static_cast<double>(timestampPeriod_));
    }
}

double VulkanDevice::GpuSeconds() const
{
    if (timestampBits_ == 0 || timestampPeriod_ <= 0.0f)
    {
        return -1.0;
    }
    return static_cast<double>(busyNanoseconds_.load()) * 1e-9;
}

bool VulkanDevice::WaitSlot(Slot& slot)
{
    const bool ok = Check(fn_.vkWaitForFences(device_, 1, &slot.fence, VK_TRUE, UINT64_MAX), "vkWaitForFences") &&
                    Check(fn_.vkResetFences(device_, 1, &slot.fence), "vkResetFences");
    if (ok)
    {
        ReadTimestamps(slot);
    }
    slot.inFlight = false;
    Collect();
    return ok;
}

// The open command buffer, opening the next of the ring when there is none (waiting for its fence first if the GPU still has it)
VkCommandBuffer VulkanDevice::Commands()
{
    if (recording_ >= 0)
    {
        return slots_[recording_].commands;
    }

    if (Lost())
    {
        return VK_NULL_HANDLE;
    }
    Collect();
    Slot& slot = slots_[next_];
    if (slot.inFlight && !WaitSlot(slot))
    {
        return VK_NULL_HANDLE;
    }
    // Its descriptor sets and staging are free again
    for (const VkDescriptorPool pool : slot.pools)
    {
        fn_.vkResetDescriptorPool(device_, pool, 0);
    }
    slot.pool = 0;
    slot.setsInPool = 0;
    slot.drawSets.clear();
    slot.lastUniformBuffer = VK_NULL_HANDLE;
    slot.lastUniform.clear();
    slot.stagingUsed = 0;
    slot.operations = 0;

    VkCommandBufferBeginInfo begin{};
    begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (!Check(fn_.vkResetCommandBuffer(slot.commands, 0), "vkResetCommandBuffer") ||
        !Check(fn_.vkBeginCommandBuffer(slot.commands, &begin), "vkBeginCommandBuffer"))
    {
        return VK_NULL_HANDLE;
    }
    if (slot.timestamps != VK_NULL_HANDLE)
    {
        // The buffer's busy time: a timestamp as it starts and one as it ends (GpuSeconds)
        fn_.vkCmdResetQueryPool(slot.commands, slot.timestamps, 0, 2);
        fn_.vkCmdWriteTimestamp2(slot.commands, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, slot.timestamps, 0);
    }
    recording_ = static_cast<int>(next_);
    next_ = (next_ + 1) % RingSize;
    return slot.commands;
}

// Send the open command buffer to the GPU (no wait)
bool VulkanDevice::Submit()
{
    if (recording_ < 0)
    {
        return true;
    }

    Slot& slot = slots_[recording_];
    recording_ = -1;
    if (slot.timestamps != VK_NULL_HANDLE)
    {
        fn_.vkCmdWriteTimestamp2(slot.commands, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, slot.timestamps, 1);
        slot.timed = true;
    }
    if (!Check(fn_.vkEndCommandBuffer(slot.commands), "vkEndCommandBuffer"))
    {
        return false;
    }
    // Signals the timeline with this submission's number, and waits first for what a copy into a slot the window drew is to
    // follow (the presenter's drawing)
    VkCommandBufferSubmitInfo commands{};
    commands.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
    commands.commandBuffer = slot.commands;
    VkSemaphoreSubmitInfo signal{};
    signal.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
    signal.semaphore = timeline_;
    signal.value = serial_ + 1;
    signal.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    if (loseAfter_ != 0 && serial_ >= loseAfter_)
    {
        // The test of the loss (PS2_VULKAN_LOSE_AFTER): this and every later command buffer is not sent, as if the card had gone
        gpu_->MarkLost("PS2_VULKAN_LOSE_AFTER");
        return false;
    }
    VkSubmitInfo2 submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
    submit.waitSemaphoreInfoCount = static_cast<u32>(waits_.size());
    submit.pWaitSemaphoreInfos = waits_.data();
    submit.commandBufferInfoCount = 1;
    submit.pCommandBufferInfos = &commands;
    submit.signalSemaphoreInfoCount = 1;
    submit.pSignalSemaphoreInfos = &signal;
    {
        std::lock_guard<std::mutex> lock(gpu_->queueLock);
        if (!Check(fn_.vkQueueSubmit2(queue_, 1, &submit, slot.fence), "vkQueueSubmit2"))
        {
            return false;
        }
    }
    waits_.clear();
    slot.inFlight = true;
    slot.serial = ++serial_;
    return true;
}

// The open command buffer sent if it is full (called when a public method's work is done, never in the middle of one: the
// staging it uses belongs to its slot)
void VulkanDevice::SubmitIfFull()
{
    if (recording_ >= 0 && (slots_[recording_].operations >= MaxOperations || slots_[recording_].stagingUsed >= MaxStagedBytes))
    {
        Submit();
    }
}

// Everything given to the GPU done
bool VulkanDevice::WaitIdle()
{
    bool ok = Submit();
    for (Slot& slot : slots_)
    {
        if (slot.inFlight)
        {
            ok = WaitSlot(slot) && ok;
        }
    }
    Collect();
    return ok;
}

void VulkanDevice::Finish()
{
    if (device_ != VK_NULL_HANDLE)
    {
        WaitIdle();
    }
}

// ---- Memory and objects

bool VulkanDevice::MakeBuffer(VkDeviceSize size, VkBufferUsageFlags usage, Vk::MemoryUse use, bool tracked, Buffer& buffer)
{
    buffer = Buffer{};
    VkBufferCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    info.size = size;
    info.usage = usage;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if (!Check(fn_.vkCreateBuffer(device_, &info, nullptr, &buffer.buffer), "vkCreateBuffer"))
    {
        return false;
    }
    VkMemoryRequirements need{};
    fn_.vkGetBufferMemoryRequirements(device_, buffer.buffer, &need);
    if (!allocator_->Allocate(need, use, false, &buffer.memory) ||
        !Check(fn_.vkBindBufferMemory(device_, buffer.buffer, buffer.memory.memory, buffer.memory.offset), "vkBindBufferMemory"))
    {
        if (buffer.memory.memory != VK_NULL_HANDLE)
        {
            allocator_->Free(buffer.memory);
        }
        fn_.vkDestroyBuffer(device_, buffer.buffer, nullptr);
        buffer = Buffer{};
        return false;
    }
    buffer.size = size;
    buffer.mapped = static_cast<u8*>(buffer.memory.mapped);
    if (tracked)
    {
        barriers_->AddBuffer(buffer.buffer);
    }
    return true;
}

// Let go of a buffer: destroyed now (nothing can be using it) or once the GPU is done with the commands recorded so far
void VulkanDevice::FreeBuffer(Buffer& buffer, bool tracked, bool now)
{
    if (buffer.buffer == VK_NULL_HANDLE)
    {
        return;
    }
    if (tracked)
    {
        barriers_->ForgetBuffer(buffer.buffer);
    }
    const Buffer gone = buffer;
    buffer = Buffer{};
    auto release = [this, gone] {
        fn_.vkDestroyBuffer(device_, gone.buffer, nullptr);
        allocator_->Free(gone.memory);
    };
    if (now)
    {
        release();
    }
    else
    {
        Retire(release);
    }
}

bool VulkanDevice::MakeImageObject(u32 width, u32 height, u32 levels, VkFormat format, VkImageUsageFlags usage, bool storageViews,
                                   bool depth, TextureId* id)
{
    *id = 0;
    VkImageCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    info.imageType = VK_IMAGE_TYPE_2D;
    info.format = format;
    info.extent = {width, height, 1};
    info.mipLevels = levels;
    info.arrayLayers = 1;
    info.samples = VK_SAMPLE_COUNT_1_BIT;
    info.tiling = VK_IMAGE_TILING_OPTIMAL;
    info.usage = usage;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    Image image;
    image.format = format;
    image.width = width;
    image.height = height;
    image.levels = levels;
    image.depth = depth;
    auto undo = [&] {
        for (const VkImageView view : image.levelViews)
        {
            fn_.vkDestroyImageView(device_, view, nullptr);
        }
        if (image.view != VK_NULL_HANDLE)
        {
            fn_.vkDestroyImageView(device_, image.view, nullptr);
        }
        if (image.memory.memory != VK_NULL_HANDLE)
        {
            allocator_->Free(image.memory);
        }
        if (image.image != VK_NULL_HANDLE)
        {
            fn_.vkDestroyImage(device_, image.image, nullptr);
        }
        return false;
    };
    if (!Check(fn_.vkCreateImage(device_, &info, nullptr, &image.image), "vkCreateImage"))
    {
        return false;
    }
    VkMemoryRequirements need{};
    fn_.vkGetImageMemoryRequirements(device_, image.image, &need);
    if (!allocator_->Allocate(need, Vk::MemoryUse::Device, true, &image.memory) ||
        !Check(fn_.vkBindImageMemory(device_, image.image, image.memory.memory, image.memory.offset), "vkBindImageMemory"))
    {
        return undo();
    }

    VkImageViewCreateInfo view{};
    view.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    view.image = image.image;
    view.viewType = VK_IMAGE_VIEW_TYPE_2D;
    view.format = format;
    view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, levels, 0, 1};
    if (!Check(fn_.vkCreateImageView(device_, &view, nullptr, &image.view), "vkCreateImageView"))
    {
        return undo();
    }
    for (u32 level = 0; storageViews && level < levels; level++)
    {
        view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, level, 1, 0, 1};
        VkImageView levelView = VK_NULL_HANDLE;
        if (!Check(fn_.vkCreateImageView(device_, &view, nullptr, &levelView), "vkCreateImageView"))
        {
            return undo();
        }
        image.levelViews.push_back(levelView);
    }

    barriers_->Add(image.image, VK_IMAGE_ASPECT_COLOR_BIT);
    *id = nextImage_++;
    images_[*id] = std::move(image);
    return true;
}

VulkanDevice::Image* VulkanDevice::ImageOf(TextureId id)
{
    auto found = images_.find(id);
    return found == images_.end() ? nullptr : &found->second;
}

const VulkanDevice::Image* VulkanDevice::ImageOf(TextureId id) const
{
    auto found = images_.find(id);
    return found == images_.end() ? nullptr : &found->second;
}

u32 VulkanDevice::TextureLevels(TextureId texture) const
{
    const Image* image = ImageOf(texture);
    return image != nullptr ? image->levels : 0;
}

// Let go of an image: gone from the device's list and the tracker now, destroyed once the GPU is done with the commands that may
// use it
void VulkanDevice::FreeImage(TextureId id)
{
    auto found = images_.find(id);
    if (found == images_.end())
    {
        return;
    }
    const Image gone = std::move(found->second);
    images_.erase(found);
    barriers_->Forget(gone.image);
    Retire([this, gone] {
        for (const VkImageView view : gone.levelViews)
        {
            fn_.vkDestroyImageView(device_, view, nullptr);
        }
        fn_.vkDestroyImageView(device_, gone.view, nullptr);
        fn_.vkDestroyImage(device_, gone.image, nullptr);
        allocator_->Free(gone.memory);
    });
}

bool VulkanDevice::UseImage(const Image& image, VkImageLayout layout, VkPipelineStageFlags2 stages, VkAccessFlags2 access)
{
    if (Commands() == VK_NULL_HANDLE)
    {
        return false;
    }
    slots_[recording_].operations++;
    return barriers_->Use(slots_[recording_].commands, image.image, {layout, stages, access});
}

bool VulkanDevice::UseBuffer(const Buffer& buffer, VkPipelineStageFlags2 stages, VkAccessFlags2 access)
{
    if (Commands() == VK_NULL_HANDLE)
    {
        return false;
    }
    slots_[recording_].operations++;
    return barriers_->UseBuffer(slots_[recording_].commands, buffer.buffer, stages, access);
}

// Room for bytes in the open slot's staging buffer (a bigger one is made when it is full: the old one is let go of once the
// commands that use it are done)
bool VulkanDevice::StageSpace(size_t bytes, u8** where, Staged* staged, VkDeviceSize alignment)
{
    if (Commands() == VK_NULL_HANDLE)
    {
        return false;
    }
    Slot& slot = slots_[recording_];
    const VkDeviceSize align = alignment != 0 ? alignment : stagingAlignment_;
    VkDeviceSize start = (slot.stagingUsed + align - 1) / align * align;
    if (slot.staging.buffer == VK_NULL_HANDLE || start + bytes > slot.staging.size)
    {
        VkDeviceSize size = std::max<VkDeviceSize>(FirstStagingSize, slot.staging.size * 2);
        while (size < bytes)
        {
            size *= 2;
        }
        Buffer fresh;
        if (!MakeBuffer(size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                        Vk::MemoryUse::Upload, false, fresh))
        {
            return false;
        }
        FreeBuffer(slot.staging, false, false);
        slot.staging = fresh;
        start = 0;
    }
    slot.stagingUsed = start + bytes;
    counts_.bytesStaged += bytes;
    *where = slot.staging.mapped + start;
    staged->buffer = slot.staging.buffer;
    staged->offset = start;
    staged->bufferSize = slot.staging.size;
    return true;
}

bool VulkanDevice::Stage(const void* data, size_t bytes, Staged* staged, VkDeviceSize alignment)
{
    u8* where = nullptr;
    if (!StageSpace(bytes, &where, staged, alignment))
    {
        return false;
    }
    std::memcpy(where, data, bytes);
    return true;
}

// The readback buffer at least this big (made when nothing is using it: the GPU is waited for)
bool VulkanDevice::EnsureReadback(VkDeviceSize bytes)
{
    if (readback_.size >= bytes)
    {
        return true;
    }
    if (!WaitIdle())
    {
        return false;
    }
    FreeBuffer(readback_, false, true);
    VkDeviceSize size = 1 << 20;
    while (size < bytes)
    {
        size *= 2;
    }
    return MakeBuffer(size, VK_BUFFER_USAGE_TRANSFER_DST_BIT, Vk::MemoryUse::Readback, false, readback_);
}

VulkanDevice::Bind VulkanDevice::BufferBind(VkDescriptorType type, VkBuffer buffer, VkDeviceSize offset, VkDeviceSize range)
{
    Bind bind;
    bind.type = type;
    bind.buffer = buffer;
    bind.offset = offset;
    bind.range = range;
    return bind;
}

VulkanDevice::Bind VulkanDevice::ImageBind(VkDescriptorType type, VkImageView view, VkImageLayout layout)
{
    Bind bind;
    bind.type = type;
    bind.view = view;
    bind.layout = layout;
    return bind;
}

bool VulkanDevice::StageUniform(const void* data, size_t bytes, Bind* bind)
{
    Staged staged;
    if (!Stage(data, bytes, &staged))
    {
        return false;
    }
    *bind = BufferBind(VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, staged.buffer, staged.offset, bytes);
    return true;
}

// A descriptor set of a layout from the open slot's pools. A pool holds poolSets_ sets; when it is full the next of the slot's pools
// is used (made when the slot has no more), so a command buffer with any number of draws and dispatches finds its sets. The slot's
// pools are reset together when its command buffer is opened again
bool VulkanDevice::AllocateSet(VkDescriptorSetLayout layout, VkDescriptorSet* set)
{
    Slot& slot = slots_[recording_];
    if (slot.pools.empty() || slot.setsInPool >= poolSets_)
    {
        if (!slot.pools.empty())
        {
            slot.pool++;
        }
        if (slot.pool >= slot.pools.size())
        {
            // Room for every set to be the biggest: a draw's (a uniform, a storage buffer, two sampled images, a sampler and two
            // storage images) or a kernel's (up to four storage buffers)
            const VkDescriptorPoolSize sizes[] = {{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, poolSets_ * 4},
                                                  {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, poolSets_},
                                                  {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, poolSets_},
                                                  {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, poolSets_ * 3},
                                                  {VK_DESCRIPTOR_TYPE_SAMPLER, poolSets_},
                                                  {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, poolSets_ * 2},
                                                  {VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, poolSets_ * 2}};
            VkDescriptorPoolCreateInfo info{};
            info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
            info.maxSets = poolSets_;
            info.poolSizeCount = 7;
            info.pPoolSizes = sizes;
            VkDescriptorPool pool = VK_NULL_HANDLE;
            if (!Check(fn_.vkCreateDescriptorPool(device_, &info, nullptr, &pool), "vkCreateDescriptorPool"))
            {
                return false;
            }
            slot.pools.push_back(pool);
        }
        slot.setsInPool = 0;
    }

    VkDescriptorSetAllocateInfo allocate{};
    allocate.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocate.descriptorPool = slot.pools[slot.pool];
    allocate.descriptorSetCount = 1;
    allocate.pSetLayouts = &layout;
    if (!Check(fn_.vkAllocateDescriptorSets(device_, &allocate, set), "vkAllocateDescriptorSets"))
    {
        return false;
    }
    slot.setsInPool++;
    counts_.descriptorSets++;
    return true;
}

u32 VulkanDevice::DescriptorPools() const
{
    u32 count = 0;
    for (const Slot& slot : slots_)
    {
        count += static_cast<u32>(slot.pools.size());
    }
    return count;
}

// One dispatch of a kernel: a descriptor set made for the binds (in the kernel's binding order) from the open slot's pools, bound,
// and the groups run
bool VulkanDevice::Dispatch(KernelId id, const Bind* binds, u32 count, u32 groupsX, u32 groupsY)
{
    if (Commands() == VK_NULL_HANDLE)
    {
        return false;
    }
    Slot& slot = slots_[recording_];
    const Kernel& kernel = kernels_[id];
    VkDescriptorSet set = VK_NULL_HANDLE;
    if (!AllocateSet(kernel.layout, &set))
    {
        return false;
    }

    VkWriteDescriptorSet writes[8] = {};
    VkDescriptorBufferInfo buffers[8] = {};
    VkDescriptorImageInfo images[8] = {};
    for (u32 i = 0; i < count; i++)
    {
        buffers[i] = {binds[i].buffer, binds[i].offset, binds[i].range};
        images[i] = {VK_NULL_HANDLE, binds[i].view, binds[i].layout};
        writes[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[i].dstSet = set;
        writes[i].dstBinding = i;
        writes[i].descriptorCount = 1;
        writes[i].descriptorType = binds[i].type;
        writes[i].pBufferInfo = &buffers[i];
        writes[i].pImageInfo = &images[i];
    }
    fn_.vkUpdateDescriptorSets(device_, count, writes, 0, nullptr);

    fn_.vkCmdBindPipeline(slot.commands, VK_PIPELINE_BIND_POINT_COMPUTE, kernel.pipeline);
    fn_.vkCmdBindDescriptorSets(slot.commands, VK_PIPELINE_BIND_POINT_COMPUTE, kernel.pipelineLayout, 0, 1, &set, 0, nullptr);
    fn_.vkCmdDispatch(slot.commands, groupsX, groupsY, 1);
    return true;
}

// A call given what it can't use (a draw with no target, a picture of a target the device doesn't have): logged, counted, and
// nothing done
void VulkanDevice::Refused(const char* what)
{
    refused_++;
    if (!Lost())
    {
        std::fprintf(stderr, "graphics: Vulkan: %s: refused\n", what);
    }
}

// ---- Targets

bool VulkanDevice::MakeTarget(Target& t)
{
    t.texture = 0;
    const u32 width = t.width * t.scale;
    const u32 height = t.height * t.scale;
    if (width == 0 || height == 0 || width > maxImageSize_ || height > maxImageSize_)
    {
        return false;
    }
    // Colour as RGBA8 (16 bit frames as their 5 bits shifted up, the alpha bit as 0x80), depth as the GS's own value in R32 uint:
    // both as the Metal device keeps them, so the conversions to and from GS memory are the same arithmetic
    return MakeImageObject(width, height, 1, t.depth ? DepthFormat : TargetFormat, TargetUsage, true, t.depth, &t.texture);
}

void VulkanDevice::FreeTarget(Target& t)
{
    FreeImage(t.texture);
    t.texture = 0;
}

// A copy of a target as it is now, in a texture of its size and kind that the next copy of one that size writes over
TextureId VulkanDevice::CopyTarget(Target& t)
{
    OperationScope scope(*this);
    Image* source = ImageOf(t.texture);
    if (source == nullptr)
    {
        std::fprintf(stderr, "graphics: Vulkan: a copy of a target the device doesn't have\n");
        return 0;
    }

    const auto key = std::make_tuple(source->width, source->height, source->depth);
    TextureId& copy = copies_[key];
    if (copy == 0 && !MakeImageObject(source->width, source->height, 1, source->format,
                                      VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                                      false, source->depth, &copy))
    {
        copies_.erase(key);
        return 0;
    }
    const Image* target = ImageOf(copy);
    if (!UseImage(*source, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT) ||
        !UseImage(*target, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT))
    {
        return 0;
    }
    VkImageCopy region{};
    region.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    region.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    region.extent = {source->width, source->height, 1};
    fn_.vkCmdCopyImage(slots_[recording_].commands, source->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, target->image,
                       VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
    stats_.copies++;
    return copy;
}

void VulkanDevice::DropCopies()
{
    for (const auto& copy : copies_)
    {
        FreeImage(copy.second);
    }
    copies_.clear();
}

// V1's own: a colour target cleared (recorded, not waited for)
bool VulkanDevice::ClearColour(Target& t, const f32 rgba[4])
{
    OperationScope scope(*this);
    Image* image = ImageOf(t.texture);
    if (image == nullptr || image->depth)
    {
        std::fprintf(stderr, "graphics: Vulkan: a clear of a colour target the device doesn't have\n");
        return false;
    }
    // vkCmdClearColorImage writes in the clear stage as a transfer write (synchronization2's stage for the clear commands)
    if (!UseImage(*image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_CLEAR_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT))
    {
        return false;
    }
    VkClearColorValue colour;
    std::memcpy(colour.float32, rgba, sizeof(colour.float32));
    const VkImageSubresourceRange range{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    fn_.vkCmdClearColorImage(slots_[recording_].commands, image->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &colour, 1, &range);
    return true;
}

// A rectangle of an image read back (4 bytes a pixel), the GPU waited for
bool VulkanDevice::ReadRegion(Image& image, u32 level, u32 x, u32 y, u32 width, u32 height, u32* pixels)
{
    const u32 levelWidth = std::max(image.width >> level, 1u);
    const u32 levelHeight = std::max(image.height >> level, 1u);
    if (level >= image.levels || width == 0 || height == 0 || x + width > levelWidth || y + height > levelHeight)
    {
        std::fprintf(stderr, "graphics: Vulkan: a read of %ux%u at %u,%u is outside level %u (%ux%u)\n", width, height, x, y, level,
                     levelWidth, levelHeight);
        return false;
    }

    const VkDeviceSize bytes = static_cast<VkDeviceSize>(width) * height * 4;
    if (!EnsureReadback(bytes) ||
        !UseImage(image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT))
    {
        return false;
    }
    VkBufferImageCopy copy{};
    copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, level, 0, 1};
    copy.imageOffset = {static_cast<s32>(x), static_cast<s32>(y), 0};
    copy.imageExtent = {width, height, 1};
    fn_.vkCmdCopyImageToBuffer(slots_[recording_].commands, image.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback_.buffer, 1, &copy);
    barriers_->BufferToHost(slots_[recording_].commands, readback_.buffer);
    if (!WaitIdle())
    {
        return false;
    }
    std::memcpy(pixels, readback_.mapped, static_cast<size_t>(bytes));
    return true;
}

bool VulkanDevice::ReadTargetPixel(Target& t, u32 x, u32 y, u32* value)
{
    Image* image = ImageOf(t.texture);
    if (image == nullptr)
    {
        std::fprintf(stderr, "graphics: Vulkan: a read of a target the device doesn't have\n");
        return false;
    }
    // (colour with R in the lowest byte, as OpenGL's and Metal's reads are; depth as the GS's value)
    return ReadRegion(*image, 0, x * t.scale, y * t.scale, 1, 1, value);
}

void VulkanDevice::ReadTargetScaled(Target& t, std::vector<u32>& pixels)
{
    pixels.clear();
    Image* image = ImageOf(t.texture);
    if (image == nullptr)
    {
        std::fprintf(stderr, "graphics: Vulkan: a read of a target the device doesn't have\n");
        return;
    }
    pixels.resize(static_cast<size_t>(image->width) * image->height);
    if (!ReadRegion(*image, 0, 0, 0, image->width, image->height, pixels.data()))
    {
        pixels.clear();
    }
}

// V2's own: a level of a texture (or of a copy of a target) read back as RGBA bytes (a depth copy's words), the GPU waited for
bool VulkanDevice::ReadTexture(TextureId texture, u32 level, std::vector<u32>& pixels)
{
    pixels.clear();
    Image* image = ImageOf(texture);
    if (image == nullptr)
    {
        std::fprintf(stderr, "graphics: Vulkan: a read of a texture the device doesn't have\n");
        return false;
    }
    const u32 width = std::max(image->width >> level, 1u);
    const u32 height = std::max(image->height >> level, 1u);
    pixels.resize(static_cast<size_t>(width) * height);
    if (!ReadRegion(*image, level, 0, 0, width, height, pixels.data()))
    {
        pixels.clear();
        return false;
    }
    return true;
}

// ---- Calls that are refused

// ---- The factory and the probe

std::unique_ptr<GpuDevice> MakeVulkanDevice(HardwareStats& stats, const Gs::Gs&) { return std::make_unique<VulkanDevice>(stats, true); }

bool VulkanBuilt() { return true; }
void VulkanSetSettingsFolder(const std::string& folder) { VulkanGpu::SetSettingsFolder(folder); }
bool VulkanLostLastTime(const std::string& folder, std::string* what) { return VulkanGpu::LostLastTime(folder, what); }
void VulkanForgetLost(const std::string& folder) { VulkanGpu::ForgetLost(folder); }

bool VulkanProbe(std::string* summary)
{
    HardwareStats stats{};
    VulkanDevice device(stats, true);
    const bool ok = device.Init();
    if (summary != nullptr)
    {
        *summary = ok ? device.DeviceName() + ", blending by " + VulkanDevice::BlendPathName(device.Blending())
                      : device.SkipReason().empty() ? "it didn't start (see the lines above)" : device.SkipReason();
    }
    return ok;
}
}
