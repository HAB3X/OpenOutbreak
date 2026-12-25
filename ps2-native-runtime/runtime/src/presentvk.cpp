// The window drawn by Vulkan (presenter.h, docs/vulkan.md): the same instance and device the Vulkan renderer draws with
// (hw/hw/vulkangpu.h). The render thread copies the shown picture into one of three textures (VulkanDevice::CopyPicture) and
// says when the copy is done with a timeline semaphore; the window's drawing waits for that on the GPU, draws the copy at 4:3
// letterboxed (plain, FXAA, the CRT filter or SMAA, then its look) with the PC menus over it into the swapchain's next image, and
// signals a timeline semaphore of its own, so the render thread doesn't copy into a texture still being drawn. The programs are
// presentgl.cpp's in GLSL 450 (hw/hw/shaders/vulkan/present*.frag, smaa_*.frag). With Reduce Flashing the picture is drawn into
// one of two images of its place's size first, each frame's limited by the last one's, and that drawn into the window.
//
// A hidden window with no Vulkan surface (a headless run's, for --ui's pictures) is drawn into images only: Capture works, Present
// has nothing to show to. Not built: in-between frames (the picture is shown as it is, never faked).
#include "presenter.h"

#include "ui/menus.h"
#include "ui/overlayvk.h"

#include "../../hw/gs/gs.h"
#include "../../hw/hw/vulkanresources.h"

#include <SDL3/SDL_vulkan.h>

#include <algorithm>
#include <cstring>
#include <map>

namespace Ps2
{
namespace
{
using namespace NativeGraphics;
using namespace NativeGraphics::Vk;

constexpr u32 FramesInFlight = 2;
constexpr VkFormat PictureFormat = VK_FORMAT_R8G8B8A8_UNORM;

enum class Program : u32
{
    Plain,
    Fxaa,
    Crt,
    SmaaEdges,
    SmaaWeights,
    SmaaBlend,
    Count,
};

constexpr const char* ProgramShaders[] = {"present_frag", "present_fxaa_frag", "present_crt_frag",
                                          "smaa_edges_frag", "smaa_weights_frag", "smaa_blend_frag"};

// The constants of a picture program (present.glsl's Push)
struct PicturePush
{
    f32 look[4];
    f32 scaling[4];
    f32 texel[2];
    f32 viewSize[2];
    f32 pictureSize[2];
    f32 pad[2];
};
static_assert(sizeof(PicturePush) == 64);

// What a frame is drawn into: the swapchain's image or an image of the capture's
struct Target
{
    VkImage image = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    VkFormat format = VK_FORMAT_UNDEFINED;
    u32 width = 0;
    u32 height = 0;
};

// What is sampled: an image, its view, its size
struct Source
{
    VkImage image = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    u32 width = 0;
    u32 height = 0;
};

struct Frame
{
    VkCommandBuffer commands = VK_NULL_HANDLE;
    VkFence fence = VK_NULL_HANDLE;
    VkSemaphore acquired = VK_NULL_HANDLE;
    VkDescriptorPool pool = VK_NULL_HANDLE;
    bool inFlight = false;
    // Buffers this frame's commands read (the software GS's pixels), let go of when its fence has passed
    std::vector<BufferObject> staging;
};

class VulkanPresenter : public Presenter
{
public:
    ~VulkanPresenter() override;
    NativeGraphics::GpuApi RendererApi() const override { return NativeGraphics::GpuApi::Vulkan; }
    SDL_WindowFlags PrepareWindow() override;
    bool Open(SDL_Window* window, bool vsync) override;
    bool OpenRenderer() override { return gpu_ != nullptr; }
    void RenderThreadStart() override {}
    void SetVsync(bool on) override
    {
        if (vsync_ != on || adaptive_)
        {
            swapchainStale_ = true;
        }
        vsync_ = on;
        adaptive_ = false;
    }
    bool SetNativeAdaptiveVsync() override
    {
        if (!relaxedSupported_)
        {
            return false;
        }
        adaptive_ = true;
        swapchainStale_ = true;
        return true;
    }
    void UseShown(NativeGraphics::ShownTexture& shown) override;
    void UsePixels(const Gs::DisplayImage& image) override;
    void PictureSize(u32* width, u32* height) const override
    {
        *width = width_;
        *height = height_;
    }
    void* Present(const WindowFrame& frame, bool picture) override;
    void DropFence(void*) override {}
    bool Capture(const WindowFrame& frame, bool picture, std::vector<u32>& pixels) override;
    Ui::OverlayDevice* Overlay() override { return overlay_.get(); }

private:
    enum class Source_ { None, Slot, Cpu };

    bool MakeFrames();
    bool MakeLayouts();
    VkPipeline PipelineFor(Program program, VkFormat format);
    VkSampler SamplerFor(bool nearest) const { return nearest ? nearestSampler_ : linearSampler_; }
    void WaitFrames();
    Frame& NextFrame(u32* index);
    bool EnsureSwapchain(u32 width, u32 height);
    void DestroySwapchain();
    VkPresentModeKHR ChoosePresentMode();

    // The picture to sample made ready in these commands: a slot's copy, or the software GS's pixels uploaded
    bool PrepareSource(VkCommandBuffer commands, Frame& frame, Source* source);
    // The frame drawn into the target: the picture (through its filter), then the overlay
    bool Draw(VkCommandBuffer commands, Frame& frame, u32 frameIndex, const WindowFrame& wf, bool picture, const Target& target);
    // One pass in three steps: the images it reads made ready (before the render instance), the target begun (cleared to black),
    // a quad of a program drawn into a rectangle of it, the render instance ended
    bool Sampled(VkCommandBuffer commands, const Source& source);
    bool Begin(VkCommandBuffer commands, const Target& target);
    void End(VkCommandBuffer commands);
    bool Quad(VkCommandBuffer commands, Frame& frame, Program program, VkFormat format, const Source& picture, const Source& history,
              bool nearest, const PicturePush& push, const VkViewport& viewport, const VkRect2D& scissor);
    // A whole pass of a program into an image of its own
    bool Pass(VkCommandBuffer commands, Frame& frame, Program program, const ImageObject& into, const Source& picture, const Source& history,
              bool nearest, const PicturePush& push);
    // SMAA's three passes over the picture: the blended picture (false: couldn't, the picture is drawn as it is)
    bool RunSmaa(VkCommandBuffer commands, Frame& frame, const Source& source, Source* blended);
    // (made: they are new, blank)
    bool PrepareImages(ImageObject* images, u32 count, u32 width, u32 height, bool* made = nullptr);
    void WaitFrame(Frame& frame);
    bool Submit(const VkSubmitInfo2& submit, VkFence fence);
    bool UseImage(VkCommandBuffer commands, VkImage image, VkImageLayout layout, VkPipelineStageFlags2 stages, VkAccessFlags2 access)
    {
        return gpu_->Barriers().Use(commands, image, {layout, stages, access});
    }

    std::shared_ptr<VulkanGpu> gpu_;
    std::unique_ptr<Resources> resources_;
    SDL_Window* window_ = nullptr;
    // A surface to show the picture on (else the images are all there is: Capture)
    bool surfaceWanted_ = false;
    bool vsync_ = true;
    bool adaptive_ = false;
    bool relaxedSupported_ = false;
    bool swapchainStale_ = false;

    VkDescriptorSetLayout setLayout_ = VK_NULL_HANDLE;
    VkPipelineLayout pipelineLayout_ = VK_NULL_HANDLE;
    VkShaderModule vertexShader_ = VK_NULL_HANDLE;
    VkShaderModule fragmentShaders_[static_cast<u32>(Program::Count)] = {};
    std::map<std::pair<u32, VkFormat>, VkPipeline> pipelines_;
    VkSampler linearSampler_ = VK_NULL_HANDLE;
    VkSampler nearestSampler_ = VK_NULL_HANDLE;
    VkCommandPool commandPool_ = VK_NULL_HANDLE;
    Frame frames_[FramesInFlight];
    u32 frameIndex_ = 0;
    // The presenter's timeline: the number of the last submission, which VulkanGpu::presented reaches when it is done
    u64 presentedValue_ = 0;
    std::unique_ptr<Ui::VulkanOverlayDevice> overlay_;

    // The swapchain
    VkSwapchainKHR swapchain_ = VK_NULL_HANDLE;
    std::vector<VkImage> swapImages_;
    std::vector<VkImageView> swapViews_;
    std::vector<VkSemaphore> renderDone_;
    VkFormat swapFormat_ = VK_FORMAT_UNDEFINED;
    VkExtent2D swapExtent_{};
    VkPresentModeKHR presentMode_ = VK_PRESENT_MODE_FIFO_KHR;
    bool presentModeLogged_ = false;

    // The picture in use
    Source_ source_ = Source_::None;
    VulkanShown shown_;
    u32 width_ = 0;
    u32 height_ = 0;
    // The software GS's pixels: waiting to be uploaded, in their staging buffer, into the image
    std::vector<u32> cpuPixels_;
    ImageObject cpuImage_;
    bool cpuDirty_ = false;

    // SMAA's three images (edges, weights, the blended picture)
    ImageObject smaa_[3];
    // Reduce Flashing's two images and the one drawn last
    ImageObject history_[2];
    u32 historyLast_ = 0;
    bool historyHeld_ = false;
    // Capture's image and the buffer it is read from
    ImageObject captureImage_;
    BufferObject captureBuffer_;
    // (the one logged: a missing or failing shader isn't logged every frame)
    bool brokenLogged_ = false;
};

VulkanPresenter::~VulkanPresenter()
{
    if (gpu_ == nullptr)
    {
        return;
    }
    Functions& fn = gpu_->fn;
    VkDevice device = gpu_->device;
    fn.vkDeviceWaitIdle(device);
    overlay_.reset();
    DestroySwapchain();
    if (resources_ != nullptr)
    {
        for (ImageObject& image : smaa_)
        {
            resources_->FreeImage(&image);
        }
        for (ImageObject& image : history_)
        {
            resources_->FreeImage(&image);
        }
        resources_->FreeImage(&cpuImage_);
        resources_->FreeImage(&captureImage_);
        resources_->FreeBuffer(&captureBuffer_);
    }
    for (const auto& pipeline : pipelines_)
    {
        fn.vkDestroyPipeline(device, pipeline.second, nullptr);
    }
    for (Frame& frame : frames_)
    {
        for (BufferObject& buffer : frame.staging)
        {
            resources_->FreeBuffer(&buffer);
        }
        if (frame.fence != VK_NULL_HANDLE)
        {
            fn.vkDestroyFence(device, frame.fence, nullptr);
        }
        if (frame.acquired != VK_NULL_HANDLE)
        {
            fn.vkDestroySemaphore(device, frame.acquired, nullptr);
        }
        if (frame.pool != VK_NULL_HANDLE)
        {
            fn.vkDestroyDescriptorPool(device, frame.pool, nullptr);
        }
    }
    if (commandPool_ != VK_NULL_HANDLE)
    {
        fn.vkDestroyCommandPool(device, commandPool_, nullptr);
    }
    for (const VkSampler sampler : {linearSampler_, nearestSampler_})
    {
        if (sampler != VK_NULL_HANDLE)
        {
            fn.vkDestroySampler(device, sampler, nullptr);
        }
    }
    for (const VkShaderModule module : fragmentShaders_)
    {
        if (module != VK_NULL_HANDLE)
        {
            fn.vkDestroyShaderModule(device, module, nullptr);
        }
    }
    if (vertexShader_ != VK_NULL_HANDLE)
    {
        fn.vkDestroyShaderModule(device, vertexShader_, nullptr);
    }
    if (pipelineLayout_ != VK_NULL_HANDLE)
    {
        fn.vkDestroyPipelineLayout(device, pipelineLayout_, nullptr);
    }
    if (setLayout_ != VK_NULL_HANDLE)
    {
        fn.vkDestroyDescriptorSetLayout(device, setLayout_, nullptr);
    }
    resources_.reset();
    // SDL's rule: the surface goes before the window does
    gpu_->DestroySurface();
}

SDL_WindowFlags VulkanPresenter::PrepareWindow()
{
    // The window can have a Vulkan surface only where SDL's video driver has Vulkan (not the dummy one)
    if (SDL_Vulkan_LoadLibrary(nullptr))
    {
        SDL_Vulkan_UnloadLibrary();
        surfaceWanted_ = true;
        return SDL_WINDOW_VULKAN;
    }
    Log("graphics: SDL's video driver has no Vulkan (%s): the window has no surface", SDL_GetError());
    return 0;
}

bool VulkanPresenter::Open(SDL_Window* window, bool vsync)
{
    window_ = window;
    vsync_ = vsync;
    // A window of Vulkan's own gets a surface; a hidden one (a headless run's pictures) or none (a test) gets images only
    const bool vulkanWindow = window != nullptr && (SDL_GetWindowFlags(window) & SDL_WINDOW_VULKAN) != 0;
    if (window != nullptr && !vulkanWindow && (SDL_GetWindowFlags(window) & SDL_WINDOW_HIDDEN) == 0)
    {
        Log("graphics: Vulkan: this window has no Vulkan surface");
        return false;
    }
    std::string why;
    gpu_ = VulkanGpu::Shared(vulkanWindow ? window : nullptr, &why);
    if (gpu_ == nullptr)
    {
        Log("graphics: Vulkan: no window drawing%s%s", why.empty() ? "" : ": ", why.c_str());
        return false;
    }
    if (vulkanWindow && gpu_->surface == VK_NULL_HANDLE)
    {
        // (a device made before this window, with no surface: this window can't be shown on it)
        Log("graphics: Vulkan: the device was made without this window's surface");
        gpu_.reset();
        return false;
    }
    surfaceWanted_ = vulkanWindow;
    resources_ = std::make_unique<Resources>(gpu_);
    if (!resources_->Ok() || !MakeLayouts() || !MakeFrames())
    {
        Log("graphics: Vulkan: the window's drawing couldn't be set up");
        return false;
    }
    overlay_ = Ui::VulkanOverlayDevice::Make(gpu_, resources_.get());
    if (surfaceWanted_)
    {
        // What the surface can present with (adaptive v-sync is FIFO_RELAXED: a late frame is shown at once)
        u32 count = 0;
        gpu_->fn.vkGetPhysicalDeviceSurfacePresentModesKHR(gpu_->physical, gpu_->surface, &count, nullptr);
        std::vector<VkPresentModeKHR> modes(count);
        gpu_->fn.vkGetPhysicalDeviceSurfacePresentModesKHR(gpu_->physical, gpu_->surface, &count, modes.data());
        relaxedSupported_ = std::find(modes.begin(), modes.end(), VK_PRESENT_MODE_FIFO_RELAXED_KHR) != modes.end();
    }
    return true;
}

bool VulkanPresenter::MakeLayouts()
{
    Functions& fn = gpu_->fn;
    VkDevice device = gpu_->device;
    const VkDescriptorSetLayoutBinding bindings[2] = {
        {0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}};
    VkDescriptorSetLayoutCreateInfo setInfo{};
    setInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    setInfo.bindingCount = 2;
    setInfo.pBindings = bindings;
    if (fn.vkCreateDescriptorSetLayout(device, &setInfo, nullptr, &setLayout_) != VK_SUCCESS)
    {
        return false;
    }
    const VkPushConstantRange push = {VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(PicturePush)};
    VkPipelineLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layoutInfo.setLayoutCount = 1;
    layoutInfo.pSetLayouts = &setLayout_;
    layoutInfo.pushConstantRangeCount = 1;
    layoutInfo.pPushConstantRanges = &push;
    if (fn.vkCreatePipelineLayout(device, &layoutInfo, nullptr, &pipelineLayout_) != VK_SUCCESS)
    {
        return false;
    }
    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.addressModeU = samplerInfo.addressModeV = samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.magFilter = samplerInfo.minFilter = VK_FILTER_LINEAR;
    if (fn.vkCreateSampler(device, &samplerInfo, nullptr, &linearSampler_) != VK_SUCCESS)
    {
        return false;
    }
    samplerInfo.magFilter = samplerInfo.minFilter = VK_FILTER_NEAREST;
    if (fn.vkCreateSampler(device, &samplerInfo, nullptr, &nearestSampler_) != VK_SUCCESS)
    {
        return false;
    }
    vertexShader_ = resources_->MakeShader("present_vert");
    bool shaders = vertexShader_ != VK_NULL_HANDLE;
    for (u32 i = 0; i < static_cast<u32>(Program::Count); i++)
    {
        fragmentShaders_[i] = resources_->MakeShader(ProgramShaders[i]);
        shaders = shaders && fragmentShaders_[i] != VK_NULL_HANDLE;
    }
    return shaders;
}

bool VulkanPresenter::MakeFrames()
{
    Functions& fn = gpu_->fn;
    VkDevice device = gpu_->device;
    VkCommandPoolCreateInfo pool{};
    pool.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    pool.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    pool.queueFamilyIndex = gpu_->queueFamily;
    if (fn.vkCreateCommandPool(device, &pool, nullptr, &commandPool_) != VK_SUCCESS)
    {
        return false;
    }
    for (Frame& frame : frames_)
    {
        VkCommandBufferAllocateInfo allocate{};
        allocate.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocate.commandPool = commandPool_;
        allocate.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocate.commandBufferCount = 1;
        VkFenceCreateInfo fence{};
        fence.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        VkSemaphoreCreateInfo semaphore{};
        semaphore.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        // (a pass or three a frame: each needs one set of two samplers)
        const VkDescriptorPoolSize size = {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 32};
        VkDescriptorPoolCreateInfo poolInfo{};
        poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        poolInfo.maxSets = 16;
        poolInfo.poolSizeCount = 1;
        poolInfo.pPoolSizes = &size;
        if (fn.vkAllocateCommandBuffers(device, &allocate, &frame.commands) != VK_SUCCESS ||
            fn.vkCreateFence(device, &fence, nullptr, &frame.fence) != VK_SUCCESS ||
            fn.vkCreateSemaphore(device, &semaphore, nullptr, &frame.acquired) != VK_SUCCESS ||
            fn.vkCreateDescriptorPool(device, &poolInfo, nullptr, &frame.pool) != VK_SUCCESS)
        {
            return false;
        }
    }
    return true;
}

// The pipeline of a program for a target format (made the first time): a strip of four vertices over the viewport, no blending
VkPipeline VulkanPresenter::PipelineFor(Program program, VkFormat format)
{
    const auto key = std::make_pair(static_cast<u32>(program), format);
    const auto found = pipelines_.find(key);
    if (found != pipelines_.end())
    {
        return found->second;
    }
    const VkPipelineShaderStageCreateInfo stages[2] = {
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, vertexShader_, "main", nullptr},
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT,
         fragmentShaders_[static_cast<u32>(program)], "main", nullptr}};
    VkPipelineVertexInputStateCreateInfo vertexInput{};
    vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    VkPipelineInputAssemblyStateCreateInfo assembly{};
    assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
    VkPipelineViewportStateCreateInfo viewport{};
    viewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewport.viewportCount = 1;
    viewport.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo raster{};
    raster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    raster.polygonMode = VK_POLYGON_MODE_FILL;
    raster.cullMode = VK_CULL_MODE_NONE;
    raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    raster.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo multisample{};
    multisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineColorBlendAttachmentState attachment{};
    attachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    VkPipelineColorBlendStateCreateInfo blend{};
    blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    blend.attachmentCount = 1;
    blend.pAttachments = &attachment;
    const VkDynamicState dynamic[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamicState{};
    dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamicState.dynamicStateCount = 2;
    dynamicState.pDynamicStates = dynamic;
    VkPipelineRenderingCreateInfo rendering{};
    rendering.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    rendering.colorAttachmentCount = 1;
    rendering.pColorAttachmentFormats = &format;
    VkGraphicsPipelineCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    info.pNext = &rendering;
    info.stageCount = 2;
    info.pStages = stages;
    info.pVertexInputState = &vertexInput;
    info.pInputAssemblyState = &assembly;
    info.pViewportState = &viewport;
    info.pRasterizationState = &raster;
    info.pMultisampleState = &multisample;
    info.pColorBlendState = &blend;
    info.pDynamicState = &dynamicState;
    info.layout = pipelineLayout_;
    VkPipeline pipeline = VK_NULL_HANDLE;
    if (gpu_->fn.vkCreateGraphicsPipelines(gpu_->device, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline) != VK_SUCCESS)
    {
        Log("graphics: Vulkan: the window's pipeline %u couldn't be made", static_cast<u32>(program));
        return VK_NULL_HANDLE;
    }
    pipelines_[key] = pipeline;
    return pipeline;
}

// A frame's last submission waited for
void VulkanPresenter::WaitFrame(Frame& frame)
{
    if (frame.inFlight)
    {
        gpu_->fn.vkWaitForFences(gpu_->device, 1, &frame.fence, VK_TRUE, UINT64_MAX);
        gpu_->fn.vkResetFences(gpu_->device, 1, &frame.fence);
        frame.inFlight = false;
    }
}

// All frames sent so far finished (before an image they use is let go of)
void VulkanPresenter::WaitFrames()
{
    for (Frame& frame : frames_)
    {
        WaitFrame(frame);
    }
}

// The next frame of the ring, its last use waited for, its descriptor sets free
Frame& VulkanPresenter::NextFrame(u32* index)
{
    *index = frameIndex_;
    Frame& frame = frames_[frameIndex_];
    frameIndex_ = (frameIndex_ + 1) % FramesInFlight;
    WaitFrame(frame);
    // (what its last commands read is done with; the frame being recorded keeps its own until it has been sent and waited for)
    for (BufferObject& buffer : frame.staging)
    {
        resources_->FreeBuffer(&buffer);
    }
    frame.staging.clear();
    gpu_->fn.vkResetDescriptorPool(gpu_->device, frame.pool, 0);
    return frame;
}

bool VulkanPresenter::Submit(const VkSubmitInfo2& submit, VkFence fence)
{
    std::lock_guard<std::mutex> lock(gpu_->queueLock);
    const VkResult result = gpu_->fn.vkQueueSubmit2(gpu_->queue, 1, &submit, fence);
    if (result == VK_ERROR_DEVICE_LOST)
    {
        gpu_->MarkLost("the presenter's vkQueueSubmit2");
    }
    return result == VK_SUCCESS;
}

// ---- The swapchain

VkPresentModeKHR VulkanPresenter::ChoosePresentMode()
{
    u32 count = 0;
    gpu_->fn.vkGetPhysicalDeviceSurfacePresentModesKHR(gpu_->physical, gpu_->surface, &count, nullptr);
    std::vector<VkPresentModeKHR> modes(count);
    gpu_->fn.vkGetPhysicalDeviceSurfacePresentModesKHR(gpu_->physical, gpu_->surface, &count, modes.data());
    const auto has = [&](VkPresentModeKHR mode) { return std::find(modes.begin(), modes.end(), mode) != modes.end(); };
    // V-sync on: FIFO (always there). Adaptive: FIFO_RELAXED. Off: MAILBOX (newest picture, no tearing) else IMMEDIATE, else FIFO
    if (adaptive_ && has(VK_PRESENT_MODE_FIFO_RELAXED_KHR))
    {
        return VK_PRESENT_MODE_FIFO_RELAXED_KHR;
    }
    if (!vsync_)
    {
        if (has(VK_PRESENT_MODE_MAILBOX_KHR))
        {
            return VK_PRESENT_MODE_MAILBOX_KHR;
        }
        if (has(VK_PRESENT_MODE_IMMEDIATE_KHR))
        {
            return VK_PRESENT_MODE_IMMEDIATE_KHR;
        }
        Log("graphics: Vulkan: no way to show frames without v-sync here: v-sync stays on");
    }
    return VK_PRESENT_MODE_FIFO_KHR;
}

void VulkanPresenter::DestroySwapchain()
{
    Functions& fn = gpu_->fn;
    VkDevice device = gpu_->device;
    if (swapchain_ != VK_NULL_HANDLE)
    {
        // The queue idle first: a frame's present waits on its image's semaphore, and that has to be done before the semaphore goes
        // (the renderer's thread submits to the same queue, so the wait is made under its lock)
        std::lock_guard<std::mutex> lock(gpu_->queueLock);
        fn.vkQueueWaitIdle(gpu_->queue);
    }
    for (const VkImageView view : swapViews_)
    {
        fn.vkDestroyImageView(device, view, nullptr);
    }
    for (const VkImage image : swapImages_)
    {
        gpu_->Barriers().Forget(image);
    }
    for (const VkSemaphore semaphore : renderDone_)
    {
        fn.vkDestroySemaphore(device, semaphore, nullptr);
    }
    swapViews_.clear();
    swapImages_.clear();
    renderDone_.clear();
    if (swapchain_ != VK_NULL_HANDLE)
    {
        fn.vkDestroySwapchainKHR(device, swapchain_, nullptr);
        swapchain_ = VK_NULL_HANDLE;
    }
}

// A swapchain of this size and the present mode wanted (made again when either has changed); false when there is nothing to show
// to (no surface, a window of no size)
bool VulkanPresenter::EnsureSwapchain(u32 width, u32 height)
{
    if (!surfaceWanted_ || gpu_->surface == VK_NULL_HANDLE)
    {
        return false;
    }
    Functions& fn = gpu_->fn;
    VkSurfaceCapabilitiesKHR caps{};
    if (fn.vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu_->physical, gpu_->surface, &caps) != VK_SUCCESS)
    {
        return false;
    }
    VkExtent2D extent = caps.currentExtent;
    if (extent.width == 0xFFFFFFFFu)
    {
        extent.width = std::clamp(width, caps.minImageExtent.width, caps.maxImageExtent.width);
        extent.height = std::clamp(height, caps.minImageExtent.height, caps.maxImageExtent.height);
    }
    if (extent.width == 0 || extent.height == 0)
    {
        return false;
    }
    const VkPresentModeKHR mode = ChoosePresentMode();
    if (swapchain_ != VK_NULL_HANDLE && !swapchainStale_ && extent.width == swapExtent_.width && extent.height == swapExtent_.height &&
        mode == presentMode_)
    {
        return true;
    }

    // The old one's frames done before its images go
    WaitFrames();
    u32 formatCount = 0;
    fn.vkGetPhysicalDeviceSurfaceFormatsKHR(gpu_->physical, gpu_->surface, &formatCount, nullptr);
    std::vector<VkSurfaceFormatKHR> formats(formatCount);
    fn.vkGetPhysicalDeviceSurfaceFormatsKHR(gpu_->physical, gpu_->surface, &formatCount, formats.data());
    // A plain (not sRGB) format: the picture's colours are written as they are, as OpenGL's default framebuffer takes them
    VkSurfaceFormatKHR chosen{VK_FORMAT_UNDEFINED, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR};
    for (const VkFormat wanted : {VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_B8G8R8A8_UNORM})
    {
        for (const VkSurfaceFormatKHR& format : formats)
        {
            if (chosen.format == VK_FORMAT_UNDEFINED && format.format == wanted && format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
            {
                chosen = format;
            }
        }
    }
    if (chosen.format == VK_FORMAT_UNDEFINED || (caps.supportedUsageFlags & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) == 0)
    {
        Log("graphics: Vulkan: the surface has no plain 8 bit format to draw into");
        return false;
    }
    u32 count = caps.minImageCount + 1;
    if (caps.maxImageCount != 0)
    {
        count = std::min(count, caps.maxImageCount);
    }
    VkCompositeAlphaFlagBitsKHR alpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    for (const VkCompositeAlphaFlagBitsKHR candidate : {VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR, VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR,
                                                        VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR, VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR})
    {
        if ((caps.supportedCompositeAlpha & candidate) != 0)
        {
            alpha = candidate;
            break;
        }
    }
    VkSwapchainCreateInfoKHR info{};
    info.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    info.surface = gpu_->surface;
    info.minImageCount = count;
    info.imageFormat = chosen.format;
    info.imageColorSpace = chosen.colorSpace;
    info.imageExtent = extent;
    info.imageArrayLayers = 1;
    info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    info.preTransform = caps.currentTransform;
    info.compositeAlpha = alpha;
    info.presentMode = mode;
    info.clipped = VK_TRUE;
    info.oldSwapchain = swapchain_;
    VkSwapchainKHR made = VK_NULL_HANDLE;
    const VkResult result = fn.vkCreateSwapchainKHR(gpu_->device, &info, nullptr, &made);
    // (the old one is retired by the new: its images and views go now, then it)
    DestroySwapchain();
    if (result != VK_SUCCESS)
    {
        Log("graphics: Vulkan: no swapchain (VkResult %d)", static_cast<int>(result));
        return false;
    }
    swapchain_ = made;
    swapFormat_ = chosen.format;
    swapExtent_ = extent;
    presentMode_ = mode;
    swapchainStale_ = false;
    u32 imageCount = 0;
    fn.vkGetSwapchainImagesKHR(gpu_->device, swapchain_, &imageCount, nullptr);
    swapImages_.resize(imageCount);
    fn.vkGetSwapchainImagesKHR(gpu_->device, swapchain_, &imageCount, swapImages_.data());
    for (const VkImage image : swapImages_)
    {
        VkImageViewCreateInfo view{};
        view.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        view.image = image;
        view.viewType = VK_IMAGE_VIEW_TYPE_2D;
        view.format = swapFormat_;
        view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        VkImageView made_view = VK_NULL_HANDLE;
        VkSemaphoreCreateInfo semaphore{};
        semaphore.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        VkSemaphore done = VK_NULL_HANDLE;
        if (fn.vkCreateImageView(gpu_->device, &view, nullptr, &made_view) != VK_SUCCESS ||
            fn.vkCreateSemaphore(gpu_->device, &semaphore, nullptr, &done) != VK_SUCCESS)
        {
            return false;
        }
        swapViews_.push_back(made_view);
        renderDone_.push_back(done);
        gpu_->Barriers().Add(image, VK_IMAGE_ASPECT_COLOR_BIT);
    }
    // Every image taken into the layout the first frame's transition leaves from (and the tracker told), so the first use is
    // like every other
    VkCommandBuffer commands = VK_NULL_HANDLE;
    VkCommandBufferAllocateInfo allocate{};
    allocate.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocate.commandPool = commandPool_;
    allocate.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocate.commandBufferCount = 1;
    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    VkFence fence = VK_NULL_HANDLE;
    VkCommandBufferBeginInfo begin{};
    begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    bool ok = fn.vkAllocateCommandBuffers(gpu_->device, &allocate, &commands) == VK_SUCCESS &&
              fn.vkCreateFence(gpu_->device, &fenceInfo, nullptr, &fence) == VK_SUCCESS &&
              fn.vkBeginCommandBuffer(commands, &begin) == VK_SUCCESS;
    for (const VkImage image : swapImages_)
    {
        ok = ok && UseImage(commands, image, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, 0);
    }
    ok = ok && fn.vkEndCommandBuffer(commands) == VK_SUCCESS;
    if (ok)
    {
        VkCommandBufferSubmitInfo commandInfo{};
        commandInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
        commandInfo.commandBuffer = commands;
        VkSubmitInfo2 submit{};
        submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
        submit.commandBufferInfoCount = 1;
        submit.pCommandBufferInfos = &commandInfo;
        ok = Submit(submit, fence) && fn.vkWaitForFences(gpu_->device, 1, &fence, VK_TRUE, UINT64_MAX) == VK_SUCCESS;
    }
    if (fence != VK_NULL_HANDLE)
    {
        fn.vkDestroyFence(gpu_->device, fence, nullptr);
    }
    if (commands != VK_NULL_HANDLE)
    {
        fn.vkFreeCommandBuffers(gpu_->device, commandPool_, 1, &commands);
    }
    if (!presentModeLogged_ || true)
    {
        static const char* names[] = {"immediate", "mailbox", "FIFO (v-sync)", "FIFO relaxed (adaptive v-sync)"};
        Log("graphics: Vulkan: swapchain of %u images, %ux%u, %s", imageCount, extent.width, extent.height,
            static_cast<u32>(presentMode_) < 4 ? names[static_cast<u32>(presentMode_)] : "other");
        presentModeLogged_ = true;
    }
    return ok;
}

// ---- The picture in use

void VulkanPresenter::UseShown(NativeGraphics::ShownTexture& shown)
{
    if (shown.vulkan == nullptr)
    {
        return;
    }
    shown_ = *static_cast<const VulkanShown*>(shown.vulkan);
    source_ = Source_::Slot;
    width_ = shown.width;
    height_ = shown.height;
}

void VulkanPresenter::UsePixels(const Gs::DisplayImage& image)
{
    cpuPixels_ = image.pixels;
    cpuDirty_ = true;
    source_ = Source_::Cpu;
    width_ = image.width;
    height_ = image.height;
}

// What a pass reads: the shown copy (waited for on the GPU by the submission), or the software GS's pixels copied into their image
bool VulkanPresenter::PrepareSource(VkCommandBuffer commands, Frame& frame, Source* source)
{
    *source = Source{};
    if (source_ == Source_::Slot)
    {
        source->image = shown_.image;
        source->view = shown_.view;
        source->width = shown_.width;
        source->height = shown_.height;
        // (left sampleable by the renderer; the tracker knows it)
        return UseImage(commands, shown_.image, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                        VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    }
    if (source_ != Source_::Cpu || width_ == 0 || height_ == 0)
    {
        return false;
    }
    if (!cpuImage_.Valid() || cpuImage_.width != width_ || cpuImage_.height != height_)
    {
        WaitFrames();
        resources_->FreeImage(&cpuImage_);
        if (!resources_->MakeImage(width_, height_, PictureFormat, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, &cpuImage_))
        {
            return false;
        }
        cpuDirty_ = true;
    }
    if (cpuDirty_)
    {
        BufferObject staging;
        const VkDeviceSize bytes = static_cast<VkDeviceSize>(width_) * height_ * 4;
        if (!resources_->MakeBuffer(bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, MemoryUse::Upload, &staging))
        {
            return false;
        }
        std::memcpy(staging.mapped, cpuPixels_.data(), static_cast<size_t>(bytes));
        if (!UseImage(commands, cpuImage_.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT))
        {
            resources_->FreeBuffer(&staging);
            return false;
        }
        VkBufferImageCopy copy{};
        copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        copy.imageExtent = {width_, height_, 1};
        gpu_->fn.vkCmdCopyBufferToImage(commands, staging.buffer, cpuImage_.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
        cpuDirty_ = false;
        // (the staging buffer is let go of when the frame's fence has passed: kept until the frames are waited for)
        frame.staging.push_back(staging);
    }
    source->image = cpuImage_.image;
    source->view = cpuImage_.view;
    source->width = width_;
    source->height = height_;
    return UseImage(commands, cpuImage_.image, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                    VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
}

// ---- Passes

// The constants of a picture program: look, scaling, the picture's texel, the place it is drawn into, the PS2's lines (CRT)
PicturePush PushOf(const PictureLook& look, PictureScaling scaling, u32 sourceWidth, u32 sourceHeight, f32 viewWidth, f32 viewHeight,
                   const f32 lines[2])
{
    PicturePush push{};
    push.look[0] = look.brightness;
    push.look[1] = look.power;
    push.look[2] = static_cast<f32>(look.colourFilter);
    push.look[3] = look.flashStep;
    push.scaling[0] = scaling == PictureScaling::Sharp ? 1.0f : 0.0f;
    push.texel[0] = 1.0f / static_cast<f32>(sourceWidth);
    push.texel[1] = 1.0f / static_cast<f32>(sourceHeight);
    push.viewSize[0] = viewWidth;
    push.viewSize[1] = viewHeight;
    push.pictureSize[0] = lines[0];
    push.pictureSize[1] = lines[1];
    return push;
}

// An image that is read by a pass, in the layout and with the barrier that needs
bool VulkanPresenter::Sampled(VkCommandBuffer commands, const Source& source)
{
    return UseImage(commands, source.image, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                    VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
}

// The target taken for drawing and a render instance begun over all of it, cleared to opaque black
bool VulkanPresenter::Begin(VkCommandBuffer commands, const Target& target)
{
    if (!UseImage(commands, target.image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                  VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT))
    {
        return false;
    }
    VkRenderingAttachmentInfo colour{};
    colour.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    colour.imageView = target.view;
    colour.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    colour.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    colour.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    colour.clearValue.color = {{0.0f, 0.0f, 0.0f, 1.0f}};
    VkRenderingInfo info{};
    info.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    info.renderArea = {{0, 0}, {target.width, target.height}};
    info.layerCount = 1;
    info.colorAttachmentCount = 1;
    info.pColorAttachments = &colour;
    gpu_->fn.vkCmdBeginRendering(commands, &info);
    return true;
}

void VulkanPresenter::End(VkCommandBuffer commands) { gpu_->fn.vkCmdEndRendering(commands); }

// A quad of a program over a rectangle of the target, reading the picture (binding 0) and the history (binding 1)
bool VulkanPresenter::Quad(VkCommandBuffer commands, Frame& frame, Program program, VkFormat format, const Source& picture,
                           const Source& history, bool nearest, const PicturePush& push, const VkViewport& viewport,
                           const VkRect2D& scissor)
{
    Functions& fn = gpu_->fn;
    const VkPipeline pipeline = PipelineFor(program, format);
    if (pipeline == VK_NULL_HANDLE)
    {
        return false;
    }
    VkDescriptorSetAllocateInfo allocate{};
    allocate.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocate.descriptorPool = frame.pool;
    allocate.descriptorSetCount = 1;
    allocate.pSetLayouts = &setLayout_;
    VkDescriptorSet set = VK_NULL_HANDLE;
    if (fn.vkAllocateDescriptorSets(gpu_->device, &allocate, &set) != VK_SUCCESS)
    {
        return false;
    }
    const VkDescriptorImageInfo images[2] = {
        {SamplerFor(nearest), picture.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
        {linearSampler_, history.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
    VkWriteDescriptorSet writes[2]{};
    for (u32 i = 0; i < 2; i++)
    {
        writes[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[i].dstSet = set;
        writes[i].dstBinding = i;
        writes[i].descriptorCount = 1;
        writes[i].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        writes[i].pImageInfo = &images[i];
    }
    fn.vkUpdateDescriptorSets(gpu_->device, 2, writes, 0, nullptr);
    fn.vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    fn.vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout_, 0, 1, &set, 0, nullptr);
    fn.vkCmdPushConstants(commands, pipelineLayout_, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(PicturePush), &push);
    fn.vkCmdSetViewport(commands, 0, 1, &viewport);
    fn.vkCmdSetScissor(commands, 0, 1, &scissor);
    fn.vkCmdDraw(commands, 4, 1, 0, 0);
    return true;
}

bool VulkanPresenter::Pass(VkCommandBuffer commands, Frame& frame, Program program, const ImageObject& into, const Source& picture,
                           const Source& history, bool nearest, const PicturePush& push)
{
    const Target target = {into.image, into.view, into.format, into.width, into.height};
    const VkViewport viewport = {0.0f, 0.0f, static_cast<f32>(into.width), static_cast<f32>(into.height), 0.0f, 1.0f};
    const VkRect2D whole = {{0, 0}, {into.width, into.height}};
    if (!Sampled(commands, picture) || !Sampled(commands, history) || !Begin(commands, target))
    {
        return false;
    }
    const bool drawn = Quad(commands, frame, program, into.format, picture, history, nearest, push, viewport, whole);
    End(commands);
    return drawn;
}

// Images of a size (made again when it changes, after the frames that use them are done)
bool VulkanPresenter::PrepareImages(ImageObject* images, u32 count, u32 width, u32 height, bool* made)
{
    if (images[0].Valid() && images[0].width == width && images[0].height == height)
    {
        return true;
    }
    if (made != nullptr)
    {
        *made = true;
    }
    WaitFrames();
    for (u32 i = 0; i < count; i++)
    {
        resources_->FreeImage(&images[i]);
    }
    for (u32 i = 0; i < count; i++)
    {
        if (!resources_->MakeImage(width, height, PictureFormat, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, &images[i]))
        {
            return false;
        }
    }
    return true;
}

// SMAA's passes (smaa_shaders.h): the picture's edges, the weights of the edges, the picture blended by them (the weights are the
// history sampler's)
bool VulkanPresenter::RunSmaa(VkCommandBuffer commands, Frame& frame, const Source& source, Source* blended)
{
    if (!PrepareImages(smaa_, 3, source.width, source.height))
    {
        return false;
    }
    const f32 lines[2] = {0, 0};
    const PicturePush push = PushOf(PictureLook{}, PictureScaling::Smooth, source.width, source.height, static_cast<f32>(source.width),
                                    static_cast<f32>(source.height), lines);
    const auto of = [](const ImageObject& image) { return Source{image.image, image.view, image.width, image.height}; };
    const Source edges = of(smaa_[0]), weights = of(smaa_[1]);
    return Pass(commands, frame, Program::SmaaEdges, smaa_[0], source, source, false, push) &&
           Pass(commands, frame, Program::SmaaWeights, smaa_[1], edges, source, false, push) &&
           Pass(commands, frame, Program::SmaaBlend, smaa_[2], source, weights, false, push) && (*blended = of(smaa_[2]), true);
}

// ---- A frame

bool VulkanPresenter::Draw(VkCommandBuffer commands, Frame& frame, u32 frameIndex, const WindowFrame& wf, bool picture, const Target& target)
{
    const SDL_FRect& dst = wf.place;
    Source source;
    bool drawn = picture && dst.w > 0 && dst.h > 0 && PrepareSource(commands, frame, &source);
    PictureFilter filter = wf.filter;
    // SMAA: the picture drawn is the blended one, plain
    if (filter == PictureFilter::Smaa)
    {
        filter = PictureFilter::Plain;
        Source blended;
        if (drawn && RunSmaa(commands, frame, source, &blended))
        {
            source = blended;
        }
    }
    const bool nearest = wf.scaling == PictureScaling::Pixelated;
    const Program program = filter == PictureFilter::Crt ? Program::Crt : filter == PictureFilter::Fxaa ? Program::Fxaa : Program::Plain;
    // The picture's rectangle in the target, whole pixels as OpenGL's: its left, and its top (OpenGL counts from the bottom)
    const s32 glBottom = static_cast<s32>(static_cast<f32>(wf.height) - dst.y - dst.h);
    const VkViewport viewport = {static_cast<f32>(static_cast<s32>(dst.x)),
                                 static_cast<f32>(wf.height - glBottom - static_cast<s32>(dst.h)),
                                 static_cast<f32>(static_cast<s32>(dst.w)),
                                 static_cast<f32>(static_cast<s32>(dst.h)), 0.0f, 1.0f};
    const VkRect2D whole = {{0, 0}, {target.width, target.height}};

    // Reduce Flashing: the picture drawn into the next history image, limited by the last, then that drawn into the window
    const u32 placeWidth = static_cast<u32>(dst.w + 0.5f), placeHeight = static_cast<u32>(dst.h + 0.5f);
    bool limited = drawn && wf.look.flashStep < 1.0f && placeWidth > 0 && placeHeight > 0;
    bool fresh = false;
    if (limited && !PrepareImages(history_, 2, placeWidth, placeHeight, &fresh))
    {
        limited = false;
    }
    if (fresh)
    {
        // (new images hold nothing: this frame has none before it)
        historyHeld_ = false;
    }
    Source drawSource = source;
    if (limited)
    {
        const u32 next = historyLast_ ^ 1;
        PictureLook look = wf.look;
        look.flashStep = historyHeld_ ? look.flashStep : 1.0f;
        const Source last = {history_[historyLast_].image, history_[historyLast_].view, placeWidth, placeHeight};
        const PicturePush push = PushOf(look, wf.scaling, source.width, source.height, static_cast<f32>(placeWidth),
                                        static_cast<f32>(placeHeight), wf.pictureLines);
        if (!Pass(commands, frame, program, history_[next], source, historyHeld_ ? last : source, nearest, push))
        {
            return false;
        }
        historyLast_ = next;
        historyHeld_ = true;
        drawSource = {history_[next].image, history_[next].view, placeWidth, placeHeight};
    }
    else if (wf.look.flashStep >= 1.0f)
    {
        historyHeld_ = false;
    }
    if (drawn && !Sampled(commands, drawSource))
    {
        return false;
    }
    if (!Begin(commands, target))
    {
        return false;
    }
    if (drawn)
    {
        PicturePush push;
        if (limited)
        {
            push = PushOf(PictureLook{}, PictureScaling::Smooth, placeWidth, placeHeight, dst.w, dst.h, wf.pictureLines);
        }
        else
        {
            push = PushOf(wf.look, wf.scaling, source.width, source.height, dst.w, dst.h, wf.pictureLines);
        }
        Quad(commands, frame, limited ? Program::Plain : program, target.format, drawSource, drawSource, limited ? false : nearest, push,
             viewport, whole);
    }
    if (overlay_ != nullptr)
    {
        // The overlay's own viewport is the whole target's
        overlay_->Begin(commands, target.format, frameIndex);
        Ui::MenusDraw(*overlay_, wf.width, wf.height, wf.pixelScale, dst);
        overlay_->End();
    }
    End(commands);
    return true;
}

// The command buffer of a frame begun
static bool BeginCommands(Functions& fn, VkCommandBuffer commands)
{
    fn.vkResetCommandBuffer(commands, 0);
    VkCommandBufferBeginInfo begin{};
    begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    return fn.vkBeginCommandBuffer(commands, &begin) == VK_SUCCESS;
}

void* VulkanPresenter::Present(const WindowFrame& wf, bool picture)
{
    if (gpu_ == nullptr || gpu_->lost.load() || !EnsureSwapchain(static_cast<u32>(wf.width), static_cast<u32>(wf.height)))
    {
        // (nothing to show to: the window is hidden, has no surface or has no size, or the graphics card is lost)
        return nullptr;
    }
    Functions& fn = gpu_->fn;
    u32 frameIndex = 0;
    Frame& frame = NextFrame(&frameIndex);
    u32 imageIndex = 0;
    VkResult result = fn.vkAcquireNextImageKHR(gpu_->device, swapchain_, UINT64_MAX, frame.acquired, VK_NULL_HANDLE, &imageIndex);
    if (result == VK_ERROR_OUT_OF_DATE_KHR)
    {
        // The window changed under the swapchain: a new one, and this frame is tried once more
        swapchainStale_ = true;
        if (!EnsureSwapchain(static_cast<u32>(wf.width), static_cast<u32>(wf.height)))
        {
            return nullptr;
        }
        result = fn.vkAcquireNextImageKHR(gpu_->device, swapchain_, UINT64_MAX, frame.acquired, VK_NULL_HANDLE, &imageIndex);
    }
    if (result == VK_ERROR_DEVICE_LOST)
    {
        gpu_->MarkLost("vkAcquireNextImageKHR");
        return nullptr;
    }
    if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
    {
        Log("graphics: Vulkan: no swapchain image (VkResult %d)", static_cast<int>(result));
        return nullptr;
    }
    const bool slot = picture && source_ == Source_::Slot;
    const Target target = {swapImages_[imageIndex], swapViews_[imageIndex], swapFormat_, swapExtent_.width, swapExtent_.height};
    VkCommandBuffer commands = frame.commands;
    bool ok = BeginCommands(fn, commands) && Draw(commands, frame, frameIndex, wf, picture, target) &&
              UseImage(commands, target.image, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, 0) &&
              fn.vkEndCommandBuffer(commands) == VK_SUCCESS;
    // (a frame that couldn't be drawn still gives the image back: the semaphore it was acquired with is waited for by an empty submit)
    VkSemaphoreSubmitInfo waits[2]{};
    u32 waitCount = 0;
    waits[waitCount].sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
    waits[waitCount].semaphore = frame.acquired;
    waits[waitCount].stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
    waitCount++;
    if (slot)
    {
        waits[waitCount].sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
        waits[waitCount].semaphore = shown_.copied;
        waits[waitCount].value = shown_.copiedValue;
        waits[waitCount].stageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
        waitCount++;
    }
    const u64 value = presentedValue_ + 1;
    VkSemaphoreSubmitInfo signals[2]{};
    signals[0].sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
    signals[0].semaphore = renderDone_[imageIndex];
    signals[0].stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    signals[1].sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
    signals[1].semaphore = gpu_->presented;
    signals[1].value = value;
    signals[1].stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    VkCommandBufferSubmitInfo commandInfo{};
    commandInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
    commandInfo.commandBuffer = commands;
    VkSubmitInfo2 submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
    submit.waitSemaphoreInfoCount = waitCount;
    submit.pWaitSemaphoreInfos = waits;
    submit.commandBufferInfoCount = ok ? 1 : 0;
    submit.pCommandBufferInfos = &commandInfo;
    submit.signalSemaphoreInfoCount = 2;
    submit.pSignalSemaphoreInfos = signals;
    if (!ok && !brokenLogged_)
    {
        Log("graphics: Vulkan: a window frame couldn't be recorded");
        brokenLogged_ = true;
    }
    if (!Submit(submit, frame.fence))
    {
        Log("graphics: Vulkan: a window frame couldn't be submitted");
        return nullptr;
    }
    frame.inFlight = true;
    presentedValue_ = value;
    VkPresentInfoKHR present{};
    present.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    present.waitSemaphoreCount = 1;
    present.pWaitSemaphores = &renderDone_[imageIndex];
    present.swapchainCount = 1;
    present.pSwapchains = &swapchain_;
    present.pImageIndices = &imageIndex;
    {
        std::lock_guard<std::mutex> lock(gpu_->queueLock);
        result = fn.vkQueuePresentKHR(gpu_->queue, &present);
    }
    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR)
    {
        // (shown, or about to be not: the next frame makes a swapchain of the window as it is)
        swapchainStale_ = true;
    }
    else if (result == VK_ERROR_DEVICE_LOST)
    {
        gpu_->MarkLost("vkQueuePresentKHR");
    }
    else if (result != VK_SUCCESS)
    {
        Log("graphics: Vulkan: presenting failed (VkResult %d)", static_cast<int>(result));
    }
    return slot ? reinterpret_cast<void*>(static_cast<uintptr_t>(value)) : nullptr;
}

bool VulkanPresenter::Capture(const WindowFrame& wf, bool picture, std::vector<u32>& pixels)
{
    if (gpu_ == nullptr || wf.width <= 0 || wf.height <= 0)
    {
        return false;
    }
    Functions& fn = gpu_->fn;
    const u32 width = static_cast<u32>(wf.width), height = static_cast<u32>(wf.height);
    if (!captureImage_.Valid() || captureImage_.width != width || captureImage_.height != height)
    {
        WaitFrames();
        resources_->FreeImage(&captureImage_);
        resources_->FreeBuffer(&captureBuffer_);
        if (!resources_->MakeImage(width, height, PictureFormat,
                                   VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, &captureImage_) ||
            !resources_->MakeBuffer(static_cast<VkDeviceSize>(width) * height * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT, MemoryUse::Readback,
                                    &captureBuffer_))
        {
            Log("graphics: Vulkan: no image for a capture of %ux%u", width, height);
            return false;
        }
    }
    u32 frameIndex = 0;
    Frame& frame = NextFrame(&frameIndex);
    const Target target = {captureImage_.image, captureImage_.view, captureImage_.format, width, height};
    VkCommandBuffer commands = frame.commands;
    bool ok = BeginCommands(fn, commands) && Draw(commands, frame, frameIndex, wf, picture, target) &&
              UseImage(commands, target.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT,
                       VK_ACCESS_2_TRANSFER_READ_BIT);
    if (ok)
    {
        VkBufferImageCopy copy{};
        copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        copy.imageExtent = {width, height, 1};
        fn.vkCmdCopyImageToBuffer(commands, target.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, captureBuffer_.buffer, 1, &copy);
        gpu_->Barriers().BufferToHost(commands, captureBuffer_.buffer);
        ok = fn.vkEndCommandBuffer(commands) == VK_SUCCESS;
    }
    if (!ok)
    {
        Log("graphics: Vulkan: a capture couldn't be recorded");
        return false;
    }
    VkSemaphoreSubmitInfo wait{};
    wait.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
    wait.semaphore = shown_.copied;
    wait.value = shown_.copiedValue;
    wait.stageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    const bool slot = picture && source_ == Source_::Slot;
    VkCommandBufferSubmitInfo commandInfo{};
    commandInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
    commandInfo.commandBuffer = commands;
    VkSubmitInfo2 submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
    submit.waitSemaphoreInfoCount = slot ? 1 : 0;
    submit.pWaitSemaphoreInfos = &wait;
    submit.commandBufferInfoCount = 1;
    submit.pCommandBufferInfos = &commandInfo;
    if (!Submit(submit, frame.fence))
    {
        return false;
    }
    frame.inFlight = true;
    WaitFrame(frame);
    pixels.resize(static_cast<size_t>(width) * height);
    std::memcpy(pixels.data(), captureBuffer_.mapped, pixels.size() * sizeof(u32));
    return true;
}
}

std::unique_ptr<Presenter> MakeVulkanPresenter() { return std::make_unique<VulkanPresenter>(); }
}
