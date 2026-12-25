#pragma once

// The hardware renderer: the GS's primitives drawn by the GPU (OpenGL 3.3 core, or Metal: gpudevice.h) into render targets at the internal resolution,
// the way PCSX2's hardware renderers do. Local memory stays the PS2's and the GS front end (registers, kicks, transfers, the
// CLUT, the PCRTC) the same; the renderer keeps a render target for each frame and depth buffer it draws into and keeps them and
// local memory in step page by page. What it can't draw exactly (a frame in a Z format, blends GL's blending can't make, the
// destination alpha test, a texture's region clamp...) is left to the software rasteriser at the PS2's resolution, local memory
// made current for it first.

#include "common.h"

#include <memory>
#include <string>
#include <vector>

namespace Gs
{
class Backend;
class Gs;
struct DisplayImage;
}

namespace NativeGraphics
{
struct HardwareStats;
class GpuDevice;
// The GPU interface it draws with: OpenGL 3.3 (with the GPU's context current, or one of its own made in a hidden window), or
// Metal (docs/metal.md), or Vulkan (docs/vulkan.md)
enum class GpuApi
{
    OpenGl,
    Metal,
    Vulkan,
};
// Whether a Vulkan device can start here (one made and let go of): true with its name and the blending path it has, else false
// with why (always false in a build without PS2_VULKAN)
bool VulkanProbe(std::string* summary);
// Whether this build has Vulkan at all (PS2_VULKAN: the Display tab offers it only then)
bool VulkanBuilt();
// The folder Vulkan keeps its pipeline cache and its "the graphics card stopped answering" note in (the settings folder), given before
// the first device is made
void VulkanSetSettingsFolder(const std::string& folder);
// Whether the last run's Vulkan lost the graphics card (what it says in `what`), and taking that note away
bool VulkanLostLastTime(const std::string& folder, std::string* what);
void VulkanForgetLost(const std::string& folder);
// Switched on at an internal scale (1-8). False when the GPU interface isn't there: the software rasteriser stays
bool StartHardwareRenderer(u32 scale, GpuApi api);
// For the tests (tests/vulkan_draw_test.cpp): a hardware renderer on a GS with a device of the caller's making, no render thread,
// window or presenter. Null when the device doesn't start. It is the GS's backend until it is destroyed; the pointer it gives is
// its statistics (draws it made and primitives it left to the software rasteriser: fallbacks)
std::unique_ptr<Gs::Backend> MakeHardwareBackend(Gs::Gs& gs, u32 scale, std::unique_ptr<GpuDevice> (*makeDevice)(HardwareStats&, const Gs::Gs&),
                                                 const HardwareStats** stats);
void StopHardwareRenderer();
bool HardwareRendererActive();
void HardwareSetScale(u32 scale);
u32 HardwareScale();

// The shown picture as a texture of the GPU (the presenter draws it): the texture, its picture's rectangle (0-1, top row first)
// and the picture's size in pixels. False when the shown buffer isn't a render target (the picture is read from local memory)
struct DisplayTexture
{
    u32 texture;
    float u0;
    float v0;
    float u1;
    float v1;
    u32 width;
    u32 height;
};
bool HardwareDisplayTexture(DisplayTexture* display);
// The work given so far drawn, the GPU waited for (timing)
void HardwareFinish();
// The shown picture read back at the internal resolution (RGBA, top row first)
bool HardwareReadDisplay(Gs::DisplayImage& image);
// The render thread's hand-over (display.cpp's three slots): the shown picture copied into a texture of its own (one of three, by
// slot) for the window to draw while the renderer goes on drawing.
// - OpenGL's: a texture of the window's shared context. The window's fence from its last drawing of the slot's copy is waited
//   for first (null: none), and a fence the window's context waits for is made.
// - Metal's: a texture (id<MTLTexture>) the Metal presenter draws, its copy committed to the queue they share (no fences).
// - Vulkan's: a VulkanShown (a texture and the semaphore values that order its copy and its drawing). Its drawnFence is the
//   presenter's frame number, a value of the shared timeline semaphore `presented`, not a fence object.
// False when the shown buffer isn't a render target (the picture is read from local memory)
struct ShownTexture
{
    u32 texture;
    void* metal;
    u32 width;
    u32 height;
    void* fence;
    // Vulkan's: a VulkanShown (vulkangpu.h) the Vulkan device owns, its copy ordered by timeline semaphores (no fences)
    void* vulkan;
};
bool HardwareCopyDisplay(u32 slot, void* drawnFence, ShownTexture* shown);

// The settings (settings.h): 16 bit frames' dithering (0 none, 1 at the PS2's pixels, 2 at the screen's) and the textures'
// filtering (0 the game's, 1 bilinear, 2 trilinear and anisotropic)
void HardwareSetDither(int mode);
void HardwareSetFiltering(int mode);
// The texture upscale: 0 off, 1 2x, 2 4x (a bicubic pass over the textures decoded from data the CPU wrote)
void HardwareSetUpscale(int mode);
// Sharp shadows (off: drawn as the GS's coordinates say). A game that draws its shadows into a buffer of their own and lays it
// over the frame as a texture, a texel a pixel, has that copy made sample for sample at the internal resolution: the shadow where
// its volumes were drawn to the sample, and nothing of the buffer's edge texels at the picture's edges. Nothing changes at 1x
void HardwareSetSharpShadows(bool on);

// Statistics: draws done by the GPU and left to the software rasteriser since the start, and the last reason for leaving one
struct HardwareStats
{
    u64 drawn;
    u64 fallbacks;
    u64 downloads;
    u64 uploads;
    u64 batches;
    u64 replaced;
    u64 copies;
    u64 readbacks;
    u64 decodes;
    u64 contentHits;
    const char* lastFallback;
};
HardwareStats GetHardwareStats();
// The GPU's busy time on the renderer's work since the start (seconds; any thread): Metal's, its presenter's work too. Negative
// when it isn't measured (OpenGL, the software GS)
double HardwareGpuSeconds();
}
