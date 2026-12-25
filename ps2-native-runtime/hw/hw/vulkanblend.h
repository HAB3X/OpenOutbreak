#pragma once

// How the Vulkan device lets one fragment read the colour and depth that an earlier fragment of the same pixel wrote (docs/vulkan.md,
// "The blending paths"). The GS's blend, depth test and masks read the pixel they write, in the order of the primitives; Vulkan has
// four ways to give that, and the device takes the best one the graphics card has:
//
//   1. PixelInterlock: the fragment shader's critical section (VK_EXT_fragment_shader_interlock). The fragments of one pixel run it
//      one at a time, in primitive order, even inside one draw, so a batch may hold overlapping primitives.
//   2. RasterizationOrder: the targets are colour attachments the shader also reads as input attachments, and the pipeline asks for
//      attachment access in rasterization order (VK_EXT_rasterization_order_attachment_access, with VK_KHR_dynamic_rendering_local_read
//      for the input attachments). Overlap is ordered the same way.
//   3. Feedback: the targets are storage images the shader reads and writes. Nothing orders two fragments of one pixel, so no two
//      primitives of a draw may touch the same pixel: HwGs cuts the batch wherever two do, and a barrier lies between the draws.
//   4. CopyOfTarget: as Feedback, but the shader reads the pixel from a copy of the target taken just before the draw and writes the
//      target itself. For a driver whose reads of an image it is writing go wrong.
//
// This file is the choice alone: what the GPU can do in, the path out, with every reason in words, so it is tested with no GPU.

#include "common.h"

#include <string>
#include <vector>

namespace NativeGraphics
{
enum class BlendPath : u32
{
    PixelInterlock,
    RasterizationOrder,
    Feedback,
    CopyOfTarget,
    // No path: the GPU can't write its targets from a fragment shader and has neither attachment path
    None,
};

// What the GPU offers
struct BlendCaps
{
    // VK_EXT_fragment_shader_interlock's fragmentShaderPixelInterlock
    bool interlock = false;
    // VK_EXT_rasterization_order_attachment_access's rasterizationOrderColorAttachmentAccess (the ARM extension is the same), and
    // dynamicRenderingLocalRead (VK_KHR_dynamic_rendering_local_read, core in Vulkan 1.4): both are needed
    bool attachment = false;
    // fragmentStoresAndAtomics: a fragment shader may write a storage image
    bool stores = false;
    // The driver's vendor (VkPhysicalDeviceProperties::vendorID) and whether this is Windows
    u32 vendor = 0;
    bool windows = false;
};

// One row of the per-vendor override table: on this vendor (and system), the automatic choice of `from` is replaced by `to`.
// `why` is logged when it applies
struct BlendOverride
{
    u32 vendor;
    bool windowsOnly;
    BlendPath from;
    BlendPath to;
    const char* why;
};

// The table (vulkanblend.cpp). A tester's report adds a row (step V6)
const std::vector<BlendOverride>& BlendOverrides();

const char* BlendPathName(BlendPath path);
// The short word the environment names it by: interlock, attachment, feedback, copy
const char* BlendPathWord(BlendPath path);

// The choice. forced: PS2_VULKAN_BLEND (null or empty: automatic): interlock, attachment, feedback, copy, or barriers (the first of
// feedback and copy the GPU can do: the paths that order overlap with barriers). hidden: PS2_VULKAN_HIDE, a comma list of
// interlock, attachment, stores: capabilities taken from the GPU's list, to run the other paths on a GPU that has them all (the tests
// and the testers use it). `table`: the override table. `log` gets one line for each thing that decided it. The path is None, with a
// reason in `log`, when none can be taken or the forced one can't
BlendPath ChooseBlendPath(BlendCaps caps, const char* forced, const char* hidden, const std::vector<BlendOverride>& table,
                          std::vector<std::string>* log);
}
