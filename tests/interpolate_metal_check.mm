// A check of the in-between frames' Metal shaders (ps2-native-runtime/runtime/src/interpolate_shaders.h) on made-up pictures: a
// still textured background, a disc and a bar moving across it. The frame at phase 0.5 is compared with the picture drawn at
// the halfway place, and with a plain cross-fade of the two; the error of each is printed and the pictures written as a PPM. Apple
// only, no disc: clang++ -std=c++17 -fobjc-arc -I ps2-native-runtime/runtime/src tests/interpolate_metal_check.mm -framework Metal
// -framework Foundation -o interpolate_metal_check && ./interpolate_metal_check OUT.ppm
#include "interpolate_shaders.h"

#import <Metal/Metal.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

static const int PW = 160, PH = 112, Scale = 4, W = PW * Scale, H = PH * Scale;

// The scene at a moment: the disc and bar at their places (in the PS2's pixels)
static std::vector<uint32_t> Scene(float discX, float barY)
{
    std::vector<uint32_t> pixels(W * H);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
        {
            const float px = (x + 0.5f) / Scale, py = (y + 0.5f) / Scale;
            // still background: a soft pattern
            int r = 40 + static_cast<int>(30 * std::sin(px * 0.31f) * std::cos(py * 0.27f));
            int g = 60 + static_cast<int>(25 * std::sin(px * 0.13f + py * 0.2f));
            int b = 90 + static_cast<int>(20 * std::cos(px * 0.4f - py * 0.1f));
            if ((px - discX) * (px - discX) + (py - 40) * (py - 40) < 14 * 14)
            {
                r = 230;
                g = 220;
                b = 60;
            }
            if (py > barY && py < barY + 8 && px > 100 && px < 150)
            {
                r = 220;
                g = 60;
                b = 60;
            }
            pixels[y * W + x] = 0xFF000000u | (b << 16) | (g << 8) | r;
        }
    return pixels;
}

static id<MTLTexture> Make(id<MTLDevice> device, MTLPixelFormat format, int w, int h, bool target)
{
    MTLTextureDescriptor* d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:w height:h mipmapped:NO];
    d.usage = MTLTextureUsageShaderRead | (target ? MTLTextureUsageRenderTarget : 0);
    return [device newTextureWithDescriptor:d];
}

int main(int argc, char** argv)
{
    @autoreleasepool
    {
        id<MTLDevice> device = MTLCreateSystemDefaultDevice();
        NSError* error = nil;
        id<MTLLibrary> library = [device newLibraryWithSource:[NSString stringWithUTF8String:Ps2::InterpolateMetal] options:nil error:&error];
        if (library == nil)
        {
            std::printf("shader: %s\n", [[error localizedDescription] UTF8String]);
            return 1;
        }
        const char* names[3] = {"InterpolateLuma", "InterpolateVectors", "InterpolateFrame"};
        const MTLPixelFormat formats[3] = {MTLPixelFormatR8Unorm, MTLPixelFormatRG16Float, MTLPixelFormatRGBA8Unorm};
        id<MTLRenderPipelineState> pipelines[3];
        for (int i = 0; i < 3; i++)
        {
            MTLRenderPipelineDescriptor* d = [MTLRenderPipelineDescriptor new];
            d.vertexFunction = [library newFunctionWithName:@"InterpolateVertex"];
            d.fragmentFunction = [library newFunctionWithName:[NSString stringWithUTF8String:names[i]]];
            d.colorAttachments[0].pixelFormat = formats[i];
            pipelines[i] = [device newRenderPipelineStateWithDescriptor:d error:&error];
            if (pipelines[i] == nil)
            {
                std::printf("pipeline %s: %s\n", names[i], [[error localizedDescription] UTF8String]);
                return 1;
            }
        }
        const std::vector<uint32_t> sceneA = Scene(40, 70), sceneB = Scene(46, 75), truth = Scene(43, 72.5f);
        id<MTLTexture> a = Make(device, MTLPixelFormatRGBA8Unorm, W, H, false), b = Make(device, MTLPixelFormatRGBA8Unorm, W, H, false);
        [a replaceRegion:MTLRegionMake2D(0, 0, W, H) mipmapLevel:0 withBytes:sceneA.data() bytesPerRow:W * 4];
        [b replaceRegion:MTLRegionMake2D(0, 0, W, H) mipmapLevel:0 withBytes:sceneB.data() bytesPerRow:W * 4];
        id<MTLTexture> lumaA = Make(device, formats[0], PW, PH, true), lumaB = Make(device, formats[0], PW, PH, true);
        id<MTLTexture> vectors = Make(device, formats[1], (PW + 7) / 8, (PH + 7) / 8, true);
        id<MTLTexture> frame = Make(device, formats[2], W, H, true);
        MTLSamplerDescriptor* sd = [MTLSamplerDescriptor new];
        sd.minFilter = sd.magFilter = MTLSamplerMinMagFilterLinear;
        sd.sAddressMode = sd.tAddressMode = MTLSamplerAddressModeClampToEdge;
        id<MTLSamplerState> sampler = [device newSamplerStateWithDescriptor:sd];
        id<MTLCommandQueue> queue = [device newCommandQueue];
        id<MTLCommandBuffer> commands = [queue commandBuffer];
        struct { float scale, phase; } u = {static_cast<float>(Scale), 0.5f};
        auto pass = [&](int which, id<MTLTexture> into, id<MTLTexture> t0, id<MTLTexture> t1, id<MTLTexture> t2) {
            MTLRenderPassDescriptor* p = [MTLRenderPassDescriptor renderPassDescriptor];
            p.colorAttachments[0].texture = into;
            p.colorAttachments[0].loadAction = MTLLoadActionDontCare;
            p.colorAttachments[0].storeAction = MTLStoreActionStore;
            id<MTLRenderCommandEncoder> e = [commands renderCommandEncoderWithDescriptor:p];
            [e setRenderPipelineState:pipelines[which]];
            if (t0) [e setFragmentTexture:t0 atIndex:0];
            if (t1) [e setFragmentTexture:t1 atIndex:1];
            if (t2) [e setFragmentTexture:t2 atIndex:2];
            [e setFragmentSamplerState:sampler atIndex:0];
            [e setFragmentBytes:&u length:sizeof(u) atIndex:0];
            [e drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4];
            [e endEncoding];
        };
        pass(0, lumaA, a, nil, nil);
        pass(0, lumaB, b, nil, nil);
        pass(1, vectors, lumaA, lumaB, nil);
        pass(2, frame, a, b, vectors);
        id<MTLBuffer> out = [device newBufferWithLength:W * H * 4 options:MTLResourceStorageModeShared];
        id<MTLBlitCommandEncoder> blit = [commands blitCommandEncoder];
        [blit copyFromTexture:frame sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0) sourceSize:MTLSizeMake(W, H, 1)
                     toBuffer:out destinationOffset:0 destinationBytesPerRow:W * 4 destinationBytesPerImage:W * H * 4];
        [blit endEncoding];
        [commands commit];
        [commands waitUntilCompleted];
        if (commands.status == MTLCommandBufferStatusError)
        {
            std::printf("failed: %s\n", [[commands.error localizedDescription] UTF8String]);
            return 1;
        }
        const uint32_t* result = static_cast<const uint32_t*>([out contents]);
        double errorMoved = 0, errorFade = 0;
        std::vector<uint32_t> fade(W * H);
        for (int i = 0; i < W * H; i++)
        {
            uint32_t f = 0xFF000000u;
            for (int c = 0; c < 24; c += 8)
            {
                const int va = (sceneA[i] >> c) & 255, vb = (sceneB[i] >> c) & 255, vt = (truth[i] >> c) & 255, vr = (result[i] >> c) & 255;
                const int vf = (va + vb) / 2;
                f |= static_cast<uint32_t>(vf) << c;
                errorMoved += std::abs(vr - vt);
                errorFade += std::abs(vf - vt);
            }
            fade[i] = f;
        }
        std::printf("mean error per channel: moved %.3f, cross-fade %.3f (of 255)\n", errorMoved / (W * H * 3.0), errorFade / (W * H * 3.0));
        FILE* f = std::fopen(argc > 1 ? argv[1] : "interp.ppm", "wb");
        const int z = 1;
        std::fprintf(f, "P6\n%d %d\n255\n", W * 3, H * 2);
        const std::vector<uint32_t>* rows[2][3] = {{&sceneA, &sceneB, &truth}, {nullptr, &fade, nullptr}};
        for (int row = 0; row < 2; row++)
            for (int y = 0; y < H; y++)
                for (int panel = 0; panel < 3; panel++)
                    for (int x = 0; x < W; x++)
                    {
                        uint32_t p = row == 0 ? (*rows[0][panel])[y * W + x] : panel == 0 ? result[y * W + x] : panel == 1 ? fade[y * W + x] : truth[y * W + x];
                        const uint8_t rgb[3] = {static_cast<uint8_t>(p & 255), static_cast<uint8_t>((p >> 8) & 255), static_cast<uint8_t>((p >> 16) & 255)};
                        std::fwrite(rgb, 1, 3, f);
                    }
        (void)z;
        std::fclose(f);
    }
    return 0;
}
