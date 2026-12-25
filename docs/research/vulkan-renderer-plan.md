# A Vulkan renderer: design and steps

Status: steps V1 to V5 are built; V6 (real GPUs) waits for testers. V5 is the blending paths for cards without the interlock, speed measured in counts, choosing Vulkan in the Display tab, and building it for Windows and Linux downloads. What exists is in `ps2-native-runtime/docs/vulkan.md`; for V1 to V4 it is: an optional `PS2_VULKAN` build whose device starts, makes targets, holds GS memory and decodes textures on the GPU, with a command buffer ring and a sub-allocator; it draws through the pixel interlock, and shows the picture in a window with the PC menus' overlay. The plan below is kept as it was written. Sources for the choices below: `reports/vulkan-research.md` (kept outside the repository), `ps2-native-runtime/docs/metal.md` and `ps2-native-runtime/hw/hw/gpudevice.h`.

## Why

The GPU renderer draws the GS's primitives through one interface, `Hw::GpuDevice`. OpenGL 3.3 (`gldevice.cpp`) draws on Windows and Linux. It cannot make some of the GS's blends exactly (part-masked channels, the destination alpha test, 16 bit blends, colour wrap). It uses copies of the target, extra render passes and approximations. Metal (`metaldevice.mm`) reads the destination pixel in the fragment shader and makes every GS rule exactly. A Vulkan device gives Windows, Linux and Steam Deck the same exactness, and drops OpenGL's limits. The Mac stays on Metal.

## Decisions

1. **Raw Vulkan (1.1 core, with dynamic rendering and synchronisation2 where present), not SDL_GPU.** SDL_GPU has no dual-source blending, framebuffer fetch, input attachments, fragment shader interlock or specialisation constants. SDL3 stays for the window, input and audio.
2. **A third `GpuDevice`, not a fork.** `HwGs` keeps the GS's rules, the page and texture caches and the batching. `VulkanDevice` implements only the interface (about 50 methods), as `MetalDevice` does. Draw splitting and overlap detection stay above the device so Metal and Vulkan share them.
3. **Blending, chosen at start-up, with a per-vendor override table:**
   1. `VK_EXT_fragment_shader_interlock` (pixel interlock) with explicit barriers: the main desktop path (about 65% of reports on gpuinfo.org). It matches Metal's ordered read of the destination.
   2. `VK_EXT_rasterization_order_attachment_access` where the driver has it (mostly mobile and Steam Deck class).
   3. Fallback: a feedback-loop layout and a barrier for each overlapping draw. A copy of the target is the last resort.
   4. Fixed-function and dual-source blending for the blends that fit, checked for each draw and shared by every path.
4. **Shaders.** GLSL 450 compiled to SPIR-V by `glslc` in CMake, checked with `spirv-val`. The fragment shader is the GS's `ShadePixel` (`hw/gs/gsdraw.cpp`) as Metal's is.
5. **One barrier tracker.** Every barrier and layout change goes through one small piece of code. Validation and synchronisation validation must be clean in every test run. A person reviews that code.
6. **Memory with VMA** (MIT licence).
7. **Optional.** A `PS2_VULKAN` CMake option, off by default. Without it, or without a usable GPU, the game uses OpenGL as it does today. `--gs vulkan`, `$PS2_GS=vulkan` and `renderer = vulkan` in `graphics.txt` select it.

## Steps (each ends in a command whose output shows it works)

| Step | What | Done when |
|---|---|---|
| V1 | Tooling and skeleton: CMake option, Vulkan loader and `glslc`, `MakeVulkanDevice`, an instance and device with validation layers, a target made, cleared and read back | `--gs vulkan` starts in the Linux VM on lavapipe; a unit test makes a target and reads a pixel; validation reports nothing |
| V2 | Targets, GS memory and textures: every method except `DrawBatch` and the picture | Memory hashes after `--gs-replay` equal OpenGL's and the software GS's |
| V3 | `DrawBatch` through the interlock path, then the fallback paths | `tools/compare_replays.py` shows pictures identical to the software GS on the project's recordings, both games |
| V4 | The window: swapchain from SDL3's Vulkan surface, the presenter (`presentvk.cpp`), the PC menus' overlay | A window opens on lavapipe (or MoltenVK) and shows the title menu |
| V5 | Speed: pipeline cache and specialisation, fewer barriers by overlap detection, no stutter on a new scene | Frame time figures against OpenGL on the same machine, in the report |
| V6 | Real hardware: NVIDIA, AMD (Windows and RADV), Intel, Steam Deck; per-driver goldens | Reports from people with those machines; their overrides added to the table |

## Limits of the testing here

The only machine is an Apple Silicon Mac. Steps V1 to V4 are tested in the Linux virtual machine on lavapipe (Mesa's software Vulkan) and, for the window, with MoltenVK. lavapipe runs the interlock extension as a no-op, so a pass there can hide ordering mistakes that real GPUs would show. V5 and V6 need real GPUs, which only other people have.

## Risks

Interlock can be slow on drivers that serialise it (AMD with MSAA, old Intel). Driver bugs differ by vendor (NVIDIA needs the render pass ended when interlock targets switch and returns garbage for feedback-loop sampling; the Intel Windows driver breaks depth feedback). Barrier mistakes in new code are the main risk of AI-written Vulkan code. New pipelines compile on first use and can stutter. Pixel-exact pictures can differ a little between drivers, so goldens are kept for each driver.
