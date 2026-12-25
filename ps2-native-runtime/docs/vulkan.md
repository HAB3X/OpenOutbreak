# The Vulkan renderer

A third `GpuDevice` (`hw/hw/gpudevice.h`), after OpenGL and Metal, so that Windows, Linux and the Steam Deck can read the
destination pixel in the shader as Metal does. The design, the blending ladder and the six steps are in
`docs/research/vulkan-renderer-plan.md` at the top of the repository. This page says what exists now: **steps V1 to V5**.

## What exists

### V1: the start

`VulkanDevice` (`hw/hw/vulkandevice.cpp`) starts, makes targets and reads pixels back. (V1 stopped there; V3 below added the draw.)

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
  of the target). V3 had only the first, the pixel interlock; V5 part a has all of them (below), and `ReadsDestination()` is true when any is on.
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
- **Not built yet** (`CopyPicture` and the presenter: V4): says so in the log and returns false. It does not crash or pretend.

### V3: drawing

`DrawBatch`, `MergeCircuits`, `ReadPicture`, `PictureDone` and `GpuSeconds` (`hw/hw/vulkandraw.cpp`), and the shaders
`draw.vert`, `draw.frag` and `merge_circuits.comp` (with `draw.glsl`, the constants they share). A `--gs-replay` run with
`--gs vulkan` is drawn by this device; the window is V4.

- **The draw.** One batch is one draw. The colour and the depth target are storage images that the fragment shader reads and
  writes inside the pixel interlock's critical section (`GL_ARB_fragment_shader_interlock`, `pixel_interlock_ordered`: the
  fragments of one pixel run it one at a time, in the order of the primitives). It is the same shader as Metal's
  (`metalshaders.h`) in the same order of steps: depth test at the GS's sample point, texture function (with the GS's own filter,
  level of detail and region modes), colour combine with the GS's 7 bit fractions, alpha test and its failure modes, fog, the
  destination alpha test (DATE), the blend `((A - B) * C >> 7) + D` with PABE, the colour clamp or wrap, dither, FBA, the frame
  mask and the depth write, on the GS's integers. The depth target is R32_UINT, so the depth test and write are on the GS's 32
  bit value. The draw has no render pass attachments (dynamic rendering with none): every output is a storage image write.
  Anything that can drop a fragment (the early depth test, a failed alpha test with KEEP) drops it before the critical section;
  `draw.frag` is compiled for Vulkan 1.1, where GLSL's `discard` ends the invocation (from 1.3 it only demotes it).
- **Vertexes** are one storage buffer the vertex shader reads (the 32 byte `HwVertex`); a point is drawn as two triangles, so
  nothing depends on large points. Positions are not flipped (Vulkan's y goes down as the GS's does); colours, texture
  coordinates, fog and depth are `noperspective`, as the GS steps them.
- **Pipelines.** One general pipeline for triangles and one for lines, made the first time they are needed, on the render thread.
  Every feature is a branch on the draw's constants. No specialisation, background compile or disk cache (V5).
- **Barriers.** All through the tracker. A batch tells it the colour and depth target (storage read and write, fragment shader),
  its texture and the copy of the depth it tests against (sampled), and the tracker puts the barrier between one batch's writes and
  the next use of the same target. No barrier is needed inside a batch: the interlock orders the pixels. HwGs already splits
  batches wherever the batch's key changes, a texture or copy has to be made from a target, or a read back is asked for; it does
  not split for overlap when the device reads the destination (`PlanExact` and the fixed plan switch that off), so the
  interlock does that job. No second scheme was added.
- **Descriptors.** Every draw makes one descriptor set (a uniform buffer, the vertexes, the texture and its sampler, the depth
  copy, the two targets). Pools are 256 sets each; when one is full the slot uses its next, and makes one when it has none, so
  a command buffer holds any number of draws. Samplers are made once for each filter, wrap and level count.
- **The merge and the picture.** `MergeCircuits` is a compute shader that puts the PCRTC's two circuits over the background
  colour into a texture of the picture's size; `ReadPicture` reads a target's rectangle or that texture back; `PictureDone`
  sends the work. `GpuSeconds` is the GPU's busy time between the two timestamps written at the start and the end of each
  command buffer (negative when the queue has no timestamps).
- **Without the interlock.** V3 refused a GPU with no pixel interlock. V5 has three more blending paths ("V5, part a: the blending paths"
  below); the renderer's device is refused only where none of them can be taken.
- **Selection.** `--gs vulkan` with `--gs-replay` runs the renderer on this device: with `--headless` there is no window and
  no presenter (a small presenter that shows nothing, `runtime/src/presentnull.cpp`, stands in), otherwise OpenGL's window. Any
  other run with `--gs vulkan` still logs what Vulkan would do and draws with OpenGL, until V4.

#### How it is checked

- `vulkan_draw` (`tests/vulkan_draw_test.cpp`): hand-made one-primitive batches. Two GSs get the same register writes and the same
  random local memory; one draws with the CPU code, the other has HwGs on this device as its backend. Then every byte of the 128 KB
  of frame and depth memory is compared. The cases: every blend factor combination (81) in each of CT32, CT24, CT16 and CT16S,
  clamped and wrapped, as triangles and sprites; every depth test with each depth format, with and without the write, in three
  colour formats; every alpha test with every failure mode and four reference values in two formats; frame masks in every
  format; DATE with both DATM, FBA and the depth write; PABE; dither with random matrices; frames in Z32 and Z24 formats; the four
  primitive shapes. A case where HwGs left a draw to the software GS fails the test (it would prove nothing about the GPU).
  There is no textured case in it: textures are drawn by the replays below.
- A batch of 301 blended triangles over the same pixels (the order of drawing matters to the result), compared with the software
  GS. And 40 batches in a pool of four sets, which has to grow.
- Validation: the layer and synchronisation validation are on and any message fails the test.
- **What this proves and what it does not.** lavapipe runs one fragment at a time, so it implements the interlock as nothing: the
  ordering test shows the draw's results are right, not that a GPU keeps the order. The shader enters the interlock once, around
  the whole read-modify-write of both targets, and leaves it after the writes; a real GPU has to confirm the order (step V6).
  Synchronisation validation did not flag a barrier left out before a draw (tried: the colour target's barrier removed, and its
  access narrowed to a read; both stayed clean; the layer did flag a wrong image layout). So a pass is no proof of the barriers'
  sufficiency for fragment shader storage accesses; they follow the tracker's rules (tested with no GPU) and V6's real drivers
  will say more.
- **Known differences from the software GS.** (1) Lines: the software GS puts one pixel for each step along the longer side, the
  GPU draws by its own line rule, as Metal does; 30 of about 112 pixels of the test line differ by a pixel across. (2) A colour
  drawn into a Z16 or Z16S frame is packed as a 16 bit colour by both GPU devices and written as its low 16 bits by the software
  GS (no game draws such a frame). (3) Interpolation: see the replays.
- The replays (`--gs-replay FILE --snapshots DIR --snapshot-every 0.1`, 1x, compared with `tools/compare_replays.py`):

| Recording (vblanks) | Vulkan (lavapipe) vs software | Metal vs software | Vulkan vs Metal |
|---|---|---|---|
| `bar.gsrec` (60) | 34 of 60 vblanks' hashes the same; 1.703% of pixels differ in the 10 pictures, by 10 at most | 34 the same; 1.699%, by 10 at most | 0.018% (424 pixels in 4 pictures), by 4 at most |
| `wild.gsrec` (120) | 4 of 120 the same; 5.596%, by 24 at most | 4 the same; 5.442%, by 24 at most | 0.227% (10,416 pixels in 19 pictures), by 6 at most |

  The same vblanks are identical in the three. No draw was left to the software GS in either recording. The software GS gave the
  same hashes on the Mac and in the Linux VM for both. What differs from the software GS is what the Metal document describes: the
  GPU steps colours and texture coordinates in floating point where the GS steps its own fixed point, which lands a step either
  way on some pixels (mostly by 1 or 2). Vulkan against Metal: the differing pixels are not on the pictures' edges (12 of 424 and 167 of 2,314), and where they differ
  the software GS's value is Metal's for 256 of the bar's 424 and Vulkan's for 164, and for 1,062 and 1,063 of the wild's 2,314
  (leaving out the picture below): the look of a rounding difference between two interpolators, not of one of them being wrong.
  One picture (`wild.gsrec`'s 0.211 s, 8,102 pixels, a smooth gradient at the top right) is Metal's rounding matching
  the software GS at 7,506 of them and llvmpipe's at 470. To make the draw independent of the driver's interpolator, interpolate
  from the primitive's corners in the shader (V5/V6 follow-up); real GPUs' pictures are V6.

### V4: the window

`--gs vulkan` shows the game in a window of Vulkan's own (a build with `PS2_VULKAN=ON`), so the whole game runs on Vulkan on
Windows and Linux. Where there is no Vulkan, no surface for the window, or the swapchain can't be made, the log says why and
OpenGL draws (it never stops the game).

- **One instance, one device.** `hw/hw/vulkangpu.{h,cpp}` (`VulkanGpu`): the instance, device, queue, surface and the single
  barrier tracker, made once and shared (`VulkanGpu::Shared`). The renderer (the render thread) and the presenter (the main
  thread) use the one queue, each submit under `queueLock`.
- **The hand-over.** The renderer copies the shown picture into a slot's image (`VulkanDevice::CopyPicture`, the third slot of
  display.cpp's three) and signals its own timeline semaphore. The presenter waits for that value before it samples the
  image, and signals `VulkanGpu::presented` with the frame's number, which `Present` returns as the fence (`DropFence` does
  nothing). The renderer waits for that number before it reuses the slot. No fences cross the two threads.
- **The presenter** (`runtime/src/presentvk.cpp`, the `Presenter` seam of `presenter.h`): swapchain made at the first
  `Present` and made again when the window changes size or the surface says it is out of date or suboptimal; two frames in flight
  (a fence, an acquire semaphore and descriptor pool for each frame; a render-done semaphore for each swapchain image; the queue
  is idle before a swapchain's semaphores are destroyed); present modes: FIFO (v-sync), mailbox else immediate (v-sync off), FIFO
  relaxed for adaptive v-sync. `SetVsync` and `SetNativeAdaptiveVsync` return false where the surface has no such mode (nothing is
  pretended). In-between frames (`SetInBetween`) are not done: the picture is shown plain.
- **The picture.** All the OpenGL presenter's looks, in GLSL 450 shaders (`hw/hw/shaders/vulkan/present*.frag`, `smaa_*.frag`)
  that follow `presentgl.cpp`: Plain, FXAA, CRT and SMAA (three passes), the scalings Smooth, Sharp and Pixelated, brightness,
  gamma, colour filter (Daltonize) and Reduce Flashing (two history images). The letterbox uses the same whole-number
  truncation of the place as the OpenGL viewport. `glslc` and `spirv-val` check each shader at build time.
- **The PC menus' overlay** (`runtime/src/ui/overlayvk.{h,cpp}`): the `OverlayDevice` on Vulkan (boxes with alpha, glyphs, images,
  a scissor from each clip), drawn into the swapchain after the picture (and into `Capture`'s image).
- **`Capture`** (the `--ui` window shots and `--control window`) renders into an image of the window's size and reads it back.
  A presenter with no window (a hidden or test run) has images only: `Present` returns null and `Capture` works.
- **Resources.** `hw/hw/vulkanresources.{h,cpp}` (`Vk::Resources`): images, buffers, textures from pixels and shaders for the
  presenter and the overlay, with their own sub-allocator.

#### How V4 is checked

- `vulkan_present` (`tests/vulkan_present_test.cpp`): the presenter on its own, offscreen (no window), against a CPU reference
  written in the test from the shaders' arithmetic (sampler weights, FXAA, CRT, Daltonize, SMAA's three passes, Reduce
  Flashing's history, the letterbox): 45 cases (8 scalings, 9 filters, 8 looks, 9 of Reduce Flashing, 5 window shapes, the
  overlay, `CopyPicture`). Every byte is compared; the tolerance of each case is in the test, with its reason. The largest
  difference is 0 or 1 in nearly all (smooth sampling and floats round differently by one step); CRT 1 or 2; FXAA smooth 7
  (tolerance 8: FXAA divides by a small number that makes the sampler's fixed-point weights larger). At pixels where FXAA's
  choice sits within a hair of its threshold, either choice is accepted (counted and printed, a few hundred a case). A mean
  difference over 0.1 also fails (a wrong constant on a small share of pixels would pass a per-byte tolerance).
  `--picture GAME.png` runs the filters, scalings and looks on a picture from the game (a PNG from `--snapshots`): the largest
  difference 0 or 1, FXAA 9, mean under 0.15 (it is a bit higher at exactly twice the picture's size: weights of a quarter and
  three quarters round on a half step).
- Fail first: each of eight shader constants (CRT depth, colour filter, SMAA's corner, FXAA's reduce, the sharp range, the
  overlay image's alpha, Reduce Flashing's step, CRT's grille) was changed, the test failed, and was changed back.
- `vulkan_present_swapchain` (`vulkan_present_test --swapchain 160x120`, ctest, SDL's `offscreen` driver, whose surface is a
  headless one): five swapchains (FIFO, bigger window, mailbox, FIFO again, back), 45 frames, validation clean.
- A real window under Xvfb (the same test, `--swapchain 320x240 --expected FILE --hold 8000`, then `xwd -root`):
  `tools/xwd_compare.py` compares the screen with the reference: the largest difference 1, mean 0.014, no byte over 2. The
  swapchain was made again after a real resize (X window), with FIFO relaxed too.
- The game in a window (`biohazard-file1 --gs vulkan` under Xvfb, SDL's x11 driver): the title screen at 1024x768, the log "swapchain
  of 4 images, 1024x768, FIFO (v-sync)", no validation message.

#### Not done in V4

- In-between frames (`SetInBetween`): not supported, the picture is shown plain.
- A `--gs-replay` does not draw the window's picture (its replay loop runs ahead of the window), so `--ui shot` in a replay is a
  black window with and without Vulkan, and `compare_replays.py` on those pictures proves nothing about the presenter. The
  presenter is judged by the offscreen test and the window runs above.
- Real GPUs and drivers (mailbox and FIFO relaxed on real surfaces, other formats, Windows): V6.

### V5, part a: the blending paths

The draw reads the pixel it writes (the GS's blend, depth test and masks), in the order of the primitives. There are four ways to
give that, chosen at start-up by `hw/hw/vulkanblend.cpp` (a function of lists, tested with no GPU) and logged line by line:

| Path | How the draw reads the destination | Overlapping primitives in one batch |
|---|---|---|
| `interlock` (`VK_EXT_fragment_shader_interlock`, `fragmentShaderPixelInterlock`) | storage images, read and written in the shader's interlock section (`pixel_interlock_ordered`) | ordered by the interlock |
| `attachment` (`VK_EXT_rasterization_order_attachment_access` or the ARM one, `rasterizationOrderColorAttachmentAccess`, with `VK_KHR_dynamic_rendering_local_read`, `dynamicRenderingLocalRead`) | the colour and the depth target are colour attachments (RGBA8 and R32 uint, locations 0 and 1) that the shader also reads as input attachments (`VkRenderingInputAttachmentIndexInfo`, layout `VK_IMAGE_LAYOUT_RENDERING_LOCAL_READ`); the pipeline's `VkPipelineColorBlendStateCreateInfo::flags` has `VK_PIPELINE_COLOR_BLEND_STATE_CREATE_RASTERIZATION_ORDER_ATTACHMENT_ACCESS_BIT_EXT` | ordered by the access order |
| `feedback` (needs `fragmentStoresAndAtomics` only) | the same storage images with no interlock | none: HwGs cuts the batch where two primitives can touch the same pixel, and the barrier tracker puts a barrier between the draws |
| `copy` (the same) | a sampled copy of each target taken just before the draw (`CopyTarget`); the shader reads the copy and writes the target | none: the same cut |

The shader is one file, `draw.frag`, compiled four ways (`BLEND` 0 to 3; the attachment path also with and without the depth
target, `HAS_DEPTH`): the GS's rules are the same lines in all of them, and only `LoadColour`, `LoadDepth`, `StoreColour` and
`StoreDepth` differ. The descriptor layout and the pipelines follow the path (the attachment path's targets are input
attachment descriptors; the copy path has a seventh image, the colour copy).

- **The cut.** `GpuDevice::SplitsAtOverlap()` (false except for `feedback` and `copy`) makes HwGs keep each primitive's shape
  and flush the batch before a primitive that can overlap an earlier one of it: the plan HwGs already uses for OpenGL's shader
  blend (`ShapesOverlap`: bounding boxes, then the triangles' edges with a quarter pixel of room). It is the same code; no second
  scheme. Metal and OpenGL never ask for it, so their batches and pictures are as they were.
- **The ladder.** Automatic: `interlock`, then `attachment`, then `feedback`. `copy` is never chosen by itself except through the
  per-vendor table (`BlendOverrides()`): the table now says that where the feedback path would be taken on NVIDIA (any system) or Intel
  (Windows), the copy path is taken. Both rows are from reports about those drivers' sampled feedback loops, not from a test here
  (the only GPU is Mesa's software driver): a tester's result confirms or removes them (V6). The table's reason is logged when a row
  applies.
- **Switches** (environment variables, for the tests and for a tester): `PS2_VULKAN_BLEND=interlock|attachment|feedback|copy` forces a path
  (and the device does not start, saying why, if the GPU can't do it: no other path stands in); `PS2_VULKAN_BLEND=barriers` is "the
  paths ordered by barriers": `feedback` (or `copy` where the table says so, or where there is no feedback); `PS2_VULKAN_HIDE=interlock,
  attachment,stores` takes capabilities out of what the GPU says it has, so the paths below can be run on a GPU that has the better
  ones (lavapipe has `interlock` and `attachment`; `feedback` and `copy` need no extension).
- **Start-up log.** `graphics: Vulkan: blending: pixel interlock yes, rasterization order attachment access yes, local read of
  attachments yes, fragment shader stores yes, dual-source yes`, then a line for each override, hidden capability or forced choice,
  then `the path is ...`.
- **Refusal.** With no path (no stores and no attachment path; or a forced path the GPU doesn't have) the renderer's device does not
  start, the log says why (`no Vulkan (the GPU can't write its targets from a fragment shader and has no attachment path): OpenGL draws`)
  and the game draws with OpenGL. The device the tests use starts anyway and refuses every draw (counted, logged).

How it is checked (`ctest -R vulkan`, validation and synchronisation validation on, 16 tests):

- `vulkan_blend`: the choice on lists (the ladder, the table, forced, hidden, forced-and-hidden, bad words), no GPU.
- `vulkan_draw`, `vulkan_draw_attachment`, `vulkan_draw_feedback`, `vulkan_draw_copy`: the V3 draw test on each path (the test fails if the
  device took another path than the one forced). On `feedback` and `copy` its 301 overlapping triangles must reach the GPU as many
  batches (cut by HwGs; 266 of them), where the interlock and the attachment path take them in one.
- `vulkan_refusal`, `vulkan_refusal_forced`: every capability hidden, and a hidden interlock that is forced: the renderer's device refuses
  and says why, `VulkanProbe` agrees, the test device still starts and refuses a draw.
- Replays of `bar.gsrec` and `wild.gsrec` through each path against the V4 tip (the interlock path): see the V5 report; the `replay.txt`
  (a hash of every vblank's picture) is byte for byte the same on all four paths.
- **What lavapipe can't show.** It draws one fragment at a time in primitive order, so it cannot show that the `feedback` and `copy`
  cuts, or the `attachment` and `interlock` orderings, are enough on a real GPU. The cut is tested by counting batches and the picture
  by comparison; the ordering by a real GPU (V6).

### V5, part b: speed

Milliseconds on lavapipe (a CPU driver) say nothing about a real GPU, so this part is measured in **counts**: how many draws,
barriers, pipelines, descriptor sets, command buffers and bytes a replay needs. The counts are logged as one line
(`graphics: Vulkan: counts: ...`) when the device is let go of and every `PS2_VULKAN_COUNTS=n` pictures (the program leaves without
letting the device go, so a run's total is the last such line). The same replays are compared with the tip before this part: the
`replay.txt` of `bar.gsrec` and `wild.gsrec` is byte for byte the same in every setting below, with the validation layer clean.

| | what it does | switch |
|---|---|---|
| Pipeline cache | `VulkanGpu` makes one `VkPipelineCache` for the compute kernels and the draw's pipelines. It is filled from `vulkan_pipelines.cache` in the settings folder (or `$PS2_VULKAN_CACHE`) when that file's header (version, vendor id, device id, cache UUID) is this GPU's and this driver's; a file that is not is left alone and replaced. It is written (to `name.new`, then moved over the file) once the general pipelines exist, every 600 pictures when the cache grew, when the compile thread has no more work, and when the GPU is let go of. | `PS2_VULKAN_CACHE=file` |
| General pipelines at start | the draw's pipelines (lines and triangles, with and without the depth attachment on the attachment path) are made when the device starts, so no draw waits for one. | none |
| Specialised pipelines | `draw.frag`'s features (35 constants: texture function, blend equation, depth and alpha tests, frame and depth formats, filters) are specialisation constants. `constant_id` 0 says whether the pipeline is specialised; a general pipeline reads the same values from the draw's uniform block. A draw whose specialised pipeline is ready uses it; otherwise it uses the general pipeline and asks for the specialised one, which a background thread compiles (at most 1024 kinds). The draw never waits. | `PS2_VULKAN_SPECIALISE=background` (default), `sync` (made and waited for when first needed: the tests), `off` |
| Barriers | the barriers a draw needs for its images (texture, depth copy, colour copy, colour target, depth target) are worked out one image at a time as before, by the same tracker, and recorded as one `vkCmdPipelineBarrier2` (`BarrierTracker::UseMany`). No barrier is removed: the pixel interlock orders fragments inside one draw only, so the barrier between two draws of the same target stays. | none |
| Descriptor sets | a draw's uniforms are a dynamic uniform buffer offset and its vertexes are read from the staging buffer starting at the draw's first vertex (`vkCmdDraw`'s `firstVertex`). Draws that bind the same images, sampler and staging buffer share one descriptor set for the length of a command buffer. The vertexes start at a multiple of six vertexes, so `draw.vert`'s grouping of a primitive's vertexes (it counts from vertex 0) is unchanged. | `PS2_VULKAN_REUSE=off` |
| Constants | a draw whose constants are those of the draw before it, in the same staging buffer, does not write them again. | `PS2_VULKAN_REUSE=off` |

The counts, `bar.gsrec` (60 pictures) and `wild.gsrec` (120), on lavapipe. "Before" is the same build with `PS2_VULKAN_SPECIALISE=off
PS2_VULKAN_REUSE=off`: one descriptor set for every draw, every draw's constants written, no specialisation. Its barrier commands are
the barriers it had, since each was its own command.

| | bar before | bar after | wild before | wild after |
|---|---|---|---|---|
| draws | 216 | 216 | 1431 | 1431 |
| command buffers sent | 34 | 34 | 160 | 160 |
| barrier commands | 612 | 357 | 3104 | 1694 |
| barriers | 612 | 612 | 3104 | 3104 |
| descriptor sets made (draws and kernels) | 256 | 174 | 1474 | 931 |
| descriptor sets reused | 0 | 82 | 0 | 543 |
| bytes staged | 6 822 480 | 6 798 624 | 22 549 920 | 22 423 248 |
| general pipelines made at start | 2 | 2 | 2 | 2 |
| specialised pipelines made | 0 | 4 (6 with the sync mode) | 0 | 20 |
| draws that used a specialised pipeline | 0 | 125 of 216 (background; all 216 with `sync`) | 0 | 735 of 1431 (all 1431 with `sync`) |

What these show: the barriers stay as many but go to the driver in fewer calls (42% fewer on `bar`, 45% on `wild`); a third to
two fifths of the descriptor sets are no longer made; the staging traffic is the vertexes, and the constants a draw shares with the
one before are a tiny part of it (24 kB and 127 kB), so that saving is small and honest to say so. The pipelines a scene needs are
few (6 and 22 in all): on a driver that takes seconds to compile each, the cache and the background thread are what keep a new scene
from stopping. lavapipe's compile times (0.14 s for the two general pipelines; 1 to 2 s for 20 specialised ones, on a thread of
its own) are the only times measured and are a CPU driver's.

**What was not measured:** time on a real GPU, whether a driver's own pipeline cache really makes the second start faster
(lavapipe's cache holds no pipelines: it returns a 20-byte header, so the tests prove the file handling and the refusal of another
GPU's file, not a saved compile), and the memory the specialised pipelines take on a driver that keeps them in full.

How it is checked (watch each fail first):

- `vulkan_barriers`: `UseMany` against `Use` one image at a time: the same barriers in the same order for 300 random sets of
  uses, in fewer commands; an unknown image, an image twice and nine images are refused with nothing recorded.
- `vulkan_pipeline_cache`: no file, a file written, the file read back whole, another GPU's file (the vendor changed) not used and
  replaced, a file of garbage, a file cut short, and no file named.
- `vulkan_draw`: new cases `reuse` (40 draws that bind the same images make 3 sets and reuse 39) and `specialise` (30 draws twice,
  the second time with the specialised pipelines made; the picture against the software GS, and the draws counted as having used
  them); `vulkan_draw_specialise_sync` and `vulkan_draw_specialise_off` run that case in the two other modes. The `pools` case now
  turns the reuse off, so it still makes a set for each draw and grows the pools.
- Replays of both recordings in every mode (`off`, `sync`, the default; reuse on and off) against the tip before this part: all
  `replay.txt` the same, validation and synchronisation validation clean.

### V5, part c: choosing it

The Display tab's **Renderer** row (`DisplaySetting::Renderer`) lists OpenGL, Vulkan (only where the build has it: `VulkanBuilt()`;
never on a Mac, which stays on Metal) and Software; on Apple silicon it is OpenGL, Metal and Software as before. `graphics.txt`
says `renderer = vulkan`, `--gs vulkan` and `$PS2_GS=vulkan` name it for a run, and a game's own default can be `"vulkan"`.
**The default is not changed**: Metal on Apple silicon, OpenGL elsewhere; Vulkan is chosen by the player.

Every way it can fail logs why, and the game draws with OpenGL:

| Failure | What happens | How it is tested |
|---|---|---|
| a build without Vulkan | the row is not offered; `renderer = vulkan` in the file logs `this build has no Vulkan` and OpenGL draws | the Mac build (`PS2_VULKAN=OFF`) |
| no loader (`libvulkan`, `vulkan-1.dll`) | `no Vulkan loader (libvulkan) on this machine` | `vulkan_unavailable_loader` (`PS2_VULKAN_LIBRARY` names a loader that is not there); replay with the same |
| a loader with no driver | `no Vulkan driver (VK_ERROR_INCOMPATIBLE_DRIVER)` | `vulkan_unavailable_driver` (`VK_ICD_FILENAMES` and `VK_DRIVER_FILES` point nowhere); replay with the same |
| a GPU with no blending path | the reason from part a | `vulkan_refusal`, `vulkan_refusal_forced` |
| the window has no Vulkan surface | `this window has no Vulkan surface`, then `the Vulkan window couldn't be made ...: OpenGL draws` | a run on the dummy video driver (below) |
| the graphics card stops answering during a run | `VK_ERROR_DEVICE_LOST` from any call marks the GPU lost: one line on the log, `vulkan_lost.txt` written in the settings folder, and from then on the renderer's device and the presenter send and wait for nothing. The program goes on with a frozen picture. | `vulkan_lost` (`PS2_VULKAN_LOSE_AFTER=3` stops sending command buffers after the third, as if the card had gone: later calls fail at once, no hang, validation clean) and a replay with `PS2_VULKAN_LOSE_AFTER=12` |
| the start after a loss | with Vulkan coming from `graphics.txt`, the start logs why, draws with OpenGL, writes `renderer = hardware` into `graphics.txt` and takes `vulkan_lost.txt` away; choosing Vulkan in the Display tab is how it comes back. With `--gs vulkan` or `$PS2_GS` it is tried again and the note stays. | run in the VM: the four starts in the report |

What is not proved: the loss is simulated (a real driver's `VK_ERROR_DEVICE_LOST` can arrive from any call, and the code treats every
`Check` and the presenter's acquire, present and submit alike, but only a real GPU reset shows that no driver call after it
crashes); and a window with no Vulkan surface ends the run on the dummy video driver in the VM, because that driver has no OpenGL
either (OpenGL alone ends the same way: `no window to draw in`).

Other switches added by this part: `PS2_VULKAN_LIBRARY=name` (the loader to open when SDL's video driver has none of its own),
`PS2_VULKAN_LOSE_AFTER=n`.

### V5, part d: building it for Windows and Linux downloads

- **Headers.** `third_party/vulkan-headers/` has the Khronos C headers (release 1.4.341: the files of Ubuntu's `libvulkan-dev`, unchanged,
  with the Apache-2.0 licence text, a README and checksums). CMake uses a system's `vulkan/vulkan.h` (a package, `VULKAN_SDK`) when
  there is one and these when not, so the Mac that cross-builds the Windows download needs nothing installed. They are only read by the
  compiler: nothing is linked.
- **No link dependency.** The program opens the Vulkan library at run time through SDL (`SDL_Vulkan_LoadLibrary`, else
  `libvulkan.so.1` / `vulkan-1.dll` by name). Checked: the Linux program's `readelf -d` lists no `libvulkan`, and the MinGW tests' import
  tables (`objdump -p`) list no `vulkan-1.dll`. A machine without the library draws with OpenGL.
- **The shaders are committed as SPIR-V.** `hw/hw/shaders/vulkan/shaders.txt` lists them; `hw/hw/shaders/vulkan/generated/vulkanshaders.cpp`
  (2.5 MB: the SPIR-V as arrays of numbers) is what `glslc` makes from them. The reason: the Windows download is built on a Mac, which has no
  `glslc` (it comes with the Vulkan SDK or a Linux package), and a person who builds the game should not need the SDK. So the build
  compiles the shaders when it finds `glslc` and `spirv-val`, and otherwise uses the committed file; the build stops with a message when
  the sources have changed and the committed file has not. The file starts with a fingerprint of the sources
  (`cmake/vulkan_shaders_hash.cmake`: every shader, include, the list and the embedding script) and the `glslc` that made it.
- **Making them again.** After any change to a shader: `tools/make_vulkan_shaders.sh`, then commit `generated/`. It runs `glslc` and
  `spirv-val` itself, or in the Linux VM (`limactl shell bh-linux`) where the machine has none.
- **The test.** `vulkan_shaders_fresh` (no GPU): the fingerprint in the committed file is the sources' fingerprint; and, in a build with
  `glslc` of the same version as the one that made the file, what this build's `glslc` made is the committed file byte for byte (another
  version's SPIR-V differs, so then only the fingerprint is compared, and the test says so). Edit a shader without making the file again
  and it fails; so does a build without `glslc`, at configure time.
- **Checked.** In the Linux VM: a build with no `glslc` and no system Vulkan headers (both hidden from CMake) used the headers in
  `third_party` and the committed shaders, and its draw test passed on lavapipe with validation clean. On the Mac (which has neither):
  the Windows cross-build with MinGW-w64, `-DPS2_VULKAN=ON`, compiled and linked `ps2hw`, `ps2runtime` and the Vulkan tests as `.exe`.
  **Nothing built for Windows has been run:** that is compile and link only.
- **Release packages.** `tools/make_windows.py` and `tools/make_linux.py` package whatever build they are given, so they need no change:
  a build configured with `-DPS2_VULKAN=ON` is packaged like any other, and the default build is the same as before.

## Building and running

```sh
cmake -S . -B build -G Ninja -DPS2_VULKAN=ON ...   # the usual options, FILE1_DISC and the rest
ninja -C build vulkan_device_test vulkan_barriers_test vulkan_allocator_test vulkan_target_test vulkan_memory_test vulkan_texture_test vulkan_draw_test vulkan_present_test
PS2_VULKAN_VALIDATION=1 ctest --test-dir build -R vulkan
```

`PS2_VULKAN` is off by default: then `hw/hw/novulkan.cpp` stands in, `MakeVulkanDevice` returns null and nothing else changes.
On: the Vulkan headers are those of the machine (`libvulkan-dev`, or the Vulkan SDK's `VULKAN_SDK`) or, with none, `third_party/vulkan-headers`.
`glslc` and `spirv-val` (the Vulkan SDK, or the `glslc` and `spirv-tools` packages) are used when found, and the shaders committed in
`hw/hw/shaders/vulkan/generated` otherwise (part d, above).

`--gs vulkan`, `$PS2_GS=vulkan` or `renderer = vulkan` in graphics.txt asks for it. It draws a `--gs-replay` (V3) and the game in a window (V4). When Vulkan is
missing, fails to start, has no pixel interlock, has no surface for the window or no swapchain, the log says why and OpenGL draws.
A replay with the Vulkan device: `biohazard-file1 --disc ISO --headless --mute --gs vulkan --scale 1 --gs-replay FILE.gsrec
--snapshots DIR` (`SDL_VIDEODRIVER=dummy`, and `PS2_VULKAN_VALIDATION=1` for the layer).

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
- `vulkan_draw`: the draw against the software GS (above).
- `vulkan_present`, `vulkan_present_swapchain`: the presenter, the overlay and the hand-over (V4, above).
- `vulkan_texture`: every texture format with every CLUT form (CSM1 and CSM2, all four CLUT pixel formats, any CSA, TEXA with and
  without AEM), three levels and a part decode, against `Gs::BackendTexel`; uploads, mipmaps of odd sizes, the upscale (the one
  check with a tolerance, one step of a colour: it is floating point).

They use fixed seeds and `PS2_VULKAN_VALIDATION=1`, which ctest sets for them.

## For testers (V6)

`tools/vulkan_selftest.sh BUILD_DIR [--disc FILE.iso --replay FILE.gsrec] [--blend PATH]` is the one command. It prints the GPU and its
driver, the blending path chosen, the results of the Vulkan tests with the validation layer on, and (with a disc and a recording) a
hash of a replay and the run's counts. Build first with `-DPS2_VULKAN=ON` (the Vulkan SDK or the `vulkan-validationlayers` package for
the layer; nothing else).

What to send back, and what it tells:

- **The log lines** `blending: ...` and `the path is ...`. Whether a card with the interlock takes it (NVIDIA, AMD, Intel), and
  whether the table's rows (NVIDIA any system, Intel on Windows: `feedback` replaced by `copy`) are right. Run again with
  `--blend feedback` and `--blend copy` on a card that has `interlock` and see which pass.
- **Any test failure or validation message.** The first is a bug; the second is the layer's complaint (`SYNC-HAZARD-*` is a barrier too
  narrow for this driver).
- **The replay hash.** `replay.txt` has one hash per picture; two runs of the same recording agree when the pictures are the same, bit
  for bit. On lavapipe (the interlock path, and the other three paths) `bar.gsrec` gives `ddd35354a3bc1cd6fa2a9ea069389b927b6a60b1b1585175565141e89db51e1a`
  and `wild.gsrec` `4efb49f6fc0c5e086717f317f653183be4c69367c9c1d088a1e376484e2bdbab`. A real card may differ in a few pixels of the
  edges (the test allows up to 112 words in `vulkan_draw`); a picture that differs a lot, or on a path that passed on lavapipe, is the
  finding to report with the images (`--snapshots DIR`).
- **Things only a real card can show:** that the `feedback` and `copy` cuts keep overlapping primitives in order (lavapipe is ordered
  anyway), whether `VK_ERROR_DEVICE_LOST` ever happens and whether the next start falls back as described in part c, whether a driver's
  pipeline cache makes the second start quicker (`vulkan_pipelines.cache` grows past its few bytes), whether the specialised pipelines
  help (`PS2_VULKAN_SPECIALISE=off` against the default, `counts:` lines and a frame timer), and Windows, which has never been run.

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

- **Real GPUs (V6).** Everything above ran on lavapipe, Mesa's CPU driver: it draws one fragment at a time in order, so it cannot show
  that the interlock, the attachment ordering or the cuts of the `feedback` and `copy` paths are enough on a real GPU; its pipeline
  cache holds nothing; its timings say nothing about a GPU. The per-vendor table (NVIDIA, Intel on Windows) is from reports. The
  tester's one-command check is `tools/vulkan_selftest.sh` (below).
- **Windows.** The Windows build is compiled and linked, never run.
- **Counted, not timed.** Part b measures counts; no frame time on a GPU has been measured.
- **Older Vulkan and the Mac.** Vulkan older than 1.3 (OpenGL draws there); MoltenVK on the Mac (it needs
  `VK_KHR_portability_enumeration`; the Mac stays on Metal).
- **Smaller things.** More than one level or layer in the barrier tracker (levels are made single-level views by the mipmap and decode
  shaders), a texture or target larger than the device's image limit, more than 8 rectangles in one merge group, an upscale that
  matches Metal bit for bit (both are Catmull-Rom, floating point), and an interpolation that does not depend on the driver. The
  descriptor-set reuse key's texture is covered by the replay comparison, not by a unit test (the draw test draws untextured).
