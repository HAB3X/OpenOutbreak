// The graphics layer on Apple's Metal.
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>

#include <stdatomic.h>
#include <stddef.h>

#include "../platform/port.h"
#include "../platform/window.h"
#include "graphics.h"
#include "mesh_block.h"
#include "shaders.h"

struct GraphicsTexture {
    id<MTLTexture> colour, depth;        // depth only for a target that is not the window's
    id<MTLTexture> many;                 // of a target with samples: them. `colour` has their mix
};

struct GraphicsMesh {
    id<MTLBuffer> vertices, corners;
};

// Where the converted mesh shaders look for their data. The numbers come from the order of the bindings in shaders/mesh.*.
enum { VERTEX_BONES = 0, VERTEX_BLOCK = 1, VERTEX_CORNERS = 2, FRAGMENT_BLOCK = 0, FRAGMENT_LAMPS = 1 };
// The same for the shaders with lamps, mesh_lamps.* and mesh_seen_by_flash.*.
enum { LIT_BONES = 0, LIT_LAMPS = 1, LIT_BLOCK = 2, LIT_CORNERS = 3 };
enum { OFFSET_STEP = 256 };              // a block in a buffer may start at multiples of this on every Mac
enum { PIPELINES = 1 << 16, DEPTH_STATES = 1 << 3 };

static id<MTLDevice> device;
static id<MTLCommandQueue> queue;
static _Atomic int unfinished;           // pictures the card still has
static _Atomic uint64_t worked_us;       // by the card; it tells from a thread of its own
static id<MTLFunction> vertex_code, fragment_code, mesh_vertex_code, mesh_fragment_code, mesh_samples_code, filter_vertex_code;
static id<MTLFunction> lamps_vertex_code, lamps_fragment_code, lamps_samples_code, seen_vertex_code, seen_fragment_code, solid_code, shadows_code;     // made when they are first asked for
static id<MTLSamplerState> samplers[2], linear;     // by Sampling. Most shaders read dots themselves, but their converted form still names one
static id<MTLRenderPipelineState> filters[FILTERS];
static id<MTLRenderPipelineState> pipelines[PIPELINES];
static id<MTLDepthStencilState> depth_states[DEPTH_STATES];
static id<MTLTexture> no_texture;
static CAMetalLayer *layer;
static id<CAMetalDrawable> drawable;
static GraphicsTexture window_texture;

// Metal calls this for one batch after the other. The card begins a batch before the last one is done, so only the time past that one's end is new.
static void add_work(double from, double to) {
    static double worked_until;
    if (to <= worked_until)
        return;
    worked_us += (uint64_t)((to - (from > worked_until ? from : worked_until)) * 1e6);
    worked_until = to;
}

static id<MTLFunction> compile(const char *text) {
    NSError *error = nil;
    id<MTLLibrary> library = [device newLibraryWithSource:@(text) options:nil error:&error];
    if (!library)
        stop_program("Metal refused a shader: %s", error.localizedDescription.UTF8String);
    return [library newFunctionWithName:@"main0"];
}

static id<MTLTexture> new_texture(MTLPixelFormat format, int32_t width, int32_t height, int32_t levels, int32_t samples, MTLTextureUsage usage,
                                  MTLStorageMode storage) {
    // Not by texture2DDescriptor...: what that gives is freed by a pool, and the game asks for textures where there is none.
    MTLTextureDescriptor *kind = [MTLTextureDescriptor new];
    kind.textureType = samples > 1 ? MTLTextureType2DMultisample : MTLTextureType2D;
    kind.sampleCount = (NSUInteger)samples;
    kind.pixelFormat = format;
    kind.width = (NSUInteger)width;
    kind.height = (NSUInteger)height;
    kind.mipmapLevelCount = (NSUInteger)levels;
    kind.usage = usage;
    kind.storageMode = storage;
    id<MTLTexture> made = [device newTextureWithDescriptor:kind];
    if (!made)
        stop_program("Metal gave no memory for a picture of %d by %d dots", width, height);
    return made;
}

static id<MTLSamplerState> new_sampler(MTLSamplerAddressMode past_edge, bool for_distance) {
    enum { MOST_LOOKS = 16 };            // along the direction in which the texture is seen flattest
    MTLSamplerDescriptor *kind = [MTLSamplerDescriptor new];
    kind.minFilter = kind.magFilter = MTLSamplerMinMagFilterLinear;
    kind.mipFilter = for_distance ? MTLSamplerMipFilterLinear : MTLSamplerMipFilterNotMipmapped;
    kind.maxAnisotropy = for_distance ? MOST_LOOKS : 1;
    kind.sAddressMode = kind.tAddressMode = past_edge;
    return [device newSamplerStateWithDescriptor:kind];
}

static bool start(bool with_window) {
    device = MTLCreateSystemDefaultDevice();
    if (!device) {
        log_line("graphics: this Mac has no Metal");
        return false;
    }
    queue = [device newCommandQueue];
    vertex_code = compile(shape_vert_metal);
    fragment_code = compile(shape_frag_metal);
    mesh_vertex_code = compile(mesh_vert_metal);
    mesh_fragment_code = compile(mesh_frag_metal);
    mesh_samples_code = compile(mesh_samples_frag_metal);
    filter_vertex_code = compile(filter_vert_metal);
    samplers[SAMPLING_REPEATS] = new_sampler(MTLSamplerAddressModeRepeat, true);
    samplers[SAMPLING_CLAMPS] = new_sampler(MTLSamplerAddressModeClampToEdge, true);
    linear = new_sampler(MTLSamplerAddressModeClampToEdge, false);
    no_texture = new_texture(MTLPixelFormatRGBA8Unorm, 1, 1, 1, 1, MTLTextureUsageShaderRead, MTLStorageModePrivate);
    if (with_window) {
        layer = (__bridge CAMetalLayer *)window_metal_layer();
        layer.device = device;
        layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
        layer.displaySyncEnabled = YES;
        CGColorSpaceRef colours = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);     // or a wide-colour screen makes all too vivid
        layer.colorspace = colours;
        CGColorSpaceRelease(colours);
    }
    log_line("graphics: Metal on %s", device.name.UTF8String);
    return true;
}

static GraphicsTexture *new_record(void) {
    GraphicsTexture *texture = (GraphicsTexture *)calloc(1, sizeof *texture);
    if (!texture)
        stop_program("no memory for a texture's record");
    return texture;
}

// The game asks for textures and meshes where there is no release pool, so each of these has its own.
static GraphicsTexture *make_texture(int32_t width, int32_t height, int32_t levels, const void *dots) {
    @autoreleasepool {
        GraphicsTexture *texture = new_record();
        // Memory the processor can write is shared on Apple's chips; a card of its own needs the copy Metal manages.
        MTLStorageMode storage = device.hasUnifiedMemory ? MTLStorageModeShared : MTLStorageModeManaged;
        texture->colour = new_texture(MTLPixelFormatRGBA8Unorm, width, height, levels, 1, MTLTextureUsageShaderRead, storage);
        const uint8_t *from = dots;
        for (NSUInteger level = 0, w = (NSUInteger)width, h = (NSUInteger)height; level < (NSUInteger)levels; level++) {
            [texture->colour replaceRegion:MTLRegionMake2D(0, 0, w, h) mipmapLevel:level withBytes:from bytesPerRow:w * 4];
            from += w * h * 4;
            w = w > 1 ? w / 2 : 1;
            h = h > 1 ? h / 2 : 1;
        }
        return texture;
    }
}

static bool reads_packed(void) { return device.supportsBCTextureCompression; }

static GraphicsTexture *make_packed_texture(PackedForm form, int32_t width, int32_t height, int32_t levels, const void *data) {
    @autoreleasepool {
        GraphicsTexture *texture = new_record();
        MTLStorageMode storage = device.hasUnifiedMemory ? MTLStorageModeShared : MTLStorageModeManaged;
        texture->colour = new_texture(form == PACKED_BC1 ? MTLPixelFormatBC1_RGBA : MTLPixelFormatBC3_RGBA, width, height, levels, 1,
                                      MTLTextureUsageShaderRead, storage);
        const uint8_t *from = data;
        for (NSUInteger level = 0, w = (NSUInteger)width, h = (NSUInteger)height; level < (NSUInteger)levels; level++) {
            NSUInteger row = (w + 3) / 4 * (form == PACKED_BC1 ? 8 : 16);
            [texture->colour replaceRegion:MTLRegionMake2D(0, 0, w, h) mipmapLevel:level withBytes:from bytesPerRow:row];
            from += row * ((h + 3) / 4);
            w = w > 1 ? w / 2 : 1;
            h = h > 1 ? h / 2 : 1;
        }
        return texture;
    }
}

static int32_t samples(int32_t wanted) {
    int32_t has = wanted;
    while (has > 1 && ![device supportsTextureSampleCount:(NSUInteger)has])
        has /= 2;
    static int32_t said;
    if (has != wanted && said != wanted) {
        said = wanted;
        log_line("graphics: this card has no %d samples for a dot; %d are used", wanted, has);
    }
    return has;
}

static GraphicsTexture *make_target(int32_t width, int32_t height, int32_t count) {
    @autoreleasepool {
        GraphicsTexture *texture = new_record();
        texture->colour = new_texture(MTLPixelFormatRGBA8Unorm, width, height, 1, 1, MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget,
                                      MTLStorageModePrivate);
        if (count > 1)
            texture->many = new_texture(MTLPixelFormatRGBA8Unorm, width, height, 1, count, MTLTextureUsageRenderTarget, MTLStorageModePrivate);
        if (count)
            texture->depth = new_texture(MTLPixelFormatDepth32Float, width, height, 1, count, MTLTextureUsageRenderTarget, MTLStorageModePrivate);
        return texture;
    }
}

static void set_vsync(VSync way, bool late) {
    BOOL waits = way == VSYNC_ON || (way == VSYNC_ADAPTIVE && !late);
    if (layer.displaySyncEnabled != waits)
        layer.displaySyncEnabled = waits;
}

static GraphicsTexture *window_target(int32_t *width, int32_t *height) {
    window_size(width, height);
    if (*width <= 0 || *height <= 0)
        return NULL;
    layer.drawableSize = CGSizeMake(*width, *height);
    drawable = [layer nextDrawable];
    if (!drawable)
        return NULL;
    window_texture.colour = drawable.texture;
    return &window_texture;
}

// Metal itself keeps what a command still needs.
static void free_texture(GraphicsTexture *texture) {
    @autoreleasepool {
        texture->colour = nil;
        texture->depth = nil;
        texture->many = nil;
        free(texture);
    }
}

static id<MTLBuffer> new_buffer(const void *data, size_t size) {
    id<MTLBuffer> made = [device newBufferWithBytes:data length:size options:0];
    if (!made)
        stop_program("Metal gave no memory for %zu bytes of a picture's data", size);
    return made;
}

// A mesh without a triangle has no buffers.
static GraphicsMesh *make_mesh(const MeshVertex *vertices, uint32_t vertex_count, const uint32_t *corners, uint32_t corner_count) {
    @autoreleasepool {
        GraphicsMesh *mesh = (GraphicsMesh *)calloc(1, sizeof *mesh);
        if (!mesh)
            stop_program("no memory for a mesh's record");
        if (corner_count) {
            mesh->vertices = new_buffer(vertices, vertex_count * sizeof *vertices);
            mesh->corners = new_buffer(corners, corner_count * sizeof *corners);
        }
        return mesh;
    }
}

static void free_mesh(GraphicsMesh *mesh) {
    @autoreleasepool {
        mesh->vertices = nil;
        mesh->corners = nil;
        free(mesh);
    }
}

static MTLBlendFactor factor(uint8_t f) {
    switch ((Factor)f) {
    case FACTOR_ZERO: return MTLBlendFactorZero;
    case FACTOR_ONE: return MTLBlendFactorOne;
    case FACTOR_SOURCE_ALPHA: return MTLBlendFactorSourceAlpha;
    case FACTOR_REST_OF_SOURCE_ALPHA: return MTLBlendFactorOneMinusSourceAlpha;
    case FACTOR_TARGET_ALPHA: return MTLBlendFactorDestinationAlpha;
    case FACTOR_REST_OF_TARGET_ALPHA: return MTLBlendFactorOneMinusDestinationAlpha;
    }
    stop_program("no blend factor %d", f);
}

typedef struct VertexPart { MTLVertexFormat format; size_t offset; } VertexPart;
static const VertexPart shape_parts[] = {
    {MTLVertexFormatFloat3, offsetof(Vertex, x)},
    {MTLVertexFormatFloat2, offsetof(Vertex, s)},
    {MTLVertexFormatUChar4Normalized, offsetof(Vertex, colour)},
    {MTLVertexFormatUInt, offsetof(Vertex, effects)},
};
static const VertexPart mesh_parts[] = {
    {MTLVertexFormatFloat3, offsetof(MeshVertex, place)},
    {MTLVertexFormatFloat3, offsetof(MeshVertex, facing)},
    {MTLVertexFormatUChar4, offsetof(MeshVertex, bones)},
    {MTLVertexFormatFloat4, offsetof(MeshVertex, colour)},
    {MTLVertexFormatFloat2, offsetof(MeshVertex, texture)},
    {MTLVertexFormatUInt, offsetof(MeshVertex, blended)},
    {MTLVertexFormatFloat4, offsetof(MeshVertex, weights)},
    {MTLVertexFormatUChar4Normalized, offsetof(MeshVertex, part)},
};

static MTLVertexDescriptor *vertex_layout(const VertexPart *parts, unsigned count, size_t size, unsigned buffer) {
    MTLVertexDescriptor *made = [MTLVertexDescriptor vertexDescriptor];
    for (unsigned i = 0; i < count; i++) {
        made.attributes[i].format = parts[i].format;
        made.attributes[i].offset = parts[i].offset;
        made.attributes[i].bufferIndex = buffer;
    }
    made.layouts[buffer].stride = size;
    return made;
}

typedef enum { SHADERS_SHAPE, SHADERS_MESH, SHADERS_LAMPS, SHADERS_SEEN_BY_FLASH, SHADERS_SOLID, SHADERS_SHADOWS } Shaders;

static Shaders shaders_for(const Draw *d) {
    static const Shaders parts[] = {[NO_PART_OF_SHADOWS] = SHADERS_LAMPS, [SEEN_BY_FLASH] = SHADERS_SEEN_BY_FLASH, [SOLID] = SHADERS_SOLID, [SHADOWS_OF_FLASH] = SHADERS_SHADOWS};
    return d->lamps ? parts[d->part_of_shadows] : d->mesh || d->ready ? SHADERS_MESH : SHADERS_SHAPE;
}

static void set_shaders(MTLRenderPipelineDescriptor *kind, Shaders shaders, bool each_sample) {
    if (shaders >= SHADERS_LAMPS && !lamps_vertex_code) {
        lamps_vertex_code = compile(mesh_lamps_vert_metal);
        lamps_fragment_code = compile(mesh_lamps_frag_metal);
        lamps_samples_code = compile(mesh_lamps_samples_frag_metal);
    }
    if (shaders >= SHADERS_SEEN_BY_FLASH && !seen_vertex_code) {
        seen_vertex_code = compile(mesh_seen_by_flash_vert_metal);
        seen_fragment_code = compile(mesh_seen_by_flash_frag_metal);
        solid_code = compile(mesh_solid_frag_metal);
        shadows_code = compile(mesh_shadows_frag_metal);
    }
    const id<MTLFunction> vertex[] = {vertex_code, mesh_vertex_code, lamps_vertex_code, seen_vertex_code, lamps_vertex_code, lamps_vertex_code};
    const id<MTLFunction> fragment[] = {fragment_code, each_sample ? mesh_samples_code : mesh_fragment_code, each_sample ? lamps_samples_code : lamps_fragment_code,
                                       seen_fragment_code, solid_code, shadows_code};
    kind.vertexFunction = vertex[shaders];
    kind.fragmentFunction = fragment[shaders];
}

static id<MTLRenderPipelineState> pipeline(const DrawSettings *settings, Shaders shaders, bool each_sample, const GraphicsTexture *target) {
    static const MTLBlendOperation ways[] = {MTLBlendOperationAdd, MTLBlendOperationSubtract, MTLBlendOperationReverseSubtract};
    Blend blend = settings->blend;
    bool whole = target->depth != nil;
    NSUInteger count = target->many ? target->many.sampleCount : 1;
    each_sample &= count > 1;
    unsigned key = blend.way | (unsigned)blend.source << 2 | (unsigned)blend.target << 5 | (unsigned)settings->colour_write << 8 |
                   (unsigned)whole << 9 | (unsigned)(shaders & 1) << 10 | (unsigned)each_sample << 11 |
                   (count == 1 ? 0u : count == 2 ? 1u : count == 4 ? 2u : 3u) << 12 |
                   (unsigned)(shaders >> 1) << 14;
    if (pipelines[key])
        return pipelines[key];
    MTLRenderPipelineDescriptor *kind = [MTLRenderPipelineDescriptor new];
    set_shaders(kind, shaders, each_sample);
    kind.rasterSampleCount = count;
    kind.vertexDescriptor = shaders != SHADERS_SHAPE ? vertex_layout(mesh_parts, COUNT(mesh_parts), sizeof(MeshVertex), shaders == SHADERS_MESH ? VERTEX_CORNERS : LIT_CORNERS)
                                     : vertex_layout(shape_parts, COUNT(shape_parts), sizeof(Vertex), 0);
    kind.depthAttachmentPixelFormat = whole ? target->depth.pixelFormat : MTLPixelFormatInvalid;
    MTLRenderPipelineColorAttachmentDescriptor *colour = kind.colorAttachments[0];
    colour.pixelFormat = target->colour.pixelFormat;
    colour.writeMask = settings->colour_write ? MTLColorWriteMaskAll : MTLColorWriteMaskNone;
    colour.blendingEnabled = !(blend.way == BLEND_ADD && blend.source == FACTOR_ONE && blend.target == FACTOR_ZERO);
    colour.rgbBlendOperation = ways[blend.way];
    colour.sourceRGBBlendFactor = factor(blend.source);
    colour.destinationRGBBlendFactor = factor(blend.target);
    colour.sourceAlphaBlendFactor = MTLBlendFactorOne;
    colour.destinationAlphaBlendFactor = MTLBlendFactorZero;
    NSError *error = nil;
    pipelines[key] = [device newRenderPipelineStateWithDescriptor:kind error:&error];
    if (!pipelines[key])
        stop_program("Metal refused the settings of a draw: %s", error.localizedDescription.UTF8String);
    return pipelines[key];
}

static id<MTLDepthStencilState> depth_state(const DrawSettings *settings) {
    static const MTLCompareFunction tests[] = {MTLCompareFunctionNever, MTLCompareFunctionAlways, MTLCompareFunctionGreaterEqual,
                                               MTLCompareFunctionGreater};
    unsigned key = settings->depth_test | (unsigned)settings->depth_write << 2;
    if (!depth_states[key]) {
        MTLDepthStencilDescriptor *kind = [MTLDepthStencilDescriptor new];
        kind.depthCompareFunction = tests[settings->depth_test];
        kind.depthWriteEnabled = settings->depth_write;
        depth_states[key] = [device newDepthStencilStateWithDescriptor:kind];
    }
    return depth_states[key];
}

static NSUInteger step_of(size_t size) { return (size + OFFSET_STEP - 1) / OFFSET_STEP * OFFSET_STEP; }

// Records of one size, each where a shader's block may start.
static id<MTLBuffer> block_buffer(const void *records, uint32_t count, size_t size) {
    id<MTLBuffer> made = [device newBufferWithLength:count * step_of(size) options:MTLResourceStorageModeShared];
    if (!made)
        stop_program("Metal gave no memory for the constants of %u meshes", count);
    for (uint32_t i = 0; i < count; i++)
        memcpy((uint8_t *)made.contents + i * step_of(size), (const uint8_t *)records + i * size, size);
    return made;
}

static void draw_mesh(id<MTLRenderCommandEncoder> encoder, const Draw *d, id<MTLBuffer> blocks, id<MTLBuffer> bones, id<MTLBuffer> lamps, id<MTLBuffer> ready) {
    _Static_assert(BONES * sizeof(Bone) % OFFSET_STEP == 0, "a mesh's bones start at any multiple of their own size");
    [encoder setVertexBuffer:d->ready ? ready : d->mesh->vertices offset:0 atIndex:d->lamps ? LIT_CORNERS : VERTEX_CORNERS];
    [encoder setVertexBuffer:blocks offset:d->block * step_of(sizeof(MeshBlock)) atIndex:d->lamps ? LIT_BLOCK : VERTEX_BLOCK];
    [encoder setFragmentBuffer:blocks offset:d->block * step_of(sizeof(MeshBlock)) atIndex:FRAGMENT_BLOCK];
    [encoder setVertexBuffer:bones offset:bones ? d->bones * sizeof(Bone) : 0 atIndex:d->lamps ? LIT_BONES : VERTEX_BONES];
    if (d->lamps) {
        NSUInteger at = (d->lamps - 1) * step_of(sizeof(MeshLamps));
        [encoder setVertexBuffer:lamps offset:at atIndex:LIT_LAMPS];
        [encoder setFragmentBuffer:lamps offset:at atIndex:FRAGMENT_LAMPS];
    }
    if (d->ready)
        [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:d->first vertexCount:d->count];
    else
        [encoder drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:d->count indexType:MTLIndexTypeUInt32
                           indexBuffer:d->mesh->corners indexBufferOffset:d->first * sizeof(uint32_t)];
}

// Begins to draw into a picture: from black, or going on with what is there. The depth is kept only for a picture that is gone back to.
static id<MTLRenderCommandEncoder> begin_target(id<MTLCommandBuffer> commands, const GraphicsTexture *target, id<MTLTexture> depth, bool from_black,
                                                bool new_depth, bool keep) {
    MTLRenderPassDescriptor *pass = [MTLRenderPassDescriptor renderPassDescriptor];
    pass.colorAttachments[0].texture = target->many ? target->many : target->colour;
    pass.colorAttachments[0].loadAction = from_black ? MTLLoadActionClear : MTLLoadActionLoad;
    if (target->many)
        pass.colorAttachments[0].resolveTexture = target->colour;
    pass.colorAttachments[0].storeAction = !target->many ? MTLStoreActionStore
                                           : keep        ? MTLStoreActionStoreAndMultisampleResolve
                                                         : MTLStoreActionMultisampleResolve;
    pass.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 0);
    pass.depthAttachment.texture = depth;
    pass.depthAttachment.loadAction = new_depth ? MTLLoadActionClear : MTLLoadActionLoad;
    pass.depthAttachment.storeAction = keep ? MTLStoreActionStore : MTLStoreActionDontCare;
    pass.depthAttachment.clearDepth = 0;
    id<MTLRenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor:pass];
    [encoder setFragmentSamplerState:samplers[SAMPLING_REPEATS] atIndex:0];
    [encoder setFrontFacingWinding:MTLWindingCounterClockwise];
    return encoder;
}

static void draw(const DrawList *list) {
    @autoreleasepool {
        const Meshes *meshes = list->meshes;
        id<MTLCommandBuffer> commands = [queue commandBuffer];
        id<MTLRenderCommandEncoder> encoder = begin_target(commands, list->target, list->target->depth, !list->goes_on, true, list->second != NULL);
        bool in_second = false, second_is_new = true;            // black at first: soft shadows also look at the dots beside the shown picture
        uint8_t sampling = SAMPLING_REPEATS;
        id<MTLBuffer> shapes = list->vertex_count ? new_buffer(list->vertices, list->vertex_count * sizeof *list->vertices) : nil;
        id<MTLBuffer> blocks = meshes && meshes->block_count ? block_buffer(meshes->blocks, meshes->block_count, sizeof(MeshBlock)) : nil;
        id<MTLBuffer> lamps = blocks && meshes->lamps_count ? block_buffer(meshes->lamps, meshes->lamps_count, sizeof(MeshLamps)) : nil;
        id<MTLBuffer> ready = blocks && meshes->ready_count ? new_buffer(meshes->ready, meshes->ready_count * sizeof(MeshVertex)) : nil;
        id<MTLBuffer> bones = blocks && meshes->bone_count ? new_buffer(meshes->bones, meshes->bone_count * sizeof(Bone)) : nil;
        for (uint32_t i = 0; i < list->draw_count; i++) {
            const Draw *d = &list->draws[i];
            if (!d->count || !d->scissor.width || !d->scissor.height)
                continue;
            if (d->into_second != in_second) {
                in_second = d->into_second;
                [encoder endEncoding];
                sampling = SAMPLING_REPEATS;
                encoder = begin_target(commands, in_second ? list->second : list->target, list->target->depth, in_second && second_is_new, false, true);
                second_is_new = false;
            }
            [encoder setRenderPipelineState:pipeline(&d->settings, shaders_for(d), d->each_sample, list->target)];
            if (list->target->depth)
                [encoder setDepthStencilState:depth_state(&d->settings)];
            if (d->sampling != sampling) {
                sampling = d->sampling;
                [encoder setFragmentSamplerState:samplers[sampling] atIndex:0];
            }
            [encoder setFragmentTexture:d->texture ? d->texture->colour : no_texture atIndex:0];
            if (d->lamps) {
                [encoder setFragmentTexture:list->shadows ? list->shadows->colour : no_texture atIndex:1];
                [encoder setFragmentSamplerState:samplers[SAMPLING_CLAMPS] atIndex:1];
            }
            [encoder setScissorRect:(MTLScissorRect){(NSUInteger)d->scissor.x, (NSUInteger)d->scissor.y, (NSUInteger)d->scissor.width,
                                                     (NSUInteger)d->scissor.height}];
            if (d->mesh || d->ready) {
                draw_mesh(encoder, d, blocks, bones, lamps, ready);
            } else {
                [encoder setVertexBuffer:shapes offset:0 atIndex:0];
                [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:d->first vertexCount:d->count];
            }
        }
        [encoder endEncoding];
        [commands addCompletedHandler:^(id<MTLCommandBuffer> done) { add_work(done.GPUStartTime, done.GPUEndTime); }];
        [commands commit];
    }
}

static id<MTLRenderPipelineState> filter_pipeline(Filter filter) {
    static const char *const texts[] = {[FILTER_SCALE] = filter_scale_frag_metal, [FILTER_EDGES] = filter_edges_frag_metal,
                                        [FILTER_WEIGHTS] = filter_weights_frag_metal, [FILTER_MIX] = filter_mix_frag_metal,
                                        [FILTER_LIGHT] = filter_light_frag_metal, [FILTER_ALLOWED] = filter_allowed_frag_metal,
                                        [FILTER_CALM] = filter_calm_frag_metal, [FILTER_FINISH] = filter_finish_frag_metal};
    if (!filters[filter]) {
        MTLRenderPipelineDescriptor *kind = [MTLRenderPipelineDescriptor new];
        kind.vertexFunction = filter_vertex_code;
        kind.fragmentFunction = compile(texts[filter]);
        kind.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA8Unorm;
        NSError *error = nil;
        filters[filter] = [device newRenderPipelineStateWithDescriptor:kind error:&error];
        if (!filters[filter])
            stop_program("Metal refused a filter: %s", error.localizedDescription.UTF8String);
    }
    return filters[filter];
}

static void filter(Filter filter, GraphicsTexture *target, GraphicsTexture *const sources[FILTER_SOURCES], const float constants[FILTER_NUMBERS]) {
    @autoreleasepool {
        MTLRenderPassDescriptor *pass = [MTLRenderPassDescriptor renderPassDescriptor];
        pass.colorAttachments[0].texture = target->colour;
        pass.colorAttachments[0].loadAction = MTLLoadActionClear;           // SMAA leaves out the dots without an edge
        pass.colorAttachments[0].storeAction = MTLStoreActionStore;
        pass.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 0);
        id<MTLCommandBuffer> commands = [queue commandBuffer];
        id<MTLRenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor:pass];
        [encoder setRenderPipelineState:filter_pipeline(filter)];
        [encoder setFragmentBytes:constants length:FILTER_NUMBERS * sizeof *constants atIndex:0];
        for (NSUInteger i = 0; i < FILTER_SOURCES; i++) {
            [encoder setFragmentTexture:sources[i] ? sources[i]->colour : no_texture atIndex:i];
            [encoder setFragmentSamplerState:linear atIndex:i];
        }
        [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
        [encoder endEncoding];
        [commands addCompletedHandler:^(id<MTLCommandBuffer> done) { add_work(done.GPUStartTime, done.GPUEndTime); }];
        [commands commit];
    }
}

static void end_picture(void) {
    @autoreleasepool {
        id<MTLCommandBuffer> last = [queue commandBuffer];
        unfinished++;
        [last addCompletedHandler:^(id<MTLCommandBuffer> done) { (void)done, unfinished--; }];
        [last commit];
    }
}

static bool is_busy(void) { return unfinished >= 2; }

static double card_seconds(void) {
    @autoreleasepool {
        id<MTLCommandBuffer> empty = [queue commandBuffer];
        [empty commit];
        [empty waitUntilCompleted];          // so are all before it
    }
    return (double)worked_us / 1e6;
}

static void show(void) {
    @autoreleasepool {
        id<MTLCommandBuffer> commands = [queue commandBuffer];
        [commands presentDrawable:drawable];
        [commands commit];
        drawable = nil;
        window_texture.colour = nil;
    }
}

static void read_target(GraphicsTexture *target, void *dots) {
    @autoreleasepool {
        NSUInteger width = target->colour.width, height = target->colour.height;
        id<MTLBuffer> buffer = [device newBufferWithLength:width * height * 4 options:MTLResourceStorageModeShared];
        id<MTLCommandBuffer> commands = [queue commandBuffer];
        id<MTLBlitCommandEncoder> encoder = [commands blitCommandEncoder];
        [encoder copyFromTexture:target->colour sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0)
                      sourceSize:MTLSizeMake(width, height, 1) toBuffer:buffer destinationOffset:0 destinationBytesPerRow:width * 4
        destinationBytesPerImage:width * height * 4];
        [encoder endEncoding];
        [commands commit];
        [commands waitUntilCompleted];
        if (commands.error)
            stop_program("Metal could not give a picture back: %s", commands.error.localizedDescription.UTF8String);
        memcpy(dots, buffer.contents, width * height * 4);
    }
}

const Graphics metal_graphics = {
    .name = "metal", .start = start, .make_texture = make_texture, .reads_packed = reads_packed,
    .make_packed_texture = make_packed_texture, .make_target = make_target, .samples = samples, .window_target = window_target,
    .free_texture = free_texture, .make_mesh = make_mesh, .free_mesh = free_mesh, .draw = draw, .filter = filter, .set_vsync = set_vsync, .show = show, .end_picture = end_picture, .is_busy = is_busy,
    .read = read_target,
    .card_seconds = card_seconds,
};
