// A check of SMAA's Metal shaders (ps2-native-runtime/runtime/src/smaa_shaders.h) on a made-up picture: a hard-edged test image
// (a disc, slanted lines, a letter's corners) goes through the three passes and is written beside the original as a PPM, both
// enlarged. Apple only, no disc: clang++ -std=c++17 -fobjc-arc -I ps2-native-runtime/runtime/src tests/smaa_metal_check.mm
// -framework Metal -framework Foundation -o smaa_metal_check && ./smaa_metal_check OUT.ppm
#include "smaa_shaders.h"

#import <Metal/Metal.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

static const int W = 96, H = 64, Zoom = 6;

static id<MTLTexture> Target(id<MTLDevice> device)
{
    MTLTextureDescriptor* d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm width:W height:H mipmapped:NO];
    d.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
    return [device newTextureWithDescriptor:d];
}

int main(int argc, char** argv)
{
    @autoreleasepool
    {
        id<MTLDevice> device = MTLCreateSystemDefaultDevice();
        NSError* error = nil;
        id<MTLLibrary> library = [device newLibraryWithSource:[NSString stringWithUTF8String:Ps2::SmaaMetal] options:nil error:&error];
        if (library == nil)
        {
            std::printf("shader: %s\n", [[error localizedDescription] UTF8String]);
            return 1;
        }
        id<MTLRenderPipelineState> pipelines[3];
        const char* names[3] = {"SmaaEdges", "SmaaWeights", "SmaaBlend"};
        for (int i = 0; i < 3; i++)
        {
            MTLRenderPipelineDescriptor* d = [MTLRenderPipelineDescriptor new];
            d.vertexFunction = [library newFunctionWithName:@"SmaaVertex"];
            d.fragmentFunction = [library newFunctionWithName:[NSString stringWithUTF8String:names[i]]];
            d.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA8Unorm;
            pipelines[i] = [device newRenderPipelineStateWithDescriptor:d error:&error];
            if (pipelines[i] == nil)
            {
                std::printf("pipeline %s: %s\n", names[i], [[error localizedDescription] UTF8String]);
                return 1;
            }
        }
        // The test picture: white on dark blue-grey, hard edges
        std::vector<uint32_t> pixels(W * H, 0xFF3A2A20u);
        auto set = [&](int x, int y) { if (x >= 0 && y >= 0 && x < W && y < H) pixels[y * W + x] = 0xFFF0F0F0u; };
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++)
            {
                const float dx = x + 0.5f - 24, dy = y + 0.5f - 30;
                if (dx * dx + dy * dy < 20 * 20) set(x, y);
                // a shallow slanted band
                const float t = (x - 52) * 0.18f + 12;
                if (x >= 52 && x < 92 && y > t && y < t + 6) set(x, y);
                // a steep slanted band
                const float u = (y - 20) * 0.22f + 70;
                if (y >= 20 && y < 62 && x > u - 6 && x < u) set(x, y);
            }
        for (int y = 46; y < 60; y++)
            for (int x = 56; x < 64; x++) set(x, y); // a rectangle: corners and straight edges
        id<MTLTexture> picture = Target(device);
        [picture replaceRegion:MTLRegionMake2D(0, 0, W, H) mipmapLevel:0 withBytes:pixels.data() bytesPerRow:W * 4];
        id<MTLTexture> edges = Target(device), weights = Target(device), result = Target(device);
        id<MTLCommandQueue> queue = [device newCommandQueue];
        id<MTLCommandBuffer> commands = [queue commandBuffer];
        id<MTLTexture> into[3] = {edges, weights, result};
        id<MTLTexture> first[3] = {picture, edges, picture};
        for (int i = 0; i < 3; i++)
        {
            MTLRenderPassDescriptor* pass = [MTLRenderPassDescriptor renderPassDescriptor];
            pass.colorAttachments[0].texture = into[i];
            pass.colorAttachments[0].loadAction = MTLLoadActionClear;
            pass.colorAttachments[0].storeAction = MTLStoreActionStore;
            id<MTLRenderCommandEncoder> e = [commands renderCommandEncoderWithDescriptor:pass];
            [e setRenderPipelineState:pipelines[i]];
            [e setFragmentTexture:first[i] atIndex:0];
            if (i == 2)
            {
                [e setFragmentTexture:weights atIndex:1];
            }
            [e drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4];
            [e endEncoding];
        }
        [commands commit];
        [commands waitUntilCompleted];
        std::vector<uint32_t> out(W * H), edgePixels(W * H);
        [result getBytes:out.data() bytesPerRow:W * 4 fromRegion:MTLRegionMake2D(0, 0, W, H) mipmapLevel:0];
        [edges getBytes:edgePixels.data() bytesPerRow:W * 4 fromRegion:MTLRegionMake2D(0, 0, W, H) mipmapLevel:0];
        // PPM: the original (left), SMAA's result (middle) and the edges found (right), each enlarged
        FILE* f = std::fopen(argc > 1 ? argv[1] : "smaa.ppm", "wb");
        std::fprintf(f, "P6\n%d %d\n255\n", W * Zoom * 3 + 8, H * Zoom);
        for (int y = 0; y < H * Zoom; y++)
        {
            for (int panel = 0; panel < 3; panel++)
            {
                for (int x = 0; x < W * Zoom; x++)
                {
                    const uint32_t p = (panel == 0 ? pixels : panel == 1 ? out : edgePixels)[(y / Zoom) * W + x / Zoom];
                    const uint8_t rgb[3] = {static_cast<uint8_t>(p & 255), static_cast<uint8_t>((p >> 8) & 255), static_cast<uint8_t>((p >> 16) & 255)};
                    std::fwrite(rgb, 1, 3, f);
                }
                if (panel < 2)
                {
                    const uint8_t gap[3] = {255, 0, 255};
                    for (int g = 0; g < (panel == 0 ? 4 : 4); g++) std::fwrite(gap, 1, 3, f);
                }
            }
        }
        std::fclose(f);
        int changed = 0;
        for (int i = 0; i < W * H; i++) changed += pixels[i] != out[i];
        std::printf("pixels changed: %d of %d\n", changed, W * H);
    }
    return 0;
}
