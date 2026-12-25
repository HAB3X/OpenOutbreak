#!/bin/bash
# Makes the committed Vulkan shaders: the SPIR-V of every shader in ps2-native-runtime/hw/hw/shaders/vulkan/shaders.txt, compiled by
# glslc, checked by spirv-val and written as ps2-native-runtime/hw/hw/shaders/vulkan/generated/vulkanshaders.cpp. Run it after a
# change to any shader source, then commit generated/. Why they are committed: docs/vulkan.md ("Building the shaders").
#
#   tools/make_vulkan_shaders.sh
#
# It needs cmake, ninja, glslc and spirv-val (the Vulkan SDK, or the glslc and spirv-tools packages). Where this machine has no glslc
# (the Mac) and the Linux VM "bh-linux" (lima) is there, it runs itself in the VM: the repository is mounted there at the same path.
# BUILD=dir names the folder to configure in (default: a new folder in $TMPDIR, deleted afterwards).
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)

if ! command -v glslc > /dev/null || ! command -v spirv-val > /dev/null; then
    if command -v limactl > /dev/null && limactl list --format '{{.Name}}' 2> /dev/null | grep -qx "${VM:-bh-linux}"; then
        echo "no glslc here: running in the Linux VM ${VM:-bh-linux}"
        exec limactl shell "${VM:-bh-linux}" -- bash "$root/tools/make_vulkan_shaders.sh"
    fi
    echo "make_vulkan_shaders.sh: glslc and spirv-val weren't found (install the Vulkan SDK, or glslc and spirv-tools)" >&2
    exit 1
fi

if [ -n "${BUILD:-}" ]; then
    build=$BUILD
    keep=1
else
    build=$(mktemp -d)/build
    keep=0
fi
echo "glslc: $(glslc --version | head -1)"
# (the project wants a disc image named to configure; none is read: only the shader target is built)
cmake -S "$root" -B "$build" -G Ninja -DPS2_VULKAN=ON -DFILE1_DISC=/nonexistent/no-disc-needed.iso > "$build.configure.log" 2>&1 || { tail -20 "$build.configure.log"; exit 1; }
nice ninja -C "$build" update_vulkan_shaders > "$build.build.log" 2>&1 || { grep -E "error|FAILED" "$build.build.log" | head -20; exit 1; }
if [ "$keep" = 0 ]; then
    rm -rf "$(dirname "$build")"
    rm -f "$build.configure.log" "$build.build.log"
fi
generated="$root/ps2-native-runtime/hw/hw/shaders/vulkan/generated/vulkanshaders.cpp"
echo "wrote $generated"
head -3 "$generated" | cut -c1-120
echo "Commit ps2-native-runtime/hw/hw/shaders/vulkan/generated/."
