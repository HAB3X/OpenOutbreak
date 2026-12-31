// Drawing on a card whose Vulkan is older than 1.3. vulkan.c describes its work in the words of 1.3; here the same is said in those of 1.0:
// what waits for what (barriers), a batch sent to the card, and the beginning of drawing into a picture. The card draws the same either way.
#include "../platform/port.h"
#include "vulkan.h"

#include <stdlib.h>

struct VulkanFrame {
    VulkanFrame *next;
    VkFramebuffer frame;
};

// ---- What waits for what ----------------------------------------------------------------------------------------------------------

// The numbers of 1.0 are the lower half of those of 1.3. Of the upper half vulkan.c uses two, which are finer forms of an older one.
static VkPipelineStageFlags older_stage(VkPipelineStageFlags2 stage, VkPipelineStageFlags for_none) {
    VkPipelineStageFlags older = (VkPipelineStageFlags)stage;
    if (stage & VK_PIPELINE_STAGE_2_COPY_BIT)
        older |= VK_PIPELINE_STAGE_TRANSFER_BIT;
    return older ? older : for_none;
}

static VkAccessFlags older_access(VkAccessFlags2 access) {
    return (VkAccessFlags)access | (access & VK_ACCESS_2_SHADER_SAMPLED_READ_BIT ? VK_ACCESS_SHADER_READ_BIT : 0);
}

// 1.0 has one use for depth and stencil together. A picture with depth alone may be in it.
static VkImageLayout older_layout(VkImageLayout layout) {
    return layout == VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL : layout;
}

static VKAPI_ATTR void VKAPI_CALL older_barrier(VkCommandBuffer commands, const VkDependencyInfo *all) {
    for (uint32_t i = 0; i < all->imageMemoryBarrierCount; i++) {
        const VkImageMemoryBarrier2 *b = &all->pImageMemoryBarriers[i];
        const VkImageMemoryBarrier change = {
            .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .srcAccessMask = older_access(b->srcAccessMask), .dstAccessMask = older_access(b->dstAccessMask),
            .oldLayout = older_layout(b->oldLayout), .newLayout = older_layout(b->newLayout), .srcQueueFamilyIndex = b->srcQueueFamilyIndex,
            .dstQueueFamilyIndex = b->dstQueueFamilyIndex, .image = b->image, .subresourceRange = b->subresourceRange};
        vkCmdPipelineBarrier(commands, older_stage(b->srcStageMask, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT),
                             older_stage(b->dstStageMask, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT), 0, 0, NULL, 0, NULL, 1, &change);
    }
    for (uint32_t i = 0; i < all->memoryBarrierCount; i++) {
        const VkMemoryBarrier2 *b = &all->pMemoryBarriers[i];
        const VkMemoryBarrier change = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = older_access(b->srcAccessMask),
                                        .dstAccessMask = older_access(b->dstAccessMask)};
        vkCmdPipelineBarrier(commands, older_stage(b->srcStageMask, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT),
                             older_stage(b->dstStageMask, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT), 0, 1, &change, 0, NULL, 0, NULL);
    }
}

// One batch, which waits for at most one thing and gives at most one: all that vulkan.c sends.
static VKAPI_ATTR VkResult VKAPI_CALL older_submit(VkQueue queue, uint32_t count, const VkSubmitInfo2 *batch, VkFence done) {
    if (count != 1 || batch->commandBufferInfoCount != 1 || batch->waitSemaphoreInfoCount > 1 || batch->signalSemaphoreInfoCount > 1)
        stop_program("a batch of a form that an older Vulkan is not given");
    const VkPipelineStageFlags waits_at = batch->waitSemaphoreInfoCount ? older_stage(batch->pWaitSemaphoreInfos->stageMask, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT) : 0;
    const VkSubmitInfo older = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &batch->pCommandBufferInfos->commandBuffer,
        .waitSemaphoreCount = batch->waitSemaphoreInfoCount, .pWaitDstStageMask = &waits_at,
        .pWaitSemaphores = batch->waitSemaphoreInfoCount ? &batch->pWaitSemaphoreInfos->semaphore : NULL,
        .signalSemaphoreCount = batch->signalSemaphoreInfoCount,
        .pSignalSemaphores = batch->signalSemaphoreInfoCount ? &batch->pSignalSemaphoreInfos->semaphore : NULL};
    return vkQueueSubmit(queue, 1, &older, done);
}

void vulkan_older_start(void) {
    vkCmdPipelineBarrier2 = older_barrier;
    vkQueueSubmit2 = older_submit;
    vkCmdEndRendering = vkCmdEndRenderPass;
}

// ---- Drawing into a picture -------------------------------------------------------------------------------------------------------

enum { COLOUR, DEPTH_OR_MIX, MOST_PARTS = 3 };       // a pass has the colours, then the depth if any, then the mix of the samples if any

static VkAttachmentDescription part(VkFormat format, VkSampleCountFlagBits samples, VkAttachmentLoadOp load, VkAttachmentStoreOp store, VkImageLayout use) {
    return (VkAttachmentDescription){.format = format, .samples = samples, .loadOp = load, .storeOp = store,
                                     .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
                                     .initialLayout = use, .finalLayout = use};
}

static VkRenderPass make_pass(VkFormat format, VkSampleCountFlagBits samples, VkAttachmentLoadOp load, VkAttachmentStoreOp store, bool with_depth,
                              VkAttachmentLoadOp load_depth, VkAttachmentStoreOp store_depth) {
    const VkImageLayout draw = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, depth_use = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    VkAttachmentDescription parts[MOST_PARTS] = {[COLOUR] = part(format, samples, load, store, draw)};
    uint32_t count = DEPTH_OR_MIX;
    const VkAttachmentReference colour = {COLOUR, draw}, depth = {count, depth_use};
    if (with_depth)
        parts[count++] = part(VULKAN_DEPTH_FORMAT, samples, load_depth, store_depth, depth_use);
    const VkAttachmentReference mix = {count, draw};
    if (samples > VK_SAMPLE_COUNT_1_BIT)
        parts[count++] = part(format, VK_SAMPLE_COUNT_1_BIT, VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_STORE_OP_STORE, draw);
    const VkSubpassDescription only = {.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS, .colorAttachmentCount = 1, .pColorAttachments = &colour,
                                       .pResolveAttachments = samples > VK_SAMPLE_COUNT_1_BIT ? &mix : NULL,
                                       .pDepthStencilAttachment = with_depth ? &depth : NULL};
    const VkRenderPassCreateInfo wanted = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO, .attachmentCount = count, .pAttachments = parts,
                                           .subpassCount = 1, .pSubpasses = &only};
    VkRenderPass made;
    vulkan_check(vkCreateRenderPass(vulkan.device, &wanted, NULL, &made), "describe a picture to draw into");
    return made;
}

// Made when it is first asked for. There are few: two formats, four counts of samples, and what is kept.
static VkRenderPass pass_for(VkFormat format, VkSampleCountFlagBits samples, VkAttachmentLoadOp load, VkAttachmentStoreOp store, bool with_depth,
                             VkAttachmentLoadOp load_depth, VkAttachmentStoreOp store_depth) {
    enum { FORMATS = 2, COUNTS = 9, KINDS = 32 };                // a count of samples is 1, 2, 4 or 8
    static VkRenderPass passes[FORMATS][COUNTS][KINDS];
    const unsigned kind = (unsigned)(load == VK_ATTACHMENT_LOAD_OP_CLEAR) | (unsigned)(store == VK_ATTACHMENT_STORE_OP_STORE) << 1 | (unsigned)with_depth << 2 |
                          (unsigned)(load_depth == VK_ATTACHMENT_LOAD_OP_CLEAR) << 3 | (unsigned)(store_depth == VK_ATTACHMENT_STORE_OP_STORE) << 4;
    VkRenderPass *pass = &passes[format == VULKAN_WINDOW_FORMAT][samples][kind];
    if (!*pass)
        *pass = make_pass(format, samples, load, store, with_depth, load_depth, store_depth);
    return *pass;
}

// What is loaded and stored makes no difference to the settings of a draw, so any will do.
VkRenderPass vulkan_older_pass(VkFormat format, VkSampleCountFlagBits samples, bool with_depth) {
    return pass_for(format, samples, VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE, with_depth, VK_ATTACHMENT_LOAD_OP_CLEAR,
                    VK_ATTACHMENT_STORE_OP_STORE);
}

void vulkan_older_begin(VkCommandBuffer commands, const VkRenderingInfo *info, VkFormat format, VkSampleCountFlagBits samples, VulkanFrame **frames) {
    const VkRenderingAttachmentInfo *colour = info->pColorAttachments, *depth = info->pDepthAttachment;
    const VkRenderPass pass = pass_for(format, samples, colour->loadOp, colour->storeOp, depth != NULL, depth ? depth->loadOp : VK_ATTACHMENT_LOAD_OP_LOAD,
                                       depth ? depth->storeOp : VK_ATTACHMENT_STORE_OP_DONT_CARE);
    VkImageView views[MOST_PARTS] = {colour->imageView};
    uint32_t count = DEPTH_OR_MIX;
    if (depth)
        views[count++] = depth->imageView;
    if (samples > VK_SAMPLE_COUNT_1_BIT)
        views[count++] = colour->resolveImageView;
    const VkFramebufferCreateInfo wanted = {.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, .renderPass = pass, .attachmentCount = count, .pAttachments = views,
                                            .width = info->renderArea.extent.width, .height = info->renderArea.extent.height, .layers = 1};
    VulkanFrame *made = malloc(sizeof *made);
    if (!made)
        stop_program("no memory for the record of a picture to draw into");
    vulkan_check(vkCreateFramebuffer(vulkan.device, &wanted, NULL, &made->frame), "open a picture to draw into");
    made->next = *frames;
    *frames = made;
    const VkClearValue black[MOST_PARTS] = {0};                 // and depth 0
    const VkRenderPassBeginInfo begin = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, .renderPass = pass, .framebuffer = made->frame,
                                         .renderArea = info->renderArea, .clearValueCount = count, .pClearValues = black};
    vkCmdBeginRenderPass(commands, &begin, VK_SUBPASS_CONTENTS_INLINE);
}

void vulkan_older_let_go(VulkanFrame **frames) {
    while (*frames) {
        VulkanFrame *frame = *frames;
        *frames = frame->next;
        vkDestroyFramebuffer(vulkan.device, frame->frame, NULL);
        free(frame);
    }
}
