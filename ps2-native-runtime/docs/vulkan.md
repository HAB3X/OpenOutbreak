# The Vulkan renderer

A third `GpuDevice` (`hw/hw/gpudevice.h`), after OpenGL and Metal, so that Windows, Linux and the Steam Deck can read the
destination pixel in the shader as Metal does. The design, the blending ladder and the six steps are in
`docs/research/vulkan-renderer-plan.md` at the top of the repository. This page says what exists now: **step V1**.

## What exists (V1)

`VulkanDevice` (`hw/hw/vulkandevice.cpp`) starts, makes colour targets, clears one and reads pixels back. It draws nothing yet,
and the games do not use it: `--gs vulkan` checks that Vulkan would start, says so in the log, and OpenGL draws (there is no
Vulkan window or presenter until V4).

- **Loading.** Nothing links the Vulkan loader. The device opens it at run time: through SDL (`SDL_Vulkan_LoadLibrary`) when
  SDL's video is up, which is the library the window's surface will need in V4; else by name with `SDL_LoadObject`
  (`libvulkan.so.1`, `vulkan-1.dll`, `libvulkan.1.dylib`), which needs no video (the tests, the probe). A build needs only the
  Vulkan headers, and a machine without Vulkan runs the games on OpenGL.
- **Instance and device.** Vulkan 1.3 is the least: its core `synchronization2` is how every barrier is made. Each physical
  device is listed in the log with why it can or cannot be used; the best usable one is taken (discrete, integrated, virtual,
  then software such as llvmpipe). One queue, from a graphics family.
- **Blending paths.** The device lists what it could do and logs it: fragment shader pixel interlock, rasterization order
  attachment access, dual-source blending, and the path that would be taken (interlock, else rasterization order, else a copy
  of the target). None of these extensions is turned on yet. `ReadsDestination()` is false until V3.
- **One barrier tracker** (`hw/hw/vulkanbarriers.cpp`). Every image layout change and barrier goes through it; nothing else
  calls `vkCmdPipelineBarrier2`. The device says how it is about to use an image (layout, pipeline stages, access) and the
  tracker records the barrier that needs, or none.
- **Not built yet** (`DrawBatch`, GS memory, textures, depth targets, the picture): each says so in the log, and returns false,
  0 or nothing. None crashes or pretends.
- **Memory** is plain `vkAllocateMemory` (a small helper), no allocator library.

## Building and running

```sh
cmake -S . -B build -G Ninja -DPS2_VULKAN=ON ...   # the usual options, FILE1_DISC and the rest
ninja -C build vulkan_device_test vulkan_barriers_test
PS2_VULKAN_VALIDATION=1 ctest --test-dir build -R vulkan
```

`PS2_VULKAN` is off by default: then `hw/hw/novulkan.cpp` stands in, `MakeVulkanDevice` returns null and nothing else changes.
On: the Vulkan headers (`vulkan/vulkan.h`; `libvulkan-dev`, or the Vulkan SDK's `VULKAN_SDK`) are needed. `glslc` and
`spirv-val` are looked for and named in the configure output; V1 has no shaders, so they are not used yet.

`--gs vulkan`, `$PS2_GS=vulkan` or `renderer = vulkan` in graphics.txt asks for it. When Vulkan is missing, fails to start, or
(for now) has no presenter, the log says why and OpenGL draws.

In the Linux VM (Ubuntu 26.04 arm64, Mesa's lavapipe) `vulkan_device` and `vulkan_device_sdl` pass with the layer clean. A machine
with no Vulkan driver skips them: exit code 77, which ctest reports as skipped.

## Reading the validation output

`PS2_VULKAN_VALIDATION=1` turns on `VK_LAYER_KHRONOS_validation` with synchronisation validation. If the layer is not
installed the device does not start (a run that asked for validation and got none must not look clean). Messages go to stderr:

- `graphics: Vulkan validation error: [ID] text`: the layer's own message about this code. The tests count these (warnings and
  errors of the validation and performance kinds) and fail on any. `SYNC-HAZARD-*` ids are synchronisation validation: a missing
  or too narrow barrier.
- `graphics: Vulkan loader or driver ... (not counted)`: the loader's or a driver's own message (in the VM, a PowerVR driver that
  finds no device). Printed, not counted: it says nothing about this code.

Synchronisation validation follows fences: a command buffer the CPU has waited for is finished as far as it is concerned. V1
submits and waits at every step, so it can catch a missing barrier only between commands recorded together. The tracker's
decisions are therefore also tested alone (`vulkan_barriers_test`, no GPU).

## Not done

V2: GS memory, textures, targets of every kind (depth), copies. V3: `DrawBatch`, the shaders (`glslc`, `spirv-val`), the three
blending paths. V4: the window (swapchain from SDL's Vulkan surface), the presenter and the PC menus' overlay. V5: speed
(pipeline cache, fewer barriers). V6: real GPUs. Also not done: Vulkan older than 1.3 (OpenGL draws there), MoltenVK on the
Mac (it needs `VK_KHR_portability_enumeration`; the Mac stays on Metal), a Renderer row in the PC menus (the file and the options
only), more than one level or layer in the barrier tracker, and frames in flight (V1 waits for each submit).
