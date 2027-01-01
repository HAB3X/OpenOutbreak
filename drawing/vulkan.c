// The graphics layer on Vulkan. It is written for 1.3; vulkan_older.c makes it draw on cards from 1.0 on.
//
// Commands are written into one of a few batches, used in turn. A batch is used again only when the card has finished it; what was
// freed or used once while it was being written is let go of then.
#include "vulkan.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "../platform/port.h"
#include "graphics.h"
#include "mesh_block.h"
#include "shaders.h"

enum { BATCHES = 3, MOST_TEXTURES = 4096, PIPELINES = 1 << 19, FILTERS_A_BATCH = 12 };
enum { OFFSET_STEP = 256 };             // Vulkan's own limit: a block in a buffer may start at multiples of this on every card
static const VkFormat COLOURS = VK_FORMAT_R8G8B8A8_UNORM;

typedef struct Picture {
    VkImage image;
    VkImageView view;
    VkDeviceMemory memory;
} Picture;

struct GraphicsTexture {
    GraphicsTexture *next_gone;
    Picture colour, depth;               // depth only for a target that is not the window's
    Picture many;                        // of a target with samples: them. `colour` has their mix
    VkSampleCountFlagBits samples;
    VkDescriptorSet sets[2];             // by Sampling
    int32_t width, height, levels;
};

typedef struct Memory {                  // the processor can write and read it
    struct Memory *next;
    VkBuffer buffer;
    VkDeviceMemory memory;
    void *at;
} Memory;

struct GraphicsMesh {
    Memory *memory;                      // the vertices, then their numbers; null for a mesh without a triangle
    VkDeviceSize corners_at;
};

typedef struct Batch {
    VkCommandPool pool;
    VkCommandBuffer commands;
    VkFence done;
    VkSemaphore window_ready;
    VkDescriptorSet meshes;              // the constants and bones of its picture
    VkDescriptorSet filter_sources[FILTERS_A_BATCH], filter_constants[FILTERS_A_BATCH];
    unsigned filters;                    // how many of those are in use
    Memory *used;
    GraphicsTexture *gone;
    VulkanFrame *frames;                 // of an older Vulkan only
} Batch;

static Batch batches[BATCHES];
static unsigned present;                 // the batch being written, or to be written next
static bool writing;
static VkSampler nearest, linear, smooth[2];          // smooth: by Sampling, for textures with smaller copies
static VkDescriptorSetLayout set_layout, mesh_set_layout, filter_set_layout;
static VkDescriptorPool set_pool;
static VkPipelineLayout pipeline_layout, filter_layout;
static VkPipeline filters[FILTERS];
static VkShaderModule vertex_code, fragment_code, mesh_vertex_code, mesh_fragment_code, mesh_samples_code, filter_vertex_code;
static VkShaderModule lamps_vertex_code, lamps_fragment_code, lamps_samples_code, seen_vertex_code, seen_fragment_code, solid_code, shadows_code;     // made when they are first asked for
static VkPipeline pipelines[PIPELINES];
static GraphicsTexture *no_texture, window_texture;
static WindowPicture window_picture;

// ---- Memory and batches -----------------------------------------------------------------------------------------------------------

static VkDeviceMemory memory_for(VkMemoryRequirements needs, VkMemoryPropertyFlags kind) {
    for (uint32_t i = 0; i < vulkan.memory.memoryTypeCount; i++) {
        if (!(needs.memoryTypeBits >> i & 1) || (vulkan.memory.memoryTypes[i].propertyFlags & kind) != kind)
            continue;
        VkMemoryAllocateInfo wanted = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = needs.size, .memoryTypeIndex = i};
        VkDeviceMemory memory;
        if (vkAllocateMemory(vulkan.device, &wanted, NULL, &memory) == VK_SUCCESS)
            return memory;
    }
    stop_program("the graphics card has no %llu bytes of memory left", (unsigned long long)needs.size);
}

static void let_go(Batch *batch) {
    vulkan_older_let_go(&batch->frames);
    while (batch->used) {
        Memory *m = batch->used;
        batch->used = m->next;
        vkDestroyBuffer(vulkan.device, m->buffer, NULL);
        vkFreeMemory(vulkan.device, m->memory, NULL);
        free(m);
    }
    while (batch->gone) {
        GraphicsTexture *t = batch->gone;
        batch->gone = t->next_gone;
        vkFreeDescriptorSets(vulkan.device, set_pool, t->sets[1] == t->sets[0] ? 1 : 2, t->sets);
        for (Picture *p = &t->colour; p <= &t->many; p++) {         // freeing what a texture has not got is allowed
            vkDestroyImageView(vulkan.device, p->view, NULL);
            vkDestroyImage(vulkan.device, p->image, NULL);
            vkFreeMemory(vulkan.device, p->memory, NULL);
        }
        free(t);
    }
}

static Batch *batch(void) {
    Batch *b = &batches[present];
    if (writing)
        return b;
    vulkan_check(vkWaitForFences(vulkan.device, 1, &b->done, VK_TRUE, UINT64_MAX), "wait for the card");
    vulkan_check(vkResetFences(vulkan.device, 1, &b->done), "reset a fence");
    let_go(b);
    b->filters = 0;
    vulkan_check(vkResetCommandPool(vulkan.device, b->pool, 0), "reset a batch");
    VkCommandBufferBeginInfo begin = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    vulkan_check(vkBeginCommandBuffer(b->commands, &begin), "begin a batch");
    writing = true;
    return b;
}

// The next picture has to wait for the oldest batch (batch), so the card is busy while that is not finished.
static void end_picture(void) {}
static bool is_busy(void) { return !writing && vkGetFenceStatus(vulkan.device, batches[present].done) == VK_NOT_READY; }

// Sends the batch to the card. For the window it waits for the screen to let go of the picture, and says when it is drawn.
static Batch *send(bool to_window) {
    Batch *b = batch();
    vulkan_check(vkEndCommandBuffer(b->commands), "end a batch");
    VkCommandBufferSubmitInfo commands = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO, .commandBuffer = b->commands};
    VkSemaphoreSubmitInfo ready = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, .semaphore = b->window_ready,
                                   .stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT};
    VkSemaphoreSubmitInfo drawn = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, .semaphore = window_picture.drawn,
                                   .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT};
    VkSubmitInfo2 submit = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2, .commandBufferInfoCount = 1, .pCommandBufferInfos = &commands,
                            .waitSemaphoreInfoCount = to_window, .pWaitSemaphoreInfos = &ready,
                            .signalSemaphoreInfoCount = to_window, .pSignalSemaphoreInfos = &drawn};
    vulkan_check(vkQueueSubmit2(vulkan.queue, 1, &submit, b->done), "send a batch");
    writing = false;
    present = (present + 1) % BATCHES;
    return b;
}

static Memory *new_memory(VkDeviceSize size, VkBufferUsageFlags usage) {
    Memory *m = calloc(1, sizeof *m);
    if (!m)
        stop_program("no memory for a buffer's record");
    VkBufferCreateInfo wanted = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = size, .usage = usage};
    vulkan_check(vkCreateBuffer(vulkan.device, &wanted, NULL, &m->buffer), "make a buffer");
    VkMemoryRequirements needs;
    vkGetBufferMemoryRequirements(vulkan.device, m->buffer, &needs);
    m->memory = memory_for(needs, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    vulkan_check(vkBindBufferMemory(vulkan.device, m->buffer, m->memory, 0), "give a buffer its memory");
    vulkan_check(vkMapMemory(vulkan.device, m->memory, 0, VK_WHOLE_SIZE, 0, &m->at), "reach a buffer's memory");
    return m;
}

// Lets go of memory once the card has finished this batch.
static void free_later(Memory *m) {
    Batch *b = batch();
    m->next = b->used;
    b->used = m;
}

// Memory for this batch only.
static Memory *memory_once(VkDeviceSize size, VkBufferUsageFlags usage) {
    Memory *m = new_memory(size, usage);
    free_later(m);
    return m;
}

// ---- Textures ---------------------------------------------------------------------------------------------------------------------

typedef struct Use {
    VkImageLayout layout;
    VkPipelineStageFlags2 stage;
    VkAccessFlags2 access;
} Use;
static const Use USE_NEW = {VK_IMAGE_LAYOUT_UNDEFINED, VK_PIPELINE_STAGE_2_NONE, 0},
    USE_FILL = {VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT},
    USE_COPY = {VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT},
    USE_READ = {VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT},
    USE_DRAW = {VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT},
    USE_DEPTH = {VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
                 VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
                 VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT},
    USE_SHOW = {VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_PIPELINE_STAGE_2_NONE, 0};

// The card may do work out of order; this makes the next use wait for the last. Contents are lost when `from` is USE_NEW's layout.
static void change_use(VkImage image, VkImageAspectFlags part, Use from, Use to) {
    VkImageMemoryBarrier2 change = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2, .srcStageMask = from.stage, .srcAccessMask = from.access,
        .dstStageMask = to.stage, .dstAccessMask = to.access, .oldLayout = from.layout, .newLayout = to.layout,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = image,
        .subresourceRange = {part, 0, VK_REMAINING_MIP_LEVELS, 0, 1},
    };
    VkDependencyInfo all = {.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .imageMemoryBarrierCount = 1, .pImageMemoryBarriers = &change};
    vkCmdPipelineBarrier2(batch()->commands, &all);
}

static Picture make_picture(int32_t width, int32_t height, int32_t levels, VkSampleCountFlagBits samples, VkFormat format, VkImageUsageFlags usage,
                            VkImageAspectFlags part) {
    Picture made;
    VkImageCreateInfo wanted = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D, .format = format,
        .extent = {(uint32_t)width, (uint32_t)height, 1}, .mipLevels = (uint32_t)levels, .arrayLayers = 1, .samples = samples,
        .usage = usage,
    };
    vulkan_check(vkCreateImage(vulkan.device, &wanted, NULL, &made.image), "make a texture");
    VkMemoryRequirements needs;
    vkGetImageMemoryRequirements(vulkan.device, made.image, &needs);
    made.memory = memory_for(needs, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    vulkan_check(vkBindImageMemory(vulkan.device, made.image, made.memory, 0), "give a texture its memory");
    VkImageViewCreateInfo view = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = made.image, .viewType = VK_IMAGE_VIEW_TYPE_2D,
                                  .format = format, .subresourceRange = {part, 0, (uint32_t)levels, 0, 1}};
    vulkan_check(vkCreateImageView(vulkan.device, &view, NULL, &made.view), "open a texture");
    return made;
}

static VkDescriptorSet new_set(VkDescriptorSetLayout layout) {
    VkDescriptorSetAllocateInfo wanted = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = set_pool,
                                          .descriptorSetCount = 1, .pSetLayouts = &layout};
    VkDescriptorSet made;
    vulkan_check(vkAllocateDescriptorSets(vulkan.device, &wanted, &made), "list a texture");
    return made;
}

static void put_texture(VkDescriptorSet set, uint32_t binding, VkSampler sampler, const GraphicsTexture *t) {
    VkDescriptorImageInfo image = {sampler, t->colour.view, USE_READ.layout};
    VkWriteDescriptorSet write = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = set, .dstBinding = binding, .descriptorCount = 1,
                                  .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &image};
    vkUpdateDescriptorSets(vulkan.device, 1, &write, 0, NULL);
}

static GraphicsTexture *new_texture(int32_t width, int32_t height, int32_t levels, VkImageUsageFlags usage) {
    GraphicsTexture *t = calloc(1, sizeof *t);
    if (!t)
        stop_program("no memory for a texture's record");
    t->width = width;
    t->height = height;
    t->levels = levels;
    t->samples = VK_SAMPLE_COUNT_1_BIT;
    t->colour = make_picture(width, height, levels, VK_SAMPLE_COUNT_1_BIT, COLOURS, usage | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
    for (int i = 0; i < 2; i++) {
        t->sets[i] = i && levels == 1 ? t->sets[0] : new_set(set_layout);
        put_texture(t->sets[i], 0, levels == 1 ? nearest : smooth[i], t);
    }
    return t;
}

static VkBufferImageCopy whole(const GraphicsTexture *t) {
    return (VkBufferImageCopy){.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                               .imageExtent = {(uint32_t)t->width, (uint32_t)t->height, 1}};
}

static GraphicsTexture *make_texture(int32_t width, int32_t height, int32_t levels, const void *dots) {
    enum { MOST_LEVELS = 16 };
    if (levels > MOST_LEVELS)
        stop_program("a texture of %d by %d dots is too large", width, height);
    GraphicsTexture *t = new_texture(width, height, levels, VK_IMAGE_USAGE_TRANSFER_DST_BIT);
    VkBufferImageCopy parts[MOST_LEVELS];
    size_t size = 0;
    for (int32_t i = 0; i < levels; i++) {
        parts[i] = whole(t);
        parts[i].bufferOffset = size;
        parts[i].imageSubresource.mipLevel = (uint32_t)i;
        parts[i].imageExtent = (VkExtent3D){(uint32_t)width, (uint32_t)height, 1};
        size += (size_t)width * (size_t)height * 4;
        width = width > 1 ? width / 2 : 1;
        height = height > 1 ? height / 2 : 1;
    }
    Memory *m = memory_once(size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
    memcpy(m->at, dots, size);
    change_use(t->colour.image, VK_IMAGE_ASPECT_COLOR_BIT, USE_NEW, USE_FILL);
    vkCmdCopyBufferToImage(batch()->commands, m->buffer, t->colour.image, USE_FILL.layout, (uint32_t)levels, parts);
    change_use(t->colour.image, VK_IMAGE_ASPECT_COLOR_BIT, USE_FILL, USE_READ);
    return t;
}

// A count of samples is its own bit in Vulkan's sets of counts.
static int32_t samples(int32_t wanted) {
    VkPhysicalDeviceProperties what;
    vkGetPhysicalDeviceProperties(vulkan.card, &what);
    VkSampleCountFlags has = what.limits.framebufferColorSampleCounts & what.limits.framebufferDepthSampleCounts;
    while (wanted > 1 && !(has & (VkSampleCountFlags)wanted))
        wanted /= 2;
    return wanted;
}

static GraphicsTexture *make_target(int32_t width, int32_t height, int32_t count) {
    GraphicsTexture *t = new_texture(width, height, 1, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
    change_use(t->colour.image, VK_IMAGE_ASPECT_COLOR_BIT, USE_NEW, USE_READ);
    if (!count)
        return t;
    t->samples = (VkSampleCountFlagBits)count;
    if (count > 1) {
        t->many = make_picture(width, height, 1, t->samples, COLOURS, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
        change_use(t->many.image, VK_IMAGE_ASPECT_COLOR_BIT, USE_NEW, USE_DRAW);
    }
    t->depth = make_picture(width, height, 1, t->samples, VULKAN_DEPTH_FORMAT, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT);
    change_use(t->depth.image, VK_IMAGE_ASPECT_DEPTH_BIT, USE_NEW, USE_DEPTH);
    return t;
}

static void free_texture(GraphicsTexture *t) {
    Batch *b = batch();
    t->next_gone = b->gone;
    b->gone = t;
}

// ---- Meshes -----------------------------------------------------------------------------------------------------------------------

static GraphicsMesh *make_mesh(const MeshVertex *vertices, uint32_t vertex_count, const uint32_t *corners, uint32_t corner_count) {
    GraphicsMesh *mesh = calloc(1, sizeof *mesh);
    if (!mesh)
        stop_program("no memory for a mesh's record");
    if (corner_count) {
        mesh->corners_at = vertex_count * sizeof *vertices;
        mesh->memory = new_memory(mesh->corners_at + corner_count * sizeof *corners,
                                  VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
        memcpy(mesh->memory->at, vertices, mesh->corners_at);
        memcpy((uint8_t *)mesh->memory->at + mesh->corners_at, corners, corner_count * sizeof *corners);
    }
    return mesh;
}

static void free_mesh(GraphicsMesh *mesh) {
    if (mesh->memory)
        free_later(mesh->memory);
    free(mesh);
}

static VkDeviceSize step_of(size_t size) { return (size + OFFSET_STEP - 1) / OFFSET_STEP * OFFSET_STEP; }

// Records of one size, each where a shader's block may start. Without any there is still room for one.
static Memory *fill_blocks(const void *records, uint32_t count, size_t size) {
    Memory *memory = memory_once((count ? count : 1) * step_of(size), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    for (uint32_t i = 0; i < count; i++)
        memcpy((uint8_t *)memory->at + i * step_of(size), (const uint8_t *)records + i * size, size);
    return memory;
}

// Gives the shaders the constants and bones of every mesh in the picture. Each draw then says where its own begin. Answers the corners
// that are ready, or null.
static Memory *fill_meshes(const Meshes *meshes) {
    enum { SET_OF_BONES = BONES * sizeof(Bone) };
    _Static_assert(SET_OF_BONES % OFFSET_STEP == 0, "a mesh's bones start at any multiple of their own size");
    Memory *blocks = fill_blocks(meshes->blocks, meshes->block_count, sizeof(MeshBlock));
    // A picture without bones or lamps still has to name some.
    Memory *lamps = fill_blocks(meshes->lamps, meshes->lamps_count, sizeof(MeshLamps));
    Memory *bones = memory_once(meshes->bone_count ? meshes->bone_count * sizeof(Bone) : SET_OF_BONES, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    if (meshes->bone_count)
        memcpy(bones->at, meshes->bones, meshes->bone_count * sizeof(Bone));
    const VkDescriptorBufferInfo parts[] = {{blocks->buffer, 0, sizeof(MeshBlock)}, {bones->buffer, 0, SET_OF_BONES}, {lamps->buffer, 0, sizeof(MeshLamps)}};
    VkWriteDescriptorSet writes[COUNT(parts)];
    for (uint32_t i = 0; i < COUNT(parts); i++)
        writes[i] = (VkWriteDescriptorSet){.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = batch()->meshes, .dstBinding = i,
                                           .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,
                                           .pBufferInfo = &parts[i]};
    vkUpdateDescriptorSets(vulkan.device, COUNT(writes), writes, 0, NULL);
    if (!meshes->ready_count)
        return NULL;
    Memory *ready = memory_once(meshes->ready_count * sizeof(MeshVertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
    memcpy(ready->at, meshes->ready, meshes->ready_count * sizeof(MeshVertex));
    return ready;
}

static void draw_mesh(VkCommandBuffer commands, const Draw *d, const Memory *ready) {
    const uint32_t offsets[] = {(uint32_t)(d->block * step_of(sizeof(MeshBlock))), (uint32_t)(d->bones * sizeof(Bone)),
                                (uint32_t)(d->lamps ? (d->lamps - 1) * step_of(sizeof(MeshLamps)) : 0)};
    vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_layout, 1, 1, &batch()->meshes, COUNT(offsets), offsets);
    vkCmdBindVertexBuffers(commands, 0, 1, d->ready ? &ready->buffer : &d->mesh->memory->buffer, &(VkDeviceSize){0});
    if (d->ready) {
        vkCmdDraw(commands, d->count, 1, d->first, 0);
        return;
    }
    vkCmdBindIndexBuffer(commands, d->mesh->memory->buffer, d->mesh->corners_at, VK_INDEX_TYPE_UINT32);
    vkCmdDrawIndexed(commands, d->count, 1, d->first, 0, 0);
}

static VkShaderModule compile(const uint32_t *code, size_t size) {
    VkShaderModuleCreateInfo wanted = {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = size, .pCode = code};
    VkShaderModule made;
    vulkan_check(vkCreateShaderModule(vulkan.device, &wanted, NULL, &made), "take a shader");
    return made;
}

// ---- Drawing ----------------------------------------------------------------------------------------------------------------------

static VkBlendFactor factor(uint8_t f) {
    switch ((Factor)f) {
    case FACTOR_ZERO: return VK_BLEND_FACTOR_ZERO;
    case FACTOR_ONE: return VK_BLEND_FACTOR_ONE;
    case FACTOR_SOURCE_ALPHA: return VK_BLEND_FACTOR_SRC_ALPHA;
    case FACTOR_REST_OF_SOURCE_ALPHA: return VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    case FACTOR_TARGET_ALPHA: return VK_BLEND_FACTOR_DST_ALPHA;
    case FACTOR_REST_OF_TARGET_ALPHA: return VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA;
    }
    stop_program("no blend factor %d", f);
}

typedef enum { SHADERS_SHAPE, SHADERS_MESH, SHADERS_LAMPS, SHADERS_SEEN_BY_FLASH, SHADERS_SOLID, SHADERS_SHADOWS } Shaders;

static Shaders shaders_for(const Draw *d) {
    static const Shaders parts[] = {[NO_PART_OF_SHADOWS] = SHADERS_LAMPS, [SEEN_BY_FLASH] = SHADERS_SEEN_BY_FLASH, [SOLID] = SHADERS_SOLID, [SHADOWS_OF_FLASH] = SHADERS_SHADOWS};
    return d->lamps ? parts[d->part_of_shadows] : d->mesh || d->ready ? SHADERS_MESH : SHADERS_SHAPE;
}

static VkPipeline make_pipeline(const DrawSettings *settings, Shaders shaders, bool each_sample, VkSampleCountFlagBits samples, bool window) {
    static const VkBlendOp ways[] = {VK_BLEND_OP_ADD, VK_BLEND_OP_SUBTRACT, VK_BLEND_OP_REVERSE_SUBTRACT};
    static const VkCompareOp tests[] = {VK_COMPARE_OP_NEVER, VK_COMPARE_OP_ALWAYS, VK_COMPARE_OP_GREATER_OR_EQUAL, VK_COMPARE_OP_GREATER};
    static const VkVertexInputBindingDescription vertex = {0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX},
        mesh_vertex = {0, sizeof(MeshVertex), VK_VERTEX_INPUT_RATE_VERTEX};
    static const VkVertexInputAttributeDescription mesh_parts[] = {
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(MeshVertex, place)},
        {1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(MeshVertex, facing)},
        {2, 0, VK_FORMAT_R8G8B8A8_UINT, offsetof(MeshVertex, bones)},
        {3, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(MeshVertex, colour)},
        {4, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(MeshVertex, texture)},
        {5, 0, VK_FORMAT_R32_UINT, offsetof(MeshVertex, blended)},
        {6, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(MeshVertex, weights)},
        {7, 0, VK_FORMAT_R8G8B8A8_UNORM, offsetof(MeshVertex, part)},
    };
    static const VkVertexInputAttributeDescription parts[] = {
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, x)},
        {1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Vertex, s)},
        {2, 0, VK_FORMAT_R8G8B8A8_UNORM, offsetof(Vertex, colour)},
        {3, 0, VK_FORMAT_R32_UINT, offsetof(Vertex, effects)},
    };
    static const VkDynamicState changing[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    Blend blend = settings->blend;
    const bool for_mesh = shaders != SHADERS_SHAPE;
    if (shaders >= SHADERS_LAMPS && !lamps_vertex_code) {
        lamps_vertex_code = compile(mesh_lamps_vert_vulkan, sizeof mesh_lamps_vert_vulkan);
        lamps_fragment_code = compile(mesh_lamps_frag_vulkan, sizeof mesh_lamps_frag_vulkan);
        lamps_samples_code = compile(mesh_lamps_samples_frag_vulkan, sizeof mesh_lamps_samples_frag_vulkan);
    }
    if (shaders >= SHADERS_SEEN_BY_FLASH && !seen_vertex_code) {
        seen_vertex_code = compile(mesh_seen_by_flash_vert_vulkan, sizeof mesh_seen_by_flash_vert_vulkan);
        seen_fragment_code = compile(mesh_seen_by_flash_frag_vulkan, sizeof mesh_seen_by_flash_frag_vulkan);
        solid_code = compile(mesh_solid_frag_vulkan, sizeof mesh_solid_frag_vulkan);
        shadows_code = compile(mesh_shadows_frag_vulkan, sizeof mesh_shadows_frag_vulkan);
    }
    const VkShaderModule vertex_codes[] = {vertex_code, mesh_vertex_code, lamps_vertex_code, seen_vertex_code, lamps_vertex_code, lamps_vertex_code},
        fragment_codes[] = {fragment_code, each_sample ? mesh_samples_code : mesh_fragment_code, each_sample ? lamps_samples_code : lamps_fragment_code,
                            seen_fragment_code, solid_code, shadows_code};
    const VkPipelineShaderStageCreateInfo code[] = {
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT,
         .module = vertex_codes[shaders], .pName = "main"},
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
         .module = fragment_codes[shaders], .pName = "main"},
    };
    const VkPipelineColorBlendAttachmentState colour = {
        .blendEnable = !(blend.way == BLEND_ADD && blend.source == FACTOR_ONE && blend.target == FACTOR_ZERO),
        .srcColorBlendFactor = factor(blend.source), .dstColorBlendFactor = factor(blend.target), .colorBlendOp = ways[blend.way],
        .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE, .dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO, .alphaBlendOp = VK_BLEND_OP_ADD,
        .colorWriteMask = settings->colour_write ? 0xF : 0,
    };
    const VkPipelineRenderingCreateInfo target = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO, .colorAttachmentCount = 1,
        .pColorAttachmentFormats = window ? &VULKAN_WINDOW_FORMAT : &COLOURS, .depthAttachmentFormat = window ? VK_FORMAT_UNDEFINED : VULKAN_DEPTH_FORMAT,
    };
    const VkGraphicsPipelineCreateInfo all = {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, .pNext = vulkan.older ? NULL : &target,
        .renderPass = vulkan.older ? vulkan_older_pass(*target.pColorAttachmentFormats, samples, !window) : VK_NULL_HANDLE,
        .stageCount = COUNT(code), .pStages = code,
        .pVertexInputState = &(VkPipelineVertexInputStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO, .vertexBindingDescriptionCount = 1,
            .pVertexBindingDescriptions = for_mesh ? &mesh_vertex : &vertex,
            .vertexAttributeDescriptionCount = for_mesh ? COUNT(mesh_parts) : COUNT(parts),
            .pVertexAttributeDescriptions = for_mesh ? mesh_parts : parts},
        .pInputAssemblyState = &(VkPipelineInputAssemblyStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST},
        .pViewportState = &(VkPipelineViewportStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .scissorCount = 1},
        .pRasterizationState = &(VkPipelineRasterizationStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
            .lineWidth = 1},
        .pMultisampleState = &(VkPipelineMultisampleStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, .rasterizationSamples = samples},
        .pDepthStencilState = &(VkPipelineDepthStencilStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO, .depthTestEnable = !window,
            .depthWriteEnable = settings->depth_write, .depthCompareOp = tests[settings->depth_test]},
        .pColorBlendState = &(VkPipelineColorBlendStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, .attachmentCount = 1, .pAttachments = &colour},
        .pDynamicState = &(VkPipelineDynamicStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, .dynamicStateCount = COUNT(changing), .pDynamicStates = changing},
        .layout = pipeline_layout,
    };
    VkPipeline made;
    vulkan_check(vkCreateGraphicsPipelines(vulkan.device, VK_NULL_HANDLE, 1, &all, NULL, &made), "take the settings of a draw");
    return made;
}

static VkPipeline pipeline(const DrawSettings *settings, Shaders shaders, bool each_sample, VkSampleCountFlagBits samples, bool window) {
    Blend blend = settings->blend;
    each_sample &= shaders != SHADERS_SHAPE && samples > VK_SAMPLE_COUNT_1_BIT && vulkan.sample_shading;
    unsigned count = samples == VK_SAMPLE_COUNT_8_BIT ? 3u : samples == VK_SAMPLE_COUNT_4_BIT ? 2u : samples == VK_SAMPLE_COUNT_2_BIT ? 1u : 0u;
    unsigned key = blend.way | (unsigned)blend.source << 2 | (unsigned)blend.target << 5 | (unsigned)settings->depth_test << 8 |
                   (unsigned)settings->depth_write << 10 | (unsigned)settings->colour_write << 11 | (unsigned)window << 12 | (unsigned)(shaders & 1) << 13 | (unsigned)each_sample << 14 |
                   count << 15 | (unsigned)(shaders >> 1) << 17;
    if (!pipelines[key])
        pipelines[key] = make_pipeline(settings, shaders, each_sample, samples, window);
    return pipelines[key];
}

// Begins to draw into a picture: from black, or going on with what is there. The depth, and samples, are kept only for a picture that is gone back to.
static void begin_target(const GraphicsTexture *target, const Picture *depth_of, VkCommandBuffer commands, bool from_black, bool new_depth, bool keep) {
    bool many = target->samples > VK_SAMPLE_COUNT_1_BIT, window = target == &window_texture;
    VkRenderingAttachmentInfo colour = {.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageLayout = USE_DRAW.layout,
                                        .imageView = many ? target->many.view : target->colour.view,
                                        .loadOp = from_black ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD,
                                        .storeOp = many && !keep ? VK_ATTACHMENT_STORE_OP_DONT_CARE : VK_ATTACHMENT_STORE_OP_STORE};
    if (many) {
        colour.resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT;
        colour.resolveImageView = target->colour.view;
        colour.resolveImageLayout = USE_DRAW.layout;
    }
    VkRenderingAttachmentInfo depth = {.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = depth_of->view,
                                       .imageLayout = USE_DEPTH.layout, .loadOp = new_depth ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD,
                                       .storeOp = keep ? VK_ATTACHMENT_STORE_OP_STORE : VK_ATTACHMENT_STORE_OP_DONT_CARE};
    VkRenderingInfo info = {.sType = VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea.extent = {(uint32_t)target->width, (uint32_t)target->height},
                            .layerCount = 1, .colorAttachmentCount = 1, .pColorAttachments = &colour,
                            .pDepthAttachment = depth_of->view ? &depth : NULL};
    if (vulkan.older)
        vulkan_older_begin(commands, &info, window ? VULKAN_WINDOW_FORMAT : COLOURS, target->samples, &batch()->frames);
    else
        vkCmdBeginRendering(commands, &info);
    // Vulkan counts down the screen, the other systems up: a height below 0 turns it round.
    VkViewport view = {0, (float)target->height, (float)target->width, -(float)target->height, 0, 1};
    vkCmdSetViewport(commands, 0, 1, &view);
}

// From being read to being drawn into, and back.
static void open_target(const GraphicsTexture *target, Use from) {
    change_use(target->colour.image, VK_IMAGE_ASPECT_COLOR_BIT, from, USE_DRAW);
    if (target->many.image)
        change_use(target->many.image, VK_IMAGE_ASPECT_COLOR_BIT, USE_DRAW, USE_DRAW);
}

static void close_target(const GraphicsTexture *target) { change_use(target->colour.image, VK_IMAGE_ASPECT_COLOR_BIT, USE_DRAW, USE_READ); }

// Ends the drawing into one picture and goes on in the other. The one left can then be used as a texture.
static void change_target(VkCommandBuffer commands, const GraphicsTexture *from, const GraphicsTexture *to, const Picture *depth, bool from_black) {
    vkCmdEndRendering(commands);
    close_target(from);
    open_target(to, USE_READ);
    change_use(depth->image, VK_IMAGE_ASPECT_DEPTH_BIT, USE_DEPTH, USE_DEPTH);
    begin_target(to, depth, commands, from_black, false, true);
}

static void draw(const DrawList *list) {
    GraphicsTexture *target = list->target;
    const Meshes *meshes = list->meshes;
    bool window = target == &window_texture;
    VkCommandBuffer commands = batch()->commands;
    // The window's picture is waited for at this stage too (send), so the change must not begin before it.
    open_target(target, window ? (Use){USE_NEW.layout, USE_DRAW.stage, 0} : USE_READ);
    if (!window)
        change_use(target->depth.image, VK_IMAGE_ASPECT_DEPTH_BIT, USE_DEPTH, USE_DEPTH);
    Memory *corners = list->vertex_count ? memory_once(list->vertex_count * sizeof *list->vertices, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT) : NULL;
    if (corners)
        memcpy(corners->at, list->vertices, list->vertex_count * sizeof *list->vertices);
    Memory *ready = meshes && meshes->block_count ? fill_meshes(meshes) : NULL;
    begin_target(target, &target->depth, commands, !list->goes_on, true, list->second != NULL);
    const GraphicsTexture *into = target;
    bool second_is_new = true;                  // black at first: soft shadows also look at the dots beside the shown picture
    for (uint32_t i = 0; i < list->draw_count; i++) {
        const Draw *d = &list->draws[i];
        const GraphicsTexture *texture = d->texture ? d->texture : no_texture;
        if (!d->count || !d->scissor.width || !d->scissor.height)
            continue;
        const GraphicsTexture *wanted = d->into_second ? list->second : target;
        if (wanted != into) {
            change_target(commands, into, wanted, &target->depth, d->into_second && second_is_new);
            second_is_new = false;
            into = wanted;
        }
        vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS,
                          pipeline(&d->settings, shaders_for(d), d->each_sample, window ? VK_SAMPLE_COUNT_1_BIT : target->samples, window));
        vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_layout, 0, 1, &texture->sets[d->sampling], 0, NULL);
        if (d->lamps) {
            const GraphicsTexture *seen = list->shadows ? list->shadows : no_texture;
            vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_layout, 2, 1, &seen->sets[SAMPLING_CLAMPS], 0, NULL);
        }
        vkCmdSetScissor(commands, 0, 1, &(VkRect2D){{d->scissor.x, d->scissor.y}, {(uint32_t)d->scissor.width, (uint32_t)d->scissor.height}});
        if (d->mesh || d->ready) {
            draw_mesh(commands, d, ready);
        } else {
            vkCmdBindVertexBuffers(commands, 0, 1, &corners->buffer, &(VkDeviceSize){0});
            vkCmdDraw(commands, d->count, 1, d->first, 0);
        }
    }
    if (into != target)
        change_target(commands, into, target, &target->depth, false);
    vkCmdEndRendering(commands);
    if (window)
        return;
    close_target(target);
    send(false);
}

static VkPipeline filter_pipeline(Filter filter) {
    static const struct { const uint32_t *code; size_t size; } texts[] = {
        [FILTER_SCALE] = {filter_scale_frag_vulkan, sizeof filter_scale_frag_vulkan},
        [FILTER_EDGES] = {filter_edges_frag_vulkan, sizeof filter_edges_frag_vulkan},
        [FILTER_WEIGHTS] = {filter_weights_frag_vulkan, sizeof filter_weights_frag_vulkan},
        [FILTER_MIX] = {filter_mix_frag_vulkan, sizeof filter_mix_frag_vulkan},
        [FILTER_LIGHT] = {filter_light_frag_vulkan, sizeof filter_light_frag_vulkan},
        [FILTER_ALLOWED] = {filter_allowed_frag_vulkan, sizeof filter_allowed_frag_vulkan},
        [FILTER_CALM] = {filter_calm_frag_vulkan, sizeof filter_calm_frag_vulkan},
        [FILTER_FINISH] = {filter_finish_frag_vulkan, sizeof filter_finish_frag_vulkan}};
    static const VkDynamicState changing[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    if (filters[filter])
        return filters[filter];
    const VkPipelineShaderStageCreateInfo code[] = {
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = filter_vertex_code, .pName = "main"},
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
         .module = compile(texts[filter].code, texts[filter].size), .pName = "main"},
    };
    const VkPipelineColorBlendAttachmentState colour = {.colorWriteMask = 0xF};
    const VkPipelineRenderingCreateInfo target = {.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO, .colorAttachmentCount = 1,
                                                  .pColorAttachmentFormats = &COLOURS};
    const VkGraphicsPipelineCreateInfo all = {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, .pNext = vulkan.older ? NULL : &target,
        .renderPass = vulkan.older ? vulkan_older_pass(COLOURS, VK_SAMPLE_COUNT_1_BIT, false) : VK_NULL_HANDLE,
        .stageCount = COUNT(code), .pStages = code,
        .pVertexInputState = &(VkPipelineVertexInputStateCreateInfo){.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO},
        .pInputAssemblyState = &(VkPipelineInputAssemblyStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST},
        .pViewportState = &(VkPipelineViewportStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .scissorCount = 1},
        .pRasterizationState = &(VkPipelineRasterizationStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, .lineWidth = 1},
        .pMultisampleState = &(VkPipelineMultisampleStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT},
        .pColorBlendState = &(VkPipelineColorBlendStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, .attachmentCount = 1, .pAttachments = &colour},
        .pDynamicState = &(VkPipelineDynamicStateCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, .dynamicStateCount = COUNT(changing), .pDynamicStates = changing},
        .layout = filter_layout,
    };
    vulkan_check(vkCreateGraphicsPipelines(vulkan.device, VK_NULL_HANDLE, 1, &all, NULL, &filters[filter]), "take a filter");
    return filters[filter];
}

static void filter(Filter filter, GraphicsTexture *target, GraphicsTexture *const sources[FILTER_SOURCES], const float constants[FILTER_NUMBERS]) {
    Batch *b = batch();
    if (b->filters == FILTERS_A_BATCH)
        stop_program("over %d filters for one picture", FILTERS_A_BATCH);
    const VkDescriptorSet sets[] = {b->filter_sources[b->filters], b->filter_constants[b->filters]};
    b->filters++;
    for (uint32_t i = 0; i < FILTER_SOURCES; i++)
        put_texture(sets[0], i, linear, sources[i] ? sources[i] : no_texture);
    Memory *numbers = memory_once(FILTER_NUMBERS * sizeof *constants, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    memcpy(numbers->at, constants, FILTER_NUMBERS * sizeof *constants);
    const VkDescriptorBufferInfo part = {numbers->buffer, 0, FILTER_NUMBERS * sizeof *constants};
    VkWriteDescriptorSet write = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = sets[1], .descriptorCount = 1,
                                  .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, .pBufferInfo = &part};
    vkUpdateDescriptorSets(vulkan.device, 1, &write, 0, NULL);
    open_target(target, USE_READ);
    static const Picture no_depth;
    GraphicsTexture plain = *target;          // a filter has no samples of its own: it fills the picture itself
    plain.samples = VK_SAMPLE_COUNT_1_BIT;
    begin_target(&plain, &no_depth, b->commands, true, false, true);
    static const uint32_t offsets[3] = {0, 0, 0};
    vkCmdBindPipeline(b->commands, VK_PIPELINE_BIND_POINT_GRAPHICS, filter_pipeline(filter));
    vkCmdBindDescriptorSets(b->commands, VK_PIPELINE_BIND_POINT_GRAPHICS, filter_layout, 0, COUNT(sets), sets, COUNT(offsets), offsets);
    vkCmdSetScissor(b->commands, 0, 1, &(VkRect2D){{0, 0}, {(uint32_t)target->width, (uint32_t)target->height}});
    vkCmdDraw(b->commands, 3, 1, 0, 0);
    vkCmdEndRendering(b->commands);
    close_target(target);
}

static GraphicsTexture *window_target(int32_t *width, int32_t *height) {
    if (!vulkan_window_next(batch()->window_ready, &window_picture, width, height))
        return NULL;
    window_texture.colour.image = window_picture.image;
    window_texture.colour.view = window_picture.view;
    window_texture.width = *width;
    window_texture.height = *height;
    window_texture.samples = VK_SAMPLE_COUNT_1_BIT;
    return &window_texture;
}

static void show(void) {
    change_use(window_picture.image, VK_IMAGE_ASPECT_COLOR_BIT, USE_DRAW, USE_SHOW);
    send(true);
    vulkan_window_show(&window_picture);
}

static void read_target(GraphicsTexture *t, void *dots) {
    size_t size = (size_t)t->width * (size_t)t->height * 4;
    Memory *m = memory_once(size, VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    VkBufferImageCopy all = whole(t);
    change_use(t->colour.image, VK_IMAGE_ASPECT_COLOR_BIT, USE_READ, USE_COPY);
    vkCmdCopyImageToBuffer(batch()->commands, t->colour.image, USE_COPY.layout, m->buffer, 1, &all);
    change_use(t->colour.image, VK_IMAGE_ASPECT_COLOR_BIT, USE_COPY, USE_READ);
    VkMemoryBarrier2 for_processor = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2, .srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
                                      .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT, .dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT,
                                      .dstAccessMask = VK_ACCESS_2_HOST_READ_BIT};
    vkCmdPipelineBarrier2(batch()->commands, &(VkDependencyInfo){.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1,
                                                                 .pMemoryBarriers = &for_processor});
    vulkan_check(vkWaitForFences(vulkan.device, 1, &send(false)->done, VK_TRUE, UINT64_MAX), "wait for the card");
    memcpy(dots, m->at, size);
}

// ---- Start ------------------------------------------------------------------------------------------------------------------------

static void make_batches(void) {
    for (int i = 0; i < BATCHES; i++) {
        Batch *b = &batches[i];
        VkCommandPoolCreateInfo pool = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .queueFamilyIndex = vulkan.queue_family};
        vulkan_check(vkCreateCommandPool(vulkan.device, &pool, NULL, &b->pool), "make a batch");
        VkCommandBufferAllocateInfo commands = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = b->pool,
                                                .commandBufferCount = 1};
        vulkan_check(vkAllocateCommandBuffers(vulkan.device, &commands, &b->commands), "make a batch");
        VkFenceCreateInfo fence = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, .flags = VK_FENCE_CREATE_SIGNALED_BIT};
        vulkan_check(vkCreateFence(vulkan.device, &fence, NULL, &b->done), "make a fence");
        VkSemaphoreCreateInfo semaphore = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        vulkan_check(vkCreateSemaphore(vulkan.device, &semaphore, NULL, &b->window_ready), "make a semaphore");
    }
}

static VkSampler new_sampler(VkFilter smoothing, VkSamplerAddressMode past_edge, bool for_distance) {
    VkSamplerCreateInfo wanted = {
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO, .magFilter = smoothing, .minFilter = smoothing, .addressModeU = past_edge,
        .addressModeV = past_edge, .addressModeW = past_edge, .mipmapMode = for_distance ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST,
        .maxLod = for_distance ? VK_LOD_CLAMP_NONE : 0, .anisotropyEnable = for_distance && vulkan.most_looks > 1,
        .maxAnisotropy = vulkan.most_looks < 16 ? vulkan.most_looks : 16};
    VkSampler made;
    vulkan_check(vkCreateSampler(vulkan.device, &wanted, NULL, &made), "make a sampler");
    return made;
}

static void make_samplers(void) {
    nearest = new_sampler(VK_FILTER_NEAREST, VK_SAMPLER_ADDRESS_MODE_REPEAT, false);
    linear = new_sampler(VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, false);
    smooth[SAMPLING_REPEATS] = new_sampler(VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_REPEAT, true);
    smooth[SAMPLING_CLAMPS] = new_sampler(VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, true);
}

// The layout of the filters' sources, and their sets for each batch. Their constants have the layout of a mesh's.
static void make_filter_sets(void) {
    VkDescriptorSetLayoutBinding sources[FILTER_SOURCES];
    for (uint32_t i = 0; i < FILTER_SOURCES; i++)
        sources[i] = (VkDescriptorSetLayoutBinding){i, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL};
    VkDescriptorSetLayoutCreateInfo layout = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = FILTER_SOURCES,
                                              .pBindings = sources};
    vulkan_check(vkCreateDescriptorSetLayout(vulkan.device, &layout, NULL, &filter_set_layout), "describe a filter's sources");
    const VkDescriptorSetLayout both[] = {filter_set_layout, mesh_set_layout};
    VkPipelineLayoutCreateInfo sets = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = COUNT(both), .pSetLayouts = both};
    vulkan_check(vkCreatePipelineLayout(vulkan.device, &sets, NULL, &filter_layout), "describe the filters");
    for (int i = 0; i < BATCHES; i++)
        for (int k = 0; k < FILTERS_A_BATCH; k++) {
            batches[i].filter_sources[k] = new_set(filter_set_layout);
            batches[i].filter_constants[k] = new_set(mesh_set_layout);
        }
}

static bool start(bool with_window) {
    if (!vulkan_start(with_window))
        return false;
    make_batches();
    make_samplers();
    VkDescriptorSetLayoutBinding texture = {.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1,
                                            .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT};
    VkDescriptorSetLayoutCreateInfo layout = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 1,
                                              .pBindings = &texture};
    vulkan_check(vkCreateDescriptorSetLayout(vulkan.device, &layout, NULL, &set_layout), "describe a shader's texture");
    const VkDescriptorSetLayoutBinding mesh_parts[] = {
        {0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, NULL},
        {1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1, VK_SHADER_STAGE_VERTEX_BIT, NULL},
        {2, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, NULL},
    };
    VkDescriptorSetLayoutCreateInfo mesh_layout = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
                                                   .bindingCount = COUNT(mesh_parts), .pBindings = mesh_parts};
    vulkan_check(vkCreateDescriptorSetLayout(vulkan.device, &mesh_layout, NULL, &mesh_set_layout), "describe a mesh's constants");
    const VkDescriptorPoolSize most[] = {
        {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 2 * MOST_TEXTURES + BATCHES * FILTERS_A_BATCH * FILTER_SOURCES},
        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, BATCHES * (1 + FILTERS_A_BATCH) * COUNT(mesh_parts)}};
    VkDescriptorPoolCreateInfo pool = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
                                       .flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT, .maxSets = 2 * MOST_TEXTURES + BATCHES * (1 + 2 * FILTERS_A_BATCH),
                                       .poolSizeCount = COUNT(most), .pPoolSizes = most};
    vulkan_check(vkCreateDescriptorPool(vulkan.device, &pool, NULL, &set_pool), "make the list of textures");
    for (int i = 0; i < BATCHES; i++) {
        VkDescriptorSetAllocateInfo wanted = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = set_pool,
                                              .descriptorSetCount = 1, .pSetLayouts = &mesh_set_layout};
        vulkan_check(vkAllocateDescriptorSets(vulkan.device, &wanted, &batches[i].meshes), "list the meshes' constants");
    }
    const VkDescriptorSetLayout all[] = {set_layout, mesh_set_layout, set_layout};      // the last for what a flash sees
    VkPipelineLayoutCreateInfo sets = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = COUNT(all),
                                       .pSetLayouts = all};
    vulkan_check(vkCreatePipelineLayout(vulkan.device, &sets, NULL, &pipeline_layout), "describe the shaders");
    vertex_code = compile(shape_vert_vulkan, sizeof shape_vert_vulkan);
    fragment_code = compile(shape_frag_vulkan, sizeof shape_frag_vulkan);
    mesh_vertex_code = compile(mesh_vert_vulkan, sizeof mesh_vert_vulkan);
    mesh_fragment_code = compile(mesh_frag_vulkan, sizeof mesh_frag_vulkan);
    mesh_samples_code = compile(mesh_samples_frag_vulkan, sizeof mesh_samples_frag_vulkan);
    filter_vertex_code = compile(filter_vert_vulkan, sizeof filter_vert_vulkan);
    make_filter_sets();
    no_texture = make_texture(1, 1, 1, (const uint8_t[4]){0});
    return true;
}

const Graphics vulkan_graphics = {
    .name = "vulkan", .start = start, .make_texture = make_texture, .make_target = make_target, .samples = samples, .window_target = window_target,
    .free_texture = free_texture, .make_mesh = make_mesh, .free_mesh = free_mesh, .draw = draw, .filter = filter, .set_vsync = vulkan_window_set_vsync,
    .show = show, .end_picture = end_picture, .is_busy = is_busy, .busy_while_it_waits = true, .read = read_target,
};
