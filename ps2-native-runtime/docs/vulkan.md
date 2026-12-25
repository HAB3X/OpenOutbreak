# The Vulkan renderer

A third `GpuDevice` (`hw/hw/gpudevice.h`), after OpenGL and Metal, so that Windows, Linux and the Steam Deck can read the
destination pixel in the shader as Metal does. The design, the blending ladder and the six steps are in
`docs/research/vulkan-renderer-plan.md` at the top of the repository. This page says what exists now: **steps V1 and V2**.

## What exists

### V1: the start

`VulkanDevice` (`hw/hw/vulkandevice.cpp`) starts, makes targets and reads pixels back. `DrawBatch` is not written, so nothing
draws and the games do not use it: `--gs vulkan` checks that Vulkan would start, says so in the log, and OpenGL draws (there is no
Vulkan window or presenter until V4).

- **Loading.** Nothing links the Vulkan loader. The device opens it at run time: through SDL (`SDL_Vulkan_LoadLibrary`) when
  SDL's video is up, which is the library the window's surface will need in V4; else by name with `SDL_LoadObject`
  (`libvulkan.so.1`, `vulkan-1.dll`, `libvulkan.1.dylib`), which needs no video (the tests, the probe). A build needs only the
  Vulkan headers, and a machine without Vulkan runs the games on OpenGL.
- **Instance and device.** Vulkan 1.3 is the least: its core `synchronization2` is how every barrier is made. Each physical
  device is listed in the log with why it can or cannot be used (V2 also asks for the two target formats and the compute limits
  below); the best usable one is taken (discrete, integrated, virtual, then software such as llvmpipe). One queue, from a graphics
  family.
- **Blending paths.** The device lists what it could do and logs it: fragment shader pixel interlock, rasterization order
  attachment access, dual-source blending, and the path that would be taken (interlock, else rasterization order, else a copy
  of the target). None of these extensions is turned on yet. `ReadsDestination()` is false until V3.
- **One barrier tracker** (`hw/hw/vulkanbarriers.cpp`). Every image layout change and barrier, and every buffer barrier, goes
  through it; nothing else calls `vkCmdPipelineBarrier2`. The device says how it is about to use an image or a buffer (layout,
  pipeline stages, access) and the tracker records the barrier that needs, or none. It follows a whole image or buffer at a time.

### V2: targets, GS memory, textures

- **Commands.** Not one submit-and-wait any more: a ring of three command buffers, each with a fence. Work is recorded into the
  open buffer; it is sent when it holds 128 operations or 32 MB of staged data, when a read back needs its answer, and on
  `Finish`. A slot's fence is waited for only when the ring has come round to it. Anything let go of (an image, a view, a buffer)
  is destroyed only after the fence of the buffer that could use it has passed.
- **Memory.** A small sub-allocator (`hw/hw/vulkanalloc.cpp`, no VMA): 32 MB blocks cut up by a best-fit range allocator, one set
  of blocks for each memory type and for images against buffers (so the buffer-image granularity is kept). A big request gets
  memory of its own. Empty blocks are given back, except the last of each kind. `vulkan_allocator_test` tests it with no GPU.
- **Targets.** Colour is RGBA8; a 16 bit frame holds its 5 bit colours shifted up and its alpha bit as 0x80. Depth is R32_UINT
  holding the GS depth value itself, as Metal does. `MakeTarget`, `FreeTarget`, `CopyTarget` (one copy for each size and kind,
  written again by the next copy), `DropCopies`, `ReadTargetPixel`, `ReadTargetScaled`, `MaxTargetSize`. `ClearDepth` and
  `Pending`/`Resolve` do nothing: a Vulkan target never holds work that is not yet in it (there is no tile memory or deferred
  clear), so nothing is ever pending.
- **GS memory.** `InitMemory` puts the 4 MB of local memory on the GPU as a storage buffer and uploads the layout tables (a
  forward and an inverse table for each of five pixel families: 32, 16, 16S, 8, 4). Compute shaders (GLSL in
  `hw/hw/shaders/vulkan/`) do the same arithmetic as the Metal kernels: `memory_from_target`, `target_from_memory`,
  `merge_writes`. `UploadMemory`, `ReadMemory`, `MemoryFromTarget`, `TargetFromMemory` and `MergeWrites` use them. A merge of more
  than 8 rectangles in one group is refused with a log line (Metal has the same limit).
- **Textures.** `MakeTexture` (empty levels), `UploadTexture`, `MakeImage` (with its mipmaps), `FreeTexture`, `DecodeLevels` (the
  `decode_level` shader, which follows the software GS's `DecodeTexel`: TEXA, AEM, every CLUT form) and `MakeUpscaled` (Catmull-Rom
  cubic, then mipmaps). Mipmaps are made by a compute shader, a 2 x 2 average rounded to nearest, not `vkCmdBlitImage`, so the
  barrier tracker can keep following whole images.
- **Shaders.** `glslc` compiles each `.comp` to SPIR-V and `spirv-val` checks it, in the build; `cmake/embed_spirv.cmake` turns the
  result into the generated `vulkanshaders.cpp`. Without `glslc` and `spirv-val` a `PS2_VULKAN=ON` configure stops with a message.
- **Not built yet** (`DrawBatch`: V3. `MergeCircuits`, `CopyPicture`, `ReadPicture`, the presenter: V4): each says so in the log,
  and returns false, 0 or nothing. None crashes or pretends.

## Building and running

```sh
cmake -S . -B build -G Ninja -DPS2_VULKAN=ON ...   # the usual options, FILE1_DISC and the rest
ninja -C build vulkan_device_test vulkan_barriers_test vulkan_allocator_test vulkan_target_test vulkan_memory_test vulkan_texture_test
PS2_VULKAN_VALIDATION=1 ctest --test-dir build -R vulkan
```

`PS2_VULKAN` is off by default: then `hw/hw/novulkan.cpp` stands in, `MakeVulkanDevice` returns null and nothing else changes.
On: the Vulkan headers (`vulkan/vulkan.h`; `libvulkan-dev`, or the Vulkan SDK's `VULKAN_SDK`) are needed. `glslc` and
`spirv-val` (the Vulkan SDK, or `glslc` and `spirv-tools` packages) are required: the shaders are built with them.

`--gs vulkan`, `$PS2_GS=vulkan` or `renderer = vulkan` in graphics.txt asks for it. When Vulkan is missing, fails to start, or
(for now) has no presenter, the log says why and OpenGL draws.

In the Linux VM (Ubuntu 26.04 arm64, Mesa's lavapipe) all the Vulkan tests pass with the layer clean. A machine with no Vulkan
driver skips the ones that need a GPU: exit code 77, which ctest reports as skipped.

The tests:

- `vulkan_barriers`, `vulkan_allocator`: the barrier tracker and the sub-allocator, no GPU.
- `vulkan_device`, `vulkan_device_sdl`: starting, the two ways of loading, a colour and a depth target, the loud refusals.
- `vulkan_target`: targets at scales 1, 2 and 4, copies, the ring (hundreds of operations, forty sends, destroys held back
  until the fence), hundreds of textures from a handful of memory objects.
- `vulkan_memory`: random pages uploaded, turned into every kind of target and back (CT32/24/16/16S, Z32/24/16/16S, the Z frames),
  at scale 1 and 2, and with a base that wraps; merges of every format. Each compared word for word with the software GS's own
  layout (`Gs::ReadPixel`, `Gs::WritePixel`).
- `vulkan_texture`: every texture format with every CLUT form (CSM1 and CSM2, all four CLUT pixel formats, any CSA, TEXA with and
  without AEM), three levels and a part decode, against `Gs::BackendTexel`; uploads, mipmaps of odd sizes, the upscale (the one
  check with a tolerance, one step of a colour: it is floating point).

They use fixed seeds and `PS2_VULKAN_VALIDATION=1`, which ctest sets for them.

## Reading the validation output

`PS2_VULKAN_VALIDATION=1` turns on `VK_LAYER_KHRONOS_validation` with synchronisation validation. If the layer is not
installed the device does not start (a run that asked for validation and got none must not look clean). Messages go to stderr:

- `graphics: Vulkan validation error: [ID] text`: the layer's own message about this code. The tests count these (warnings and
  errors of the validation and performance kinds) and fail on any. `SYNC-HAZARD-*` ids are synchronisation validation: a missing
  or too narrow barrier.
- `graphics: Vulkan loader or driver ... (not counted)`: the loader's or a driver's own message (in the VM, a PowerVR driver that
  finds no device). Printed, not counted: it says nothing about this code.

Synchronisation validation follows fences: a command buffer the CPU has waited for is finished as far as it is concerned. With
the ring (V2) commands stay in flight across sends, so a missing barrier between two sends is seen too. The tracker's decisions
are also tested alone (`vulkan_barriers_test`, no GPU).

## Not done

V3: `DrawBatch`, the draw shaders, the three blending paths. V4: the window (swapchain from SDL's Vulkan surface), `MergeCircuits`,
`CopyPicture`, `ReadPicture`, the presenter and the PC menus' overlay. V5: speed (pipeline cache, fewer barriers, a descriptor
pool sized to need). V6: real GPUs (V2 ran on lavapipe only: its tests pass there, a real driver may differ in what it wants
from a barrier or a buffer). Also not done: Vulkan older than 1.3 (OpenGL draws there), MoltenVK on the Mac (it needs
`VK_KHR_portability_enumeration`; the Mac stays on Metal), a Renderer row in the PC menus (the file and the options only), more
than one level or layer in the barrier tracker (levels are made single-level views by the mipmap and decode shaders), a texture
or target larger than the device's image limit, more than 8 rectangles in one merge group, and an upscale that matches Metal bit
for bit (both are Catmull-Rom, floating point).
