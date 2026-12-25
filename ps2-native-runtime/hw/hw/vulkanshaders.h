#pragma once

// The Vulkan device's compute shaders as SPIR-V words (hw/hw/shaders/vulkan/*.comp, compiled by glslc and checked by spirv-val at
// build time, embedded by cmake/embed_spirv.cmake).

#include "common.h"

#include <cstddef>

namespace NativeGraphics::Vk
{
struct ShaderBlob
{
    const char* name;
    const u32* words;
    size_t count;
};

extern const ShaderBlob ShaderBlobs[];
extern const size_t ShaderBlobCount;
// The blob of a name (the CMake shader's: draw_frag, present_vert), null when this build has none
const ShaderBlob* FindShader(const char* name);
}
