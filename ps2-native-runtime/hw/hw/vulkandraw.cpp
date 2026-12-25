// The Vulkan device's draw and picture (vulkandevice.h, docs/vulkan.md, step V3): a batch of primitives drawn through the fragment
// shader pixel interlock, the PCRTC's circuits merged, and the picture read back.
//
// A batch is one draw. The fragment shader (shaders/vulkan/draw.frag, the software GS's ShadePixel as Metal's fragment shader has
// it) reads the pixel it draws and writes it back, and the blending path says how (vulkanblend.h): in the pixel interlock's
// critical section on storage images, or as colour attachments read as input attachments in rasterization order, or on storage
// images with no ordering (the feedback path: HwGs cuts the batch where primitives overlap), or reading a copy of the target
// (the copy path, the same cut). The vertexes are a storage buffer the vertex shader reads (draw.vert). Every draw's features are
// branches on its constants: one pipeline for each topology draws anything, made when the topology is first drawn.
//
// Barriers: every one goes through the barrier tracker (UseImage). A batch's target is in the GENERAL layout for the storage
// reads and writes (RENDERING_LOCAL_READ for the attachment path); the tracker puts a barrier between one batch's writes and the
// next batch's reads and writes of the same target (a write after a write is a hazard to it). The interlock and the attachment
// order overlapping primitives inside a batch; for the other two paths HwGs cuts the batch there (SplitsAtOverlap), so no two
// fragments of one draw touch a pixel and nothing else is needed inside one.
#include "vulkandevice.h"

#include "vulkanshaders.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <numeric>
#include <thread>
#include <unordered_set>

namespace NativeGraphics
{
namespace
{
constexpr VkFormat BlankColourFormat = VK_FORMAT_R8G8B8A8_UNORM;
constexpr VkFormat BlankWordFormat = VK_FORMAT_R32_UINT;
constexpr VkPipelineStageFlags2 FragmentStage = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
constexpr VkPipelineStageFlags2 ComputeStage = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
// A target used as colour attachment and input attachment by one draw (the attachment path)
constexpr VkPipelineStageFlags2 AttachmentStages = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
constexpr VkAccessFlags2 AttachmentAccess = VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT |
                                            VK_ACCESS_2_INPUT_ATTACHMENT_READ_BIT;

// The draw's constants (shaders/vulkan/draw.glsl, the same fields in the same order: std140, scalars one after another)
struct DrawUniforms
{
    f32 viewWidth;
    f32 viewHeight;
    f32 pointSize;
    u32 perPrimitive;
    u32 zmax;
    u32 topology;
    f32 texSizeX;
    f32 texSizeY;
    f32 texActualX;
    f32 texActualY;
    f32 texSnap;
    s32 targetScale;
    f32 lodK;
    f32 lodL;
    f32 lodMax;
    u32 ta0;
    u32 ta1;
    u32 aem;
    u32 fogR;
    u32 fogG;
    u32 fogB;
    u32 frameKind;
    u32 fbmsk;
    u32 frameWrite;
    u32 depthKind;
    u32 ztst;
    u32 zWrite;
    u32 alphaTest;
    u32 atst;
    u32 aref;
    u32 afail;
    u32 date;
    u32 datm;
    u32 blend;
    u32 blendA;
    u32 blendB;
    u32 blendC;
    u32 blendD;
    u32 blendFix;
    u32 pabe;
    u32 colclamp;
    u32 fba;
    u32 dither;
    u32 ditherScale;
    u32 levelCount;
    u32 magLinear;
    u32 mmin;
    u32 mxl;
    u32 textured;
    u32 tfx;
    u32 tcc;
    u32 fog;
    u32 uvMode;
    u32 texAlpha;
    u32 mipmap;
    u32 lodConst;
    u32 nativeTexel;
    u32 region;
    u32 gsSample;
    u32 nativeZtst;
    s32 dimx[16];
    s32 regionMode[4];
    s32 regionBounds[4];
};

static_assert(offsetof(DrawUniforms, dimx) == 240 && sizeof(DrawUniforms) == 336);
static_assert(sizeof(HwVertex) == 32 && offsetof(HwVertex, z) == 8 && offsetof(HwVertex, r) == 12 && offsetof(HwVertex, s) == 16,
              "draw.vert reads HwVertex as eight words");

// The features a specialised pipeline has compiled in: DrawUniforms fields that decide what the fragment shader does, in the order of
// draw.glsl's specialisation constants (constant_id 1 is the first; constant_id 0 says the pipeline is specialised)
constexpr u32 DrawUniforms::* SpecFields[] = {
    &DrawUniforms::textured,    &DrawUniforms::tfx,       &DrawUniforms::tcc,        &DrawUniforms::fog,       &DrawUniforms::uvMode,
    &DrawUniforms::texAlpha,    &DrawUniforms::mipmap,    &DrawUniforms::lodConst,   &DrawUniforms::nativeTexel,
    &DrawUniforms::region,      &DrawUniforms::gsSample,  &DrawUniforms::dither,     &DrawUniforms::frameKind, &DrawUniforms::frameWrite,
    &DrawUniforms::depthKind,   &DrawUniforms::ztst,      &DrawUniforms::zWrite,     &DrawUniforms::nativeZtst, &DrawUniforms::alphaTest,
    &DrawUniforms::atst,        &DrawUniforms::afail,     &DrawUniforms::date,       &DrawUniforms::datm,      &DrawUniforms::blend,
    &DrawUniforms::blendA,      &DrawUniforms::blendB,    &DrawUniforms::blendC,     &DrawUniforms::blendD,    &DrawUniforms::pabe,
    &DrawUniforms::colclamp,    &DrawUniforms::fba,       &DrawUniforms::magLinear,  &DrawUniforms::mmin,      &DrawUniforms::mxl,
    &DrawUniforms::levelCount,
};
constexpr u32 SpecCount = static_cast<u32>(std::size(SpecFields));
static_assert(SpecCount == 35, "draw.glsl has 35 specialisation constants after kSpecialised");
// The most specialised pipelines kept (a scene's features are far fewer; past this the general pipeline draws)
constexpr size_t MaxSpecialised = 1024;

// A specialised pipeline's identity: the topology, whether it has the depth target (the attachment path), the constants
struct DrawKey
{
    u32 topology = 0;
    u32 withDepth = 0;
    u32 values[SpecCount] = {};
    bool operator==(const DrawKey& other) const { return std::memcmp(this, &other, sizeof(DrawKey)) == 0; }
};

struct DrawKeyHash
{
    size_t operator()(const DrawKey& key) const
    {
        // FNV-1a over the words
        u64 hash = 1469598103934665603ull;
        const u32* words = reinterpret_cast<const u32*>(&key);
        for (size_t i = 0; i < sizeof(DrawKey) / sizeof(u32); i++)
        {
            hash = (hash ^ words[i]) * 1099511628211ull;
        }
        return static_cast<size_t>(hash);
    }
};

// merge_circuits.comp's parameters (std140, scalars one after another)
struct CircuitParams
{
    u32 enabled1;
    f32 place1[4];
    f32 corner1[2];
    u32 enabled2;
    f32 place2[4];
    f32 corner2[2];
    f32 alp;
    u32 ownAlpha;
    f32 background[3];
    u32 padding;
};

static_assert(sizeof(CircuitParams) == 80);

u32 GroupsOf(u32 count, u32 groupSize) { return (count + groupSize - 1) / groupSize; }
}

// The specialised pipelines: those made (read by the render thread only), those asked for, and the compile thread's queue
struct VulkanDevice::DrawPipelines
{
    std::unordered_map<DrawKey, VkPipeline, DrawKeyHash> ready;
    std::unordered_set<DrawKey, DrawKeyHash> asked;
    std::mutex lock;
    std::condition_variable wake;
    std::condition_variable idle;
    std::deque<DrawKey> jobs;
    std::vector<std::pair<DrawKey, VkPipeline>> done;
    std::atomic<bool> anyDone{false};
    u32 busy = 0;
    bool quit = false;
    std::thread worker;
};

// ---- Start and end

// The draw's descriptor layout, shaders and blank images (nothing when the GPU can't draw: ReadsDestination says so)
bool VulkanDevice::MakeDraw()
{
    if (!drawReady_)
    {
        return true;
    }

    // Set 0: the draw's constants (both stages, at a dynamic offset) and the staging buffer the vertexes are in (vertex: a draw reads
    // from its first vertex on, vkCmdDraw's firstVertex), so the same set serves every draw that binds the same images and the same
    // staging buffer; the texture, its sampler, a copy of the depth target
    // and the colour and depth targets (fragment): storage images, or input attachments for the attachment path. The copy path
    // adds a copy of the colour target as binding 7
    struct Entry
    {
        VkDescriptorType type;
        VkShaderStageFlags stages;
    };
    const VkDescriptorType targetType = blendPath_ == BlendPath::RasterizationOrder ? VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT
                                                                                   : VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    const Entry entries[] = {
        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT},
        {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_SHADER_STAGE_VERTEX_BIT},
        {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, VK_SHADER_STAGE_FRAGMENT_BIT},
        {VK_DESCRIPTOR_TYPE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT},
        {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, VK_SHADER_STAGE_FRAGMENT_BIT},
        {targetType, VK_SHADER_STAGE_FRAGMENT_BIT},
        {targetType, VK_SHADER_STAGE_FRAGMENT_BIT},
        {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, VK_SHADER_STAGE_FRAGMENT_BIT},
    };
    const u32 bindingCount = blendPath_ == BlendPath::CopyOfTarget ? 8 : 7;
    VkDescriptorSetLayoutBinding bindings[std::size(entries)] = {};
    for (u32 i = 0; i < bindingCount; i++)
    {
        bindings[i].binding = i;
        bindings[i].descriptorType = entries[i].type;
        bindings[i].descriptorCount = 1;
        bindings[i].stageFlags = entries[i].stages;
    }
    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = bindingCount;
    layoutInfo.pBindings = bindings;
    if (!Check(fn_.vkCreateDescriptorSetLayout(device_, &layoutInfo, nullptr, &drawLayout_), "vkCreateDescriptorSetLayout"))
    {
        return false;
    }
    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 1;
    pipelineLayoutInfo.pSetLayouts = &drawLayout_;
    if (!Check(fn_.vkCreatePipelineLayout(device_, &pipelineLayoutInfo, nullptr, &drawPipelineLayout_), "vkCreatePipelineLayout"))
    {
        return false;
    }

    // The fragment shader of the path; the attachment path's has two (with the depth target and without)
    const char* fragmentName = blendPath_ == BlendPath::PixelInterlock ? "draw_frag_interlock"
                               : blendPath_ == BlendPath::RasterizationOrder ? "draw_frag_attach"
                               : blendPath_ == BlendPath::Feedback ? "draw_frag_storage"
                                                                   : "draw_frag_copy";
    const char* names[3] = {"draw_vert", fragmentName, "draw_frag_attach_depth"};
    VkShaderModule* modules[3] = {&drawVertex_, &drawFragment_[0], &drawFragment_[1]};
    for (u32 i = 0; i < (blendPath_ == BlendPath::RasterizationOrder ? 3u : 2u); i++)
    {
        const Vk::ShaderBlob* blob = Vk::FindShader(names[i]);
        if (blob == nullptr)
        {
            std::fprintf(stderr, "graphics: Vulkan: the shader %s isn't in this build\n", names[i]);
            return false;
        }
        VkShaderModuleCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        info.codeSize = blob->count * sizeof(u32);
        info.pCode = blob->words;
        if (!Check(fn_.vkCreateShaderModule(device_, &info, nullptr, modules[i]), "vkCreateShaderModule"))
        {
            return false;
        }
    }

    // The general pipelines now (from the pipeline cache when the last run left one), so no draw ever waits for one; and the thread
    // that makes the specialised ones (PS2_VULKAN_SPECIALISE: off, sync, or the default background)
    pipelineCache_ = gpu_->pipelineCache;
    const char* lose = std::getenv("PS2_VULKAN_LOSE_AFTER");
    loseAfter_ = lose != nullptr ? std::strtoull(lose, nullptr, 10) : 0;
    const char* every = std::getenv("PS2_VULKAN_COUNTS");
    countsEvery_ = every != nullptr ? static_cast<u32>(std::strtoul(every, nullptr, 10)) : 0;
    const char* reuse = std::getenv("PS2_VULKAN_REUSE");
    reuse_ = reuse == nullptr || std::strcmp(reuse, "off") != 0;
    const char* mode = std::getenv("PS2_VULKAN_SPECIALISE");
    if (mode == nullptr || mode[0] == '\0' || std::strcmp(mode, "background") == 0)
    {
        specialise_ = Specialise::Background;
    }
    else if (std::strcmp(mode, "sync") == 0)
    {
        specialise_ = Specialise::Sync;
    }
    else if (std::strcmp(mode, "off") == 0)
    {
        specialise_ = Specialise::Off;
    }
    else
    {
        std::fprintf(stderr, "graphics: Vulkan: PS2_VULKAN_SPECIALISE=%s is not off, sync or background: background\n", mode);
    }
    for (u32 topology = 0; topology < 2; topology++)
    {
        for (u32 depthIndex = 0; depthIndex < (blendPath_ == BlendPath::RasterizationOrder ? 2u : 1u); depthIndex++)
        {
            drawPipelines_[topology][depthIndex] = BuildDrawPipeline(topology, depthIndex != 0, nullptr);
            if (drawPipelines_[topology][depthIndex] == VK_NULL_HANDLE)
            {
                return false;
            }
        }
    }
    pipelines_ = std::make_shared<DrawPipelines>();
    if (specialise_ == Specialise::Background)
    {
        DrawPipelines* set = pipelines_.get();
        set->worker = std::thread([this, set] {
            for (;;)
            {
                DrawKey job;
                {
                    std::unique_lock<std::mutex> lock(set->lock);
                    set->wake.wait(lock, [&] { return set->quit || !set->jobs.empty(); });
                    if (set->quit)
                    {
                        return;
                    }
                    job = set->jobs.front();
                    set->jobs.pop_front();
                    set->busy++;
                }
                const VkPipeline made = BuildDrawPipeline(job.topology, job.withDepth != 0, job.values);
                {
                    std::lock_guard<std::mutex> lock(set->lock);
                    set->done.emplace_back(job, made);
                    set->anyDone = true;
                    set->busy--;
                }
                set->idle.notify_all();
                bool quiet = false;
                {
                    std::lock_guard<std::mutex> lock(set->lock);
                    quiet = set->jobs.empty();
                }
                if (quiet)
                {
                    // (what the cache gained from the pipelines just made is kept for the next start)
                    gpu_->SavePipelineCache();
                }
            }
        });
    }
    // The cache now holds the general pipelines: a first run writes it before anything can stop it
    gpu_->SavePipelineCache();
    std::fprintf(stderr, "graphics: Vulkan: draw pipelines: specialised ones are made %s\n",
                 specialise_ == Specialise::Off ? "never (PS2_VULKAN_SPECIALISE=off)"
                 : specialise_ == Specialise::Sync ? "when a draw first needs them, waited for (PS2_VULKAN_SPECIALISE=sync)"
                                                    : "on a background thread (the general pipeline draws until each is ready)");

    // The images a draw binds where it has none: a texture, a depth copy and a depth target (all zero). Cleared once, now
    struct Blank
    {
        TextureId* id;
        VkFormat format;
        VkImageUsageFlags usage;
    };
    const Blank blanks[] = {
        {&blank_, BlankColourFormat, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT},
        {&blankWords_, BlankWordFormat, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT},
        {&blankDepth_, BlankWordFormat, VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT},
    };
    for (const Blank& blank : blanks)
    {
        if (!MakeImageObject(1, 1, 1, blank.format, blank.usage, false, blank.format == BlankWordFormat, blank.id))
        {
            return false;
        }
        const Image* image = ImageOf(*blank.id);
        if (!UseImage(*image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_CLEAR_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT))
        {
            return false;
        }
        VkClearColorValue zero{};
        const VkImageSubresourceRange range{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        fn_.vkCmdClearColorImage(slots_[recording_].commands, image->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &zero, 1, &range);
    }
    return Submit();
}

void VulkanDevice::DestroyDraw()
{
    StopPipelineThread();
    pipelines_.reset();
    for (auto& sampler : samplers_)
    {
        fn_.vkDestroySampler(device_, sampler.second, nullptr);
    }
    samplers_.clear();
    for (auto& row : drawPipelines_)
    {
        for (VkPipeline& pipeline : row)
        {
            if (pipeline != VK_NULL_HANDLE)
            {
                fn_.vkDestroyPipeline(device_, pipeline, nullptr);
                pipeline = VK_NULL_HANDLE;
            }
        }
    }
    for (VkShaderModule* module : {&drawVertex_, &drawFragment_[0], &drawFragment_[1]})
    {
        if (*module != VK_NULL_HANDLE)
        {
            fn_.vkDestroyShaderModule(device_, *module, nullptr);
            *module = VK_NULL_HANDLE;
        }
    }
    if (drawPipelineLayout_ != VK_NULL_HANDLE)
    {
        fn_.vkDestroyPipelineLayout(device_, drawPipelineLayout_, nullptr);
        drawPipelineLayout_ = VK_NULL_HANDLE;
    }
    if (drawLayout_ != VK_NULL_HANDLE)
    {
        fn_.vkDestroyDescriptorSetLayout(device_, drawLayout_, nullptr);
        drawLayout_ = VK_NULL_HANDLE;
    }
    for (TextureId* id : {&blank_, &blankWords_, &blankDepth_, &merged_})
    {
        FreeImage(*id);
        *id = 0;
    }
}

// ---- Samplers and pipelines

// The sampler a batch's filters and wrap modes need (made once: the same packing as Metal's)
VkSampler VulkanDevice::SamplerFor(const BatchKey& key)
{
    const u32 id = static_cast<u32>(key.minFilter) | static_cast<u32>(key.magFilter) << 4 | key.clampS << 8 | key.clampT << 9 |
                   std::min<u32>(key.maxLevel, 15) << 16;
    auto found = samplers_.find(id);
    if (found != samplers_.end())
    {
        return found->second;
    }

    const bool minLinear = key.minFilter == Filter::Linear || key.minFilter == Filter::LinearMipNearest ||
                           key.minFilter == Filter::LinearMipLinear;
    const bool mipmapped = key.minFilter >= Filter::NearestMipNearest;
    VkSamplerCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    info.minFilter = minLinear ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
    info.magFilter = key.magFilter == Filter::Linear ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
    info.mipmapMode = key.minFilter == Filter::NearestMipLinear || key.minFilter == Filter::LinearMipLinear ? VK_SAMPLER_MIPMAP_MODE_LINEAR
                                                                                                          : VK_SAMPLER_MIPMAP_MODE_NEAREST;
    info.addressModeU = key.clampS ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE : VK_SAMPLER_ADDRESS_MODE_REPEAT;
    info.addressModeV = key.clampT ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE : VK_SAMPLER_ADDRESS_MODE_REPEAT;
    info.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    info.minLod = 0.0f;
    info.maxLod = mipmapped ? static_cast<f32>(key.maxLevel) : 0.0f;
    info.borderColor = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK;
    VkSampler sampler = VK_NULL_HANDLE;
    if (!Check(fn_.vkCreateSampler(device_, &info, nullptr, &sampler), "vkCreateSampler"))
    {
        return VK_NULL_HANDLE;
    }
    samplers_[id] = sampler;
    return sampler;
}

// A draw pipeline made (a point is drawn as two triangles): the general one (specialisation null: every feature the shader's branch on
// the draw's constants), or one with the draw's features given as the specialisation constants (SpecCount values), which the driver
// compiles in. Made with the gpu's pipeline cache. Called on the render thread (the general ones, at start) and on the compile thread
VkPipeline VulkanDevice::BuildDrawPipeline(u32 topologyIndex, bool withDepth, const u32* specialisation)
{
    const bool attachment = blendPath_ == BlendPath::RasterizationOrder;
    const u32 depthIndex = attachment && withDepth ? 1 : 0;
    withDepth = attachment && withDepth;
    const auto started = std::chrono::steady_clock::now();

    VkPipelineShaderStageCreateInfo stages[2] = {};
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = drawVertex_;
    stages[0].pName = "main";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = drawFragment_[depthIndex];
    VkSpecializationMapEntry entries[SpecCount + 1];
    u32 values[SpecCount + 1];
    VkSpecializationInfo specialisationInfo{};
    if (specialisation != nullptr)
    {
        // constant_id 0 (kSpecialised) is 1, then the draw's features in SpecFields' order
        values[0] = 1;
        for (u32 i = 0; i < SpecCount; i++)
        {
            values[i + 1] = specialisation[i];
        }
        for (u32 i = 0; i <= SpecCount; i++)
        {
            entries[i] = {i, i * static_cast<u32>(sizeof(u32)), sizeof(u32)};
        }
        specialisationInfo.mapEntryCount = SpecCount + 1;
        specialisationInfo.pMapEntries = entries;
        specialisationInfo.dataSize = sizeof(values);
        specialisationInfo.pData = values;
        stages[1].pSpecializationInfo = &specialisationInfo;
    }
    stages[1].pName = "main";

    VkPipelineVertexInputStateCreateInfo vertexInput{};
    vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    VkPipelineInputAssemblyStateCreateInfo assembly{};
    assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    assembly.topology = topologyIndex == 1 ? VK_PRIMITIVE_TOPOLOGY_LINE_LIST : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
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
    VkPipelineColorBlendStateCreateInfo blend{};
    blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    // The attachment path: the colour (and depth) target are attachments the shader also reads as input attachments (locations and
    // input indexes 0 and 1), and the pipeline asks for the attachment accesses in rasterization order. Blending is the
    // shader's: the fixed function writes the outputs as they are
    VkPipelineColorBlendAttachmentState attachmentStates[2] = {};
    attachmentStates[0].colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    attachmentStates[1] = attachmentStates[0];
    const u32 attachmentCount = withDepth ? 2 : 1;
    const VkFormat attachmentFormats[2] = {VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R32_UINT};
    const u32 attachmentIndexes[2] = {0, 1};
    if (attachment)
    {
        blend.flags = VK_PIPELINE_COLOR_BLEND_STATE_CREATE_RASTERIZATION_ORDER_ATTACHMENT_ACCESS_BIT_EXT;
        blend.attachmentCount = attachmentCount;
        blend.pAttachments = attachmentStates;
    }
    const VkDynamicState dynamic[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamicState{};
    dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamicState.dynamicStateCount = 2;
    dynamicState.pDynamicStates = dynamic;
    // No attachments: the targets are written as storage images (the attachment path: one or two colour attachments)
    VkRenderingInputAttachmentIndexInfo inputIndexes{};
    inputIndexes.sType = VK_STRUCTURE_TYPE_RENDERING_INPUT_ATTACHMENT_INDEX_INFO;
    inputIndexes.colorAttachmentCount = attachmentCount;
    inputIndexes.pColorAttachmentInputIndices = attachmentIndexes;
    VkRenderingAttachmentLocationInfo locations{};
    locations.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_LOCATION_INFO;
    locations.colorAttachmentCount = attachmentCount;
    locations.pColorAttachmentLocations = attachmentIndexes;
    inputIndexes.pNext = &locations;
    VkPipelineRenderingCreateInfo rendering{};
    rendering.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    if (attachment)
    {
        rendering.pNext = &inputIndexes;
        rendering.colorAttachmentCount = attachmentCount;
        rendering.pColorAttachmentFormats = attachmentFormats;
    }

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
    info.layout = drawPipelineLayout_;
    VkPipeline pipeline = VK_NULL_HANDLE;
    if (!Check(fn_.vkCreateGraphicsPipelines(device_, pipelineCache_, 1, &info, nullptr, &pipeline), "vkCreateGraphicsPipelines"))
    {
        return VK_NULL_HANDLE;
    }
    pipelinesBuilt_++;
    if (specialisation != nullptr)
    {
        pipelinesSpecialised_++;
    }
    pipelineMicroseconds_ += static_cast<u64>(
        std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - started).count());
    return pipeline;
}

// The general pipeline for a topology, made when the draw was made
VkPipeline VulkanDevice::PipelineFor(Topology topology, bool withDepth)
{
    const u32 index = topology == Topology::Lines ? 1 : 0;
    const u32 depthIndex = blendPath_ == BlendPath::RasterizationOrder && withDepth ? 1 : 0;
    return drawPipelines_[index][depthIndex];
}

// The specialised pipeline for this draw's features when it has been made; else the general one, and the specialised one is made (on
// the compile thread, or here and now in the synchronous mode the tests use). The draw never waits for the compile thread
VkPipeline VulkanDevice::SpecialisedPipeline(u32 topologyIndex, bool withDepth, const u32* specialisation, VkPipeline general)
{
    DrawPipelines& set = *pipelines_;
    if (set.anyDone.load())
    {
        std::lock_guard<std::mutex> lock(set.lock);
        for (auto& made : set.done)
        {
            if (made.second != VK_NULL_HANDLE)
            {
                set.ready[made.first] = made.second;
            }
        }
        set.done.clear();
        set.anyDone = false;
    }

    DrawKey key;
    key.topology = topologyIndex;
    key.withDepth = blendPath_ == BlendPath::RasterizationOrder && withDepth ? 1 : 0;
    std::memcpy(key.values, specialisation, sizeof(key.values));
    const auto found = set.ready.find(key);
    if (found != set.ready.end())
    {
        counts_.drawsSpecialised++;
        return found->second;
    }
    if (set.asked.find(key) == set.asked.end() && set.asked.size() < MaxSpecialised)
    {
        set.asked.insert(key);
        if (specialise_ == Specialise::Sync)
        {
            const VkPipeline made = BuildDrawPipeline(topologyIndex, withDepth, specialisation);
            if (made != VK_NULL_HANDLE)
            {
                set.ready[key] = made;
                counts_.drawsSpecialised++;
                return made;
            }
        }
        else
        {
            {
                std::lock_guard<std::mutex> lock(set.lock);
                set.jobs.push_back(key);
            }
            set.wake.notify_one();
        }
    }
    counts_.drawsWaitingForPipeline++;
    return general;
}

// The compile thread ends (the jobs not yet started are dropped) and what it made but the draw never took is destroyed
void VulkanDevice::StopPipelineThread()
{
    if (pipelines_ == nullptr)
    {
        return;
    }
    DrawPipelines& set = *pipelines_;
    {
        std::lock_guard<std::mutex> lock(set.lock);
        set.quit = true;
        set.jobs.clear();
    }
    set.wake.notify_all();
    if (set.worker.joinable())
    {
        set.worker.join();
    }
    for (auto& made : set.done)
    {
        if (made.second != VK_NULL_HANDLE)
        {
            fn_.vkDestroyPipeline(device_, made.second, nullptr);
        }
    }
    set.done.clear();
    for (auto& entry : set.ready)
    {
        fn_.vkDestroyPipeline(device_, entry.second, nullptr);
    }
    set.ready.clear();
    set.asked.clear();
}

void VulkanDevice::WaitForPipelines()
{
    if (pipelines_ == nullptr || specialise_ != Specialise::Background)
    {
        return;
    }
    DrawPipelines& set = *pipelines_;
    std::unique_lock<std::mutex> lock(set.lock);
    set.idle.wait(lock, [&] { return set.jobs.empty() && set.busy == 0; });
}

VulkanCounts VulkanDevice::Counts() const
{
    VulkanCounts counts = counts_;
    counts.draws = draws_;
    counts.submits = serial_;
    if (barriers_ != nullptr)
    {
        counts.barrierCommands = barriers_->Recorded();
        counts.barriers = barriers_->RecordedBarriers();
    }
    counts.pipelinesBuilt = pipelinesBuilt_.load();
    counts.pipelinesSpecialised = pipelinesSpecialised_.load();
    counts.pipelineMicroseconds = pipelineMicroseconds_.load();
    return counts;
}

// ---- The draw

void VulkanDevice::DrawBatch(const BatchKey& k, const std::vector<HwVertex>& vertexes, const std::vector<BatchShape>&)
{
    OperationScope scope(*this);
    if (!drawReady_)
    {
        Refused("DrawBatch on a GPU that has no way to read the destination in the shader");
        return;
    }
    if (k.colour == nullptr)
    {
        Refused("DrawBatch with no colour target");
        return;
    }
    if (vertexes.empty())
    {
        return;
    }
    const Image* colour = ImageOf(k.colour->texture);
    const Image* depth = k.depth != nullptr ? ImageOf(k.depth->texture) : nullptr;
    const Image* texture = k.texture != 0 ? ImageOf(k.texture) : ImageOf(blank_);
    if (colour == nullptr || (k.depth != nullptr && depth == nullptr) || texture == nullptr || colour->depth ||
        (depth != nullptr && !depth->depth))
    {
        Refused("DrawBatch with a target or a texture the device doesn't have");
        return;
    }
    if (texture == colour || texture == depth)
    {
        Refused("DrawBatch reading the target it draws into (a copy of it is what a draw reads)");
        return;
    }

    const u32 n = k.colour->scale;
    const u32 width = colour->width;
    const u32 height = colour->height;
    // The scissor at the scale, inside the target
    const s32 left = std::clamp(k.scissor[0] * static_cast<s32>(n), 0, static_cast<s32>(width));
    const s32 top = std::clamp(k.scissor[1] * static_cast<s32>(n), 0, static_cast<s32>(height));
    const s32 right = std::clamp((k.scissor[2] + 1) * static_cast<s32>(n), 0, static_cast<s32>(width));
    const s32 bottom = std::clamp((k.scissor[3] + 1) * static_cast<s32>(n), 0, static_cast<s32>(height));
    if (right <= left || bottom <= top)
    {
        return;
    }

    // The depth as the batch begins, for the test at the GS's sample point (the copy path reads the destination's depth from it
    // too), and the colour as the batch begins (the copy path's destination)
    const Image* depthCopy = ImageOf(blankWords_);
    const Image* colourCopy = nullptr;
    const bool copyPath = blendPath_ == BlendPath::CopyOfTarget;
    const bool attachmentPath = blendPath_ == BlendPath::RasterizationOrder;
    const bool nativeDepth = (k.program & BitNativeDepth) && k.depth != nullptr;
    if (nativeDepth || (copyPath && k.depth != nullptr))
    {
        const TextureId copy = CopyTarget(*k.depth);
        depthCopy = ImageOf(copy);
        if (depthCopy == nullptr)
        {
            Refused("DrawBatch's copy of the depth target");
            return;
        }
    }
    if (copyPath)
    {
        colourCopy = ImageOf(CopyTarget(*k.colour));
        if (colourCopy == nullptr)
        {
            Refused("DrawBatch's copy of the colour target");
            return;
        }
    }

    DrawUniforms u = {};
    u.viewWidth = static_cast<f32>(width);
    u.viewHeight = static_cast<f32>(height);
    u.pointSize = static_cast<f32>(n);
    u.perPrimitive = k.primitive == Topology::Triangles ? 3 : k.primitive == Topology::Lines ? 2 : 1;
    u.zmax = k.exact.zmax;
    u.topology = k.primitive == Topology::Triangles ? 0 : k.primitive == Topology::Lines ? 1 : 2;
    u.texSizeX = k.gsTexWidth;
    u.texSizeY = k.gsTexHeight;
    u.texActualX = k.texWidth;
    u.texActualY = k.texHeight;
    u.texSnap = static_cast<f32>(k.texSnap);
    u.targetScale = static_cast<s32>(n);
    u.lodK = k.lodK;
    u.lodL = std::exp2(static_cast<f32>(k.lodL));
    u.lodMax = static_cast<f32>(k.mxl);
    u.ta0 = k.ta0;
    u.ta1 = k.ta1;
    u.aem = k.aem;
    u.fogR = k.fogColour & 0xFF;
    u.fogG = (k.fogColour >> 8) & 0xFF;
    u.fogB = (k.fogColour >> 16) & 0xFF;
    const BatchKey::Exact& e = k.exact;
    u.frameKind = e.frameKind;
    u.fbmsk = e.fbmsk;
    u.frameWrite = e.frameWrite;
    u.depthKind = k.depth != nullptr ? e.depthKind : 0;
    u.ztst = e.ztst;
    u.zWrite = k.depth != nullptr ? e.zWrite : 0;
    u.alphaTest = e.alphaTest;
    u.atst = e.atst;
    u.aref = e.aref;
    u.afail = e.afail;
    u.date = e.date;
    u.datm = e.datm;
    u.blend = e.blend;
    u.blendA = e.blendA;
    u.blendB = e.blendB;
    u.blendC = e.blendC;
    u.blendD = e.blendD;
    u.blendFix = e.blendFix;
    u.pabe = e.pabe;
    u.colclamp = e.colclamp;
    u.fba = e.fba;
    u.dither = (k.program & BitDither) ? 1 : 0;
    u.ditherScale = k.ditherScale != 0 ? k.ditherScale : 1;
    u.levelCount = e.levelCount;
    u.magLinear = e.magLinear;
    u.mmin = e.mmin;
    u.mxl = e.mxl;
    u.textured = (k.program & BitTextured) ? 1 : 0;
    u.tfx = (k.program >> BitTfxShift) & 3;
    u.tcc = (k.program & BitTcc) ? 1 : 0;
    u.fog = (k.program & BitFog) ? 1 : 0;
    u.uvMode = (k.program & BitUv) ? 1 : 0;
    u.texAlpha = (k.program >> BitTexAlphaShift) & 3;
    u.mipmap = (k.program & BitMipmap) ? 1 : 0;
    u.lodConst = (k.program & BitLodConstant) ? 1 : 0;
    u.nativeTexel = (k.program & BitNativeTexel) ? 1 : 0;
    u.region = (k.program & BitRegion) ? 1 : 0;
    u.gsSample = u.textured != 0 && e.gsSample != 0 ? 1 : 0;
    u.nativeZtst = nativeDepth ? k.nativeDepthTest : 0;
    for (u32 i = 0; i < 16; i++)
    {
        const s32 value = static_cast<s32>((k.dimx >> (i * 4)) & 7);
        u.dimx[i] = value & 4 ? value - 8 : value;
    }
    for (u32 i = 0; i < 4; i++)
    {
        u.regionMode[i] = static_cast<s32>(k.regionMode[i]);
        u.regionBounds[i] = static_cast<s32>(k.regionBounds[i]);
    }

    // The pipeline: the draw's features compiled in when that pipeline has been made, else the general one (a specialised one is
    // being made). The same features give the same pipeline whatever the path, topology and depth target say
    const VkSampler sampler = SamplerFor(k);
    VkPipeline pipeline = PipelineFor(k.primitive, k.depth != nullptr);
    if (sampler == VK_NULL_HANDLE || pipeline == VK_NULL_HANDLE)
    {
        Refused("DrawBatch's sampler or pipeline couldn't be made");
        return;
    }
    if (specialise_ != Specialise::Off && pipelines_ != nullptr)
    {
        u32 values[SpecCount];
        for (u32 i = 0; i < SpecCount; i++)
        {
            values[i] = u.*SpecFields[i];
        }
        pipeline = SpecialisedPipeline(k.primitive == Topology::Lines ? 1 : 0, k.depth != nullptr, values, pipeline);
    }

    // The staged vertexes and constants (the constants of the draw before, when they are the same), and the barriers every image
    // this draw uses needs, in one command (before the rendering begins)
    Staged vertexData;
    Staged uniform;
    const Image* blankDepth = ImageOf(blankDepth_);
    constexpr VkAccessFlags2 StorageAccess = VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
    // The targets' layout and access: storage images, or (the attachment path) attachments that are also input attachments
    const VkImageLayout targetLayout = attachmentPath ? VK_IMAGE_LAYOUT_RENDERING_LOCAL_READ : VK_IMAGE_LAYOUT_GENERAL;
    const VkPipelineStageFlags2 targetStages = attachmentPath ? AttachmentStages : FragmentStage;
    const VkAccessFlags2 targetAccess = attachmentPath ? AttachmentAccess : StorageAccess;
    // The vertexes start at a multiple of six vertexes (a multiple of the staging alignment too): the draw's first vertex is then a
    // whole number of triangles, lines and points (a point is six), and the vertex shader's grouping of the vertexes of a primitive,
    // which counts from vertex 0, stays right
    const VkDeviceSize vertexAlignment = std::lcm<VkDeviceSize>(stagingAlignment_, 6 * sizeof(HwVertex));
    if (!Stage(vertexes.data(), vertexes.size() * sizeof(HwVertex), &vertexData, vertexAlignment))
    {
        return;
    }
    if (vertexData.offset + vertexes.size() * sizeof(HwVertex) > maxStorageRange_)
    {
        Refused("DrawBatch's vertexes lie past what a storage buffer descriptor can cover");
        return;
    }
    Slot& slot = slots_[recording_];
    const std::string uniformBytes(reinterpret_cast<const char*>(&u), sizeof(u));
    if (reuse_ && slot.lastUniformBuffer != VK_NULL_HANDLE && slot.lastUniformBuffer == slot.staging.buffer && slot.lastUniform == uniformBytes)
    {
        // (the draw before's constants, still in this staging buffer)
        uniform.buffer = slot.lastUniformBuffer;
        uniform.offset = slot.lastUniformOffset;
        counts_.bytesNotStaged += sizeof(u);
    }
    else
    {
        if (!Stage(&u, sizeof(u), &uniform))
        {
            return;
        }
        slot.lastUniformBuffer = uniform.buffer;
        slot.lastUniformOffset = uniform.offset;
        slot.lastUniform = uniformBytes;
    }
    Vk::BarrierTracker::Request requests[6];
    u32 requestCount = 0;
    requests[requestCount++] = {texture->image, {VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, FragmentStage, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT}};
    if (depthCopy != texture)
    {
        requests[requestCount++] = {depthCopy->image, {VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, FragmentStage, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT}};
    }
    if (colourCopy != nullptr && colourCopy != texture && colourCopy != depthCopy)
    {
        requests[requestCount++] = {colourCopy->image, {VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, FragmentStage, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT}};
    }
    requests[requestCount++] = {colour->image, {targetLayout, targetStages, targetAccess}};
    if (depth != nullptr)
    {
        requests[requestCount++] = {depth->image, {targetLayout, targetStages, targetAccess}};
    }
    else if (!attachmentPath)
    {
        // (the blank depth target the storage paths bind where the batch has none: read only)
        requests[requestCount++] = {blankDepth->image, {targetLayout, targetStages, VK_ACCESS_2_SHADER_STORAGE_READ_BIT}};
    }
    slot.operations++;
    if (!barriers_->UseMany(slot.commands, requests, requestCount))
    {
        return;
    }

    // The descriptor set: one for each combination of images and staging buffers, made by the first draw that has it and shared by
    // the draws after it (their constants and vertexes are at dynamic offsets)
    const Image* depthBound = depth != nullptr ? depth : blankDepth;
    const VkImageView colourView = colour->levelViews[0];
    const VkImageView depthView = depthBound->levelViews.empty() ? depthBound->view : depthBound->levelViews[0];
    const VkImageView colourCopyView = colourCopy != nullptr ? colourCopy->view : VK_NULL_HANDLE;
    const void* identity[8] = {uniform.buffer, vertexData.buffer, texture->view, sampler, depthCopy->view, colourView, depthView, colourCopyView};
    const std::string setKey(reinterpret_cast<const char*>(identity), sizeof(identity));
    VkDescriptorSet set = VK_NULL_HANDLE;
    const auto cached = reuse_ ? slot.drawSets.find(setKey) : slot.drawSets.end();
    if (cached != slot.drawSets.end())
    {
        set = cached->second;
        counts_.descriptorSetsReused++;
    }
    else
    {
        if (!AllocateSet(drawLayout_, &set))
        {
            return;
        }
        slot.drawSets[setKey] = set;
        const VkDescriptorBufferInfo uniformInfo = {uniform.buffer, 0, sizeof(DrawUniforms)};
        const VkDescriptorBufferInfo vertexInfo = {vertexData.buffer, 0, std::min(vertexData.bufferSize, maxStorageRange_)};
        const VkDescriptorImageInfo textureInfo = {VK_NULL_HANDLE, texture->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        const VkDescriptorImageInfo samplerInfo = {sampler, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED};
        const VkDescriptorImageInfo depthCopyInfo = {VK_NULL_HANDLE, depthCopy->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        const VkDescriptorImageInfo colourInfo = {VK_NULL_HANDLE, colourView, targetLayout};
        const VkDescriptorImageInfo depthInfo = {VK_NULL_HANDLE, depthView, targetLayout};
        const VkDescriptorImageInfo colourCopyInfo = {VK_NULL_HANDLE, colourCopyView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        // The attachment path has no depth input where the batch has no depth target (its shader has no binding 6)
        const u32 writeCount = copyPath ? 8 : (attachmentPath && depth == nullptr) ? 6 : 7;
        const VkDescriptorType targetType = attachmentPath ? VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT : VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
        VkWriteDescriptorSet writes[8] = {};
        for (u32 i = 0; i < 8; i++)
        {
            writes[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[i].dstSet = set;
            writes[i].dstBinding = i;
            writes[i].descriptorCount = 1;
        }
        writes[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
        writes[0].pBufferInfo = &uniformInfo;
        writes[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        writes[1].pBufferInfo = &vertexInfo;
        writes[2].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
        writes[2].pImageInfo = &textureInfo;
        writes[3].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
        writes[3].pImageInfo = &samplerInfo;
        writes[4].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
        writes[4].pImageInfo = &depthCopyInfo;
        writes[5].descriptorType = targetType;
        writes[5].pImageInfo = &colourInfo;
        writes[6].descriptorType = targetType;
        writes[6].pImageInfo = &depthInfo;
        writes[7].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
        writes[7].pImageInfo = &colourCopyInfo;
        fn_.vkUpdateDescriptorSets(device_, writeCount, writes, 0, nullptr);
    }
    const u32 dynamicOffsets[1] = {static_cast<u32>(uniform.offset)};
    // The vertexes start at the staging offset (a multiple of six vertexes): the vertex shader's index starts there
    static_assert(sizeof(HwVertex) == 32, "the staging alignment is a multiple of the vertex size");
    const u32 firstVertex = static_cast<u32>(vertexData.offset / sizeof(HwVertex)) * (k.primitive == Topology::Points ? 6 : 1);

    // One draw with no attachments: its area is the scissor
    VkCommandBuffer commands = slots_[recording_].commands;
    VkRenderingInfo rendering{};
    rendering.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    rendering.renderArea = {{left, top}, {static_cast<u32>(right - left), static_cast<u32>(bottom - top)}};
    rendering.layerCount = 1;
    // The attachment path: the colour target and the depth target (when the batch has one) are the colour attachments, loaded
    // and stored as they are
    VkRenderingAttachmentInfo attachments[2] = {};
    if (attachmentPath)
    {
        const Image* bound[2] = {colour, depth};
        for (u32 i = 0; i < (depth != nullptr ? 2u : 1u); i++)
        {
            attachments[i].sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
            attachments[i].imageView = bound[i]->levelViews[0];
            attachments[i].imageLayout = VK_IMAGE_LAYOUT_RENDERING_LOCAL_READ;
            attachments[i].loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
            attachments[i].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        }
        rendering.colorAttachmentCount = depth != nullptr ? 2 : 1;
        rendering.pColorAttachments = attachments;
    }
    fn_.vkCmdBeginRendering(commands, &rendering);
    fn_.vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    fn_.vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, drawPipelineLayout_, 0, 1, &set, 1, dynamicOffsets);
    const VkViewport viewport = {0.0f, 0.0f, static_cast<f32>(width), static_cast<f32>(height), 0.0f, 1.0f};
    const VkRect2D scissor = {{left, top}, {static_cast<u32>(right - left), static_cast<u32>(bottom - top)}};
    fn_.vkCmdSetViewport(commands, 0, 1, &viewport);
    fn_.vkCmdSetScissor(commands, 0, 1, &scissor);
    fn_.vkCmdDraw(commands, static_cast<u32>(vertexes.size()) * (k.primitive == Topology::Points ? 6 : 1), 1, firstVertex, 0);
    fn_.vkCmdEndRendering(commands);
    slots_[recording_].operations++;
    draws_++;
}

// ---- The picture

// The PCRTC's two circuits merged over the background colour into a texture of the picture's size
TextureId VulkanDevice::MergeCircuits(const CircuitPicture* circuits, u32 width, u32 height, f32 alp, bool ownAlpha, u32 background)
{
    OperationScope scope(*this);
    if (circuits == nullptr || width == 0 || height == 0 || width > maxImageSize_ || height > maxImageSize_ ||
        (!circuits[0].enabled && !circuits[1].enabled) || (circuits[0].enabled && circuits[0].target == nullptr) ||
        (circuits[1].enabled && circuits[1].target == nullptr))
    {
        Refused("MergeCircuits with no circuit, or no target for one");
        return 0;
    }
    // A circuit that is off reads the other's target (its place is empty, nothing of it is read)
    const Target* first = circuits[0].enabled ? circuits[0].target : circuits[1].target;
    const Target* second = circuits[1].enabled ? circuits[1].target : circuits[0].target;
    const Image* firstImage = ImageOf(first->texture);
    const Image* secondImage = ImageOf(second->texture);
    if (firstImage == nullptr || secondImage == nullptr || firstImage->depth || secondImage->depth)
    {
        Refused("MergeCircuits with a target the device doesn't have");
        return 0;
    }

    const Image* out = ImageOf(merged_);
    if (out == nullptr || out->width != width || out->height != height)
    {
        FreeImage(merged_);
        merged_ = 0;
        if (!MakeImageObject(width, height, 1, VK_FORMAT_R8G8B8A8_UNORM,
                             VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, true, false, &merged_))
        {
            return 0;
        }
        out = ImageOf(merged_);
    }

    CircuitParams m = {};
    m.enabled1 = circuits[0].enabled ? 1 : 0;
    std::memcpy(m.place1, circuits[0].place, sizeof(m.place1));
    std::memcpy(m.corner1, circuits[0].corner, sizeof(m.corner1));
    m.enabled2 = circuits[1].enabled ? 1 : 0;
    std::memcpy(m.place2, circuits[1].place, sizeof(m.place2));
    std::memcpy(m.corner2, circuits[1].corner, sizeof(m.corner2));
    m.alp = alp;
    m.ownAlpha = ownAlpha ? 1 : 0;
    m.background[0] = static_cast<f32>(background & 0xFF) / 255.0f;
    m.background[1] = static_cast<f32>((background >> 8) & 0xFF) / 255.0f;
    m.background[2] = static_cast<f32>((background >> 16) & 0xFF) / 255.0f;

    Bind binds[4];
    binds[0] = ImageBind(VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, firstImage->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    binds[1] = ImageBind(VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, secondImage->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    binds[2] = ImageBind(VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, out->levelViews[0], VK_IMAGE_LAYOUT_GENERAL);
    if (!UseImage(*firstImage, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, ComputeStage, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT) ||
        !UseImage(*secondImage, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, ComputeStage, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT) ||
        !UseImage(*out, VK_IMAGE_LAYOUT_GENERAL, ComputeStage, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT) ||
        !StageUniform(&m, sizeof(m), &binds[3]) || !Dispatch(KernelMergeCircuits, binds, 4, GroupsOf(width, 16), GroupsOf(height, 16)))
    {
        return 0;
    }
    return merged_;
}

// The picture's pixels (RGBA, top row first): a rectangle of a target, or of the merged circuits. The GPU is waited for
void VulkanDevice::ReadPicture(const Picture& picture, std::vector<u32>& pixels)
{
    pixels.clear();
    Image* image = picture.target != nullptr ? ImageOf(picture.target->texture) : ImageOf(merged_);
    if (image == nullptr || picture.width == 0 || picture.height == 0 || picture.left < 0 || picture.top < 0)
    {
        Refused("ReadPicture of a picture the device doesn't have");
        return;
    }
    pixels.resize(static_cast<size_t>(picture.width) * picture.height);
    if (!ReadRegion(*image, 0, static_cast<u32>(picture.left), static_cast<u32>(picture.top), picture.width, picture.height, pixels.data()))
    {
        pixels.clear();
    }
}

// The picture copied into one of the hand-over's three textures for the window's presenter (presentvk.cpp), sent to the GPU and
// not waited for. The copy's number on the timeline is what the presenter waits for before it samples the texture; drawnFence is the
// presenter's number (VulkanGpu::presented) from its last drawing of this slot, which the copy waits for on the GPU first
bool VulkanDevice::CopyPicture(const Picture& picture, u32 slot, void* drawnFence, ShownTexture* shown)
{
    OperationScope scope(*this);
    Image* source = picture.target != nullptr ? ImageOf(picture.target->texture) : ImageOf(merged_);
    if (source == nullptr || picture.width == 0 || picture.height == 0 || picture.left < 0 || picture.top < 0 ||
        static_cast<u64>(picture.left) + picture.width > source->width || static_cast<u64>(picture.top) + picture.height > source->height)
    {
        Refused("CopyPicture of a picture the device doesn't have");
        return false;
    }

    ShownSlot& copy = shownSlots_[slot % 3];
    const u64 drawn = reinterpret_cast<uintptr_t>(drawnFence);
    const Image* old = ImageOf(copy.image);
    if (old != nullptr && (old->width != picture.width || old->height != picture.height))
    {
        // A new size: the old texture goes, once the presenter is done with it (the one wait on the CPU: the size changes rarely)
        if (drawn != 0)
        {
            const VkSemaphoreWaitInfo wait = {VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO, nullptr, 0, 1, &gpu_->presented, &drawn};
            if (!Check(fn_.vkWaitSemaphores(device_, &wait, UINT64_MAX), "vkWaitSemaphores"))
            {
                return false;
            }
        }
        FreeImage(copy.image);
        copy.image = 0;
        old = nullptr;
    }
    else if (drawn != 0)
    {
        VkSemaphoreSubmitInfo wait{};
        wait.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
        wait.semaphore = gpu_->presented;
        wait.value = drawn;
        wait.stageMask = VK_PIPELINE_STAGE_2_COPY_BIT;
        waits_.push_back(wait);
    }
    if (old == nullptr && !MakeImageObject(picture.width, picture.height, 1, VK_FORMAT_R8G8B8A8_UNORM,
                                           VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, false, false, &copy.image))
    {
        return false;
    }
    const Image* target = ImageOf(copy.image);
    if (!UseImage(*source, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT) ||
        !UseImage(*target, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT))
    {
        return false;
    }
    VkImageCopy region{};
    region.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    region.srcOffset = {picture.left, picture.top, 0};
    region.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    region.extent = {picture.width, picture.height, 1};
    fn_.vkCmdCopyImage(slots_[recording_].commands, source->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, target->image,
                       VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
    // Left ready to be sampled: the presenter's drawing needs no barrier of its own for it, only the wait for this copy
    if (!UseImage(*target, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                  VK_ACCESS_2_SHADER_SAMPLED_READ_BIT) ||
        !Submit())
    {
        return false;
    }
    stats_.copies++;

    copy.shown.image = target->image;
    copy.shown.view = target->view;
    copy.shown.width = picture.width;
    copy.shown.height = picture.height;
    copy.shown.copied = timeline_;
    copy.shown.copiedValue = serial_;
    *shown = {};
    shown->width = picture.width;
    shown->height = picture.height;
    shown->vulkan = &copy.shown;
    return true;
}

void VulkanDevice::PictureDone()
{
    // The vblank's work to the GPU; nothing waits for it
    counts_.frames++;
    if (countsEvery_ != 0 && counts_.frames % countsEvery_ == 0)
    {
        LogCounts();
    }
    // The program leaves without letting the device go, so the pipeline cache is written now and then (a cache that gained nothing
    // isn't written again)
    if (counts_.frames % SaveCacheEvery == 0)
    {
        gpu_->SavePipelineCache();
    }
    Submit();
}
}
