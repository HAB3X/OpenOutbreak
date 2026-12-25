// The overlay's Vulkan device (overlayvk.h): what overlaygl.cpp does with OpenGL, recorded into Vulkan commands.
#include "overlayvk.h"

#include "../runtime.h"

#include <algorithm>
#include <cstring>

namespace Ps2::Ui
{
using namespace NativeGraphics;
using namespace NativeGraphics::Vk;

namespace
{
constexpr u32 SetsPerPool = 128;
}

std::unique_ptr<VulkanOverlayDevice> VulkanOverlayDevice::Make(std::shared_ptr<VulkanGpu> gpu, Resources* resources)
{
    std::unique_ptr<VulkanOverlayDevice> device(new VulkanOverlayDevice);
    if (!device->Init(std::move(gpu), resources))
    {
        return nullptr;
    }
    return device;
}

bool VulkanOverlayDevice::Init(std::shared_ptr<VulkanGpu> gpu, Resources* resources)
{
    gpu_ = std::move(gpu);
    resources_ = resources;
    Functions& fn = gpu_->fn;
    VkDevice device = gpu_->device;

    const VkDescriptorSetLayoutBinding binding = {0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo setInfo{};
    setInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    setInfo.bindingCount = 1;
    setInfo.pBindings = &binding;
    const VkPushConstantRange push = {VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(OverlayUniforms)};
    VkPipelineLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layoutInfo.setLayoutCount = 1;
    layoutInfo.pSetLayouts = &setLayout_;
    layoutInfo.pushConstantRangeCount = 1;
    layoutInfo.pPushConstantRanges = &push;
    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = VK_FILTER_LINEAR;
    samplerInfo.minFilter = VK_FILTER_LINEAR;
    samplerInfo.addressModeU = samplerInfo.addressModeV = samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    if (gpu_->maxPushConstants < sizeof(OverlayUniforms))
    {
        Log("overlay: the GPU's push constants (%u bytes) are too small", gpu_->maxPushConstants);
        return false;
    }
    if (fn.vkCreateDescriptorSetLayout(device, &setInfo, nullptr, &setLayout_) != VK_SUCCESS ||
        fn.vkCreatePipelineLayout(device, &layoutInfo, nullptr, &pipelineLayout_) != VK_SUCCESS ||
        fn.vkCreateSampler(device, &samplerInfo, nullptr, &sampler_) != VK_SUCCESS)
    {
        Log("overlay: the Vulkan layouts couldn't be made");
        return false;
    }
    vertex_ = resources_->MakeShader("overlay_vert");
    fragment_ = resources_->MakeShader("overlay_frag");
    if (vertex_ == VK_NULL_HANDLE || fragment_ == VK_NULL_HANDLE)
    {
        return false;
    }
    const u32 white = 0xFFFFFFFFu;
    if (!resources_->MakeTexture(1, 1, VK_FORMAT_R8G8B8A8_UNORM, 4, &white, &blank_.image))
    {
        return false;
    }
    blank_.set = SetFor(blank_.image);
    return blank_.set != VK_NULL_HANDLE;
}

VulkanOverlayDevice::~VulkanOverlayDevice()
{
    if (gpu_ == nullptr)
    {
        return;
    }
    Functions& fn = gpu_->fn;
    VkDevice device = gpu_->device;
    fn.vkDeviceWaitIdle(device);
    for (Texture& texture : textures_)
    {
        resources_->FreeImage(&texture.image);
    }
    resources_->FreeImage(&blank_.image);
    for (BufferObject& buffer : vertexes_)
    {
        resources_->FreeBuffer(&buffer);
    }
    for (const auto& pipeline : pipelines_)
    {
        fn.vkDestroyPipeline(device, pipeline.second, nullptr);
    }
    for (const VkDescriptorPool pool : pools_)
    {
        fn.vkDestroyDescriptorPool(device, pool, nullptr);
    }
    if (sampler_ != VK_NULL_HANDLE)
    {
        fn.vkDestroySampler(device, sampler_, nullptr);
    }
    for (const VkShaderModule module : {vertex_, fragment_})
    {
        if (module != VK_NULL_HANDLE)
        {
            fn.vkDestroyShaderModule(device, module, nullptr);
        }
    }
    if (pipelineLayout_ != VK_NULL_HANDLE)
    {
        fn.vkDestroyPipelineLayout(device, pipelineLayout_, nullptr);
    }
    if (setLayout_ != VK_NULL_HANDLE)
    {
        fn.vkDestroyDescriptorSetLayout(device, setLayout_, nullptr);
    }
}

// A descriptor set for the texture, kept for good (a texture never changes), from the last pool or a new one
VkDescriptorSet VulkanOverlayDevice::SetFor(const ImageObject& image)
{
    Functions& fn = gpu_->fn;
    VkDevice device = gpu_->device;
    if (pools_.empty() || setsInPool_ == SetsPerPool)
    {
        const VkDescriptorPoolSize size = {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, SetsPerPool};
        VkDescriptorPoolCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        info.maxSets = SetsPerPool;
        info.poolSizeCount = 1;
        info.pPoolSizes = &size;
        VkDescriptorPool pool = VK_NULL_HANDLE;
        if (fn.vkCreateDescriptorPool(device, &info, nullptr, &pool) != VK_SUCCESS)
        {
            Log("overlay: no descriptor pool");
            return VK_NULL_HANDLE;
        }
        pools_.push_back(pool);
        setsInPool_ = 0;
    }
    VkDescriptorSetAllocateInfo allocate{};
    allocate.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocate.descriptorPool = pools_.back();
    allocate.descriptorSetCount = 1;
    allocate.pSetLayouts = &setLayout_;
    VkDescriptorSet set = VK_NULL_HANDLE;
    if (fn.vkAllocateDescriptorSets(device, &allocate, &set) != VK_SUCCESS)
    {
        Log("overlay: no descriptor set");
        return VK_NULL_HANDLE;
    }
    setsInPool_++;
    const VkDescriptorImageInfo info = {sampler_, image.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkWriteDescriptorSet write{};
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet = set;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.pImageInfo = &info;
    fn.vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
    return set;
}

OverlayTexture VulkanOverlayDevice::MakeTexture(s32 width, s32 height, bool oneChannel, const void* texels)
{
    Texture texture;
    if (width <= 0 || height <= 0 ||
        !resources_->MakeTexture(static_cast<u32>(width), static_cast<u32>(height), oneChannel ? VK_FORMAT_R8_UNORM : VK_FORMAT_R8G8B8A8_UNORM,
                                 oneChannel ? 1 : 4, texels, &texture.image))
    {
        Log("overlay: a %dx%d texture couldn't be made", width, height);
        return 0;
    }
    texture.set = SetFor(texture.image);
    if (texture.set == VK_NULL_HANDLE)
    {
        resources_->FreeImage(&texture.image);
        return 0;
    }
    textures_.push_back(texture);
    return static_cast<OverlayTexture>(textures_.size());
}

void VulkanOverlayDevice::Begin(VkCommandBuffer commands, VkFormat format, u32 frame)
{
    commands_ = commands;
    format_ = format;
    frame_ = frame % FramesInFlight;
}

// The pipeline for a target format (made the first time): triangles from the vertex buffer, blended over what is there (the
// colour by the source's alpha, the alpha added as a source over), the viewport and scissor set by the draw
VkPipeline VulkanOverlayDevice::PipelineFor(VkFormat format)
{
    for (const auto& pipeline : pipelines_)
    {
        if (pipeline.first == format)
        {
            return pipeline.second;
        }
    }
    const VkPipelineShaderStageCreateInfo stages[2] = {
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, vertex_, "main", nullptr},
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, fragment_, "main", nullptr}};
    const VkVertexInputBindingDescription binding = {0, sizeof(OverlayVertex), VK_VERTEX_INPUT_RATE_VERTEX};
    const VkVertexInputAttributeDescription attributes[2] = {{0, 0, VK_FORMAT_R32G32_SFLOAT, 0}, {1, 0, VK_FORMAT_R32G32_SFLOAT, 8}};
    VkPipelineVertexInputStateCreateInfo vertexInput{};
    vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vertexInput.vertexBindingDescriptionCount = 1;
    vertexInput.pVertexBindingDescriptions = &binding;
    vertexInput.vertexAttributeDescriptionCount = 2;
    vertexInput.pVertexAttributeDescriptions = attributes;
    VkPipelineInputAssemblyStateCreateInfo assembly{};
    assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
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
    attachment.blendEnable = VK_TRUE;
    attachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    attachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    attachment.colorBlendOp = VK_BLEND_OP_ADD;
    attachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    attachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    attachment.alphaBlendOp = VK_BLEND_OP_ADD;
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
        Log("overlay: the pipeline couldn't be made");
        return VK_NULL_HANDLE;
    }
    pipelines_.emplace_back(format, pipeline);
    return pipeline;
}

void VulkanOverlayDevice::Draw(const OverlayDrawList& list)
{
    if (commands_ == VK_NULL_HANDLE || list.vertexes.empty() || list.draws.empty())
    {
        return;
    }
    Functions& fn = gpu_->fn;
    const VkPipeline pipeline = PipelineFor(format_);
    BufferObject& buffer = vertexes_[frame_];
    const VkDeviceSize bytes = list.vertexes.size() * sizeof(OverlayVertex);
    if (pipeline == VK_NULL_HANDLE)
    {
        return;
    }
    // (this frame's buffer isn't in use by the GPU: the presenter waited for the frame's fence)
    if (!buffer.Valid() || buffer.size < bytes)
    {
        resources_->FreeBuffer(&buffer);
        if (!resources_->MakeBuffer(std::max<VkDeviceSize>(bytes * 2, 64 * 1024), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, MemoryUse::Upload, &buffer))
        {
            Log("overlay: no vertex buffer for %zu vertexes", list.vertexes.size());
            return;
        }
    }
    std::memcpy(buffer.mapped, list.vertexes.data(), static_cast<size_t>(bytes));

    fn.vkCmdBindPipeline(commands_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    const VkDeviceSize offset = 0;
    fn.vkCmdBindVertexBuffers(commands_, 0, 1, &buffer.buffer, &offset);
    const VkViewport viewport = {0.0f, 0.0f, static_cast<f32>(list.width), static_cast<f32>(list.height), 0.0f, 1.0f};
    fn.vkCmdSetViewport(commands_, 0, 1, &viewport);
    const VkRect2D whole = {{0, 0}, {static_cast<u32>(list.width), static_cast<u32>(list.height)}};
    VkDescriptorSet bound = VK_NULL_HANDLE;
    for (const OverlayDraw& draw : list.draws)
    {
        const VkDescriptorSet set = draw.texture != 0 && draw.texture <= textures_.size() ? textures_[draw.texture - 1].set : blank_.set;
        if (set != bound)
        {
            fn.vkCmdBindDescriptorSets(commands_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout_, 0, 1, &set, 0, nullptr);
            bound = set;
        }
        fn.vkCmdPushConstants(commands_, pipelineLayout_, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                              sizeof(OverlayUniforms), &draw.uniforms);
        VkRect2D scissor = whole;
        if (draw.clipped)
        {
            // (the clip's top row first, as Vulkan's own, cut to the target)
            const s32 left = std::clamp(static_cast<s32>(draw.clip[0]), 0, list.width);
            const s32 top = std::clamp(static_cast<s32>(draw.clip[1]), 0, list.height);
            const s32 right = std::clamp(static_cast<s32>(draw.clip[0]) + static_cast<s32>(draw.clip[2]), left, list.width);
            const s32 bottom = std::clamp(static_cast<s32>(draw.clip[1]) + static_cast<s32>(draw.clip[3]), top, list.height);
            scissor = {{left, top}, {static_cast<u32>(right - left), static_cast<u32>(bottom - top)}};
        }
        fn.vkCmdSetScissor(commands_, 0, 1, &scissor);
        fn.vkCmdDraw(commands_, draw.count, 1, draw.first, 0);
    }
}
}
