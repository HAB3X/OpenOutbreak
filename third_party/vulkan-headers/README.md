# Vulkan headers

The C headers of the Khronos Vulkan API, so that a build with `PS2_VULKAN=ON` needs no Vulkan package on the machine that builds
it (the Windows download is built on a Mac with MinGW-w64, which has none). Nothing here is linked: the game opens the Vulkan
library at run time (`hw/hw/vulkangpu.cpp`).

- **Version:** `VK_HEADER_VERSION` 341 (Vulkan 1.4.341).
- **Source:** the files of Ubuntu 26.04's `libvulkan-dev` package (version 1.4.341.0-1), copied unchanged from `/usr/include/vulkan`
  and `/usr/include/vk_video`. `SHA256SUMS` has each file's checksum (`cd include && sha256sum -c ../SHA256SUMS`).
- **Left out:** the C++ bindings (`vulkan.hpp` and its companions, `vulkan.cppm`), which nothing here uses.
- **Licence:** each file says `SPDX-License-Identifier: Apache-2.0` and "Copyright The Khronos Group Inc." `LICENSE.txt` is the
  Apache License 2.0, as `/usr/share/common-licenses/Apache-2.0` has it. The rest of this project is MIT; Apache-2.0 allows that.
- **Used when:** CMake finds no `vulkan/vulkan.h` of its own (a system package, or `VULKAN_SDK`). A system's headers win.

To update: copy the same files from a newer package, change the version above, rerun the checksums, and build.
