#!/bin/bash
# One command to check the Vulkan renderer on a machine (a tester's graphics card): prints the GPU and its driver, the blending path
# chosen for it, the Vulkan tests' results, and a hash of a replayed stretch of the game's graphics.
#
#   tools/vulkan_selftest.sh BUILD_DIR [--disc FILE.iso --replay FILE.gsrec] [--blend interlock|attachment|feedback|copy]
#
# BUILD_DIR is a build made with -DPS2_VULKAN=ON (docs/building-*.md). The tests need the validation layer (the Vulkan SDK, or the
# vulkan-validationlayers package). The replay needs a recording of the game's graphics (a .gsrec made with --gs-record from your own
# disc) and the disc; without them the replay is left out and said so. --blend forces one blending path for the tests and the replay,
# to try the paths a card has besides the one chosen for it. Nothing is changed outside a scratch folder, which is deleted at the end.
set -u
build=${1:-}
[ -n "$build" ] && shift
disc=""; replay=""; blend=""
while [ $# -gt 0 ]; do
    case "$1" in
        --disc) disc=$2; shift 2 ;;
        --replay) replay=$2; shift 2 ;;
        --blend) blend=$2; shift 2 ;;
        *) echo "unknown argument: $1" >&2; exit 2 ;;
    esac
done
if [ -z "$build" ] || [ ! -x "$build/vulkan_device_test" ]; then
    echo "usage: tools/vulkan_selftest.sh BUILD_DIR [--disc FILE.iso --replay FILE.gsrec] [--blend PATH]" >&2
    echo "BUILD_DIR must be a build made with -DPS2_VULKAN=ON (vulkan_device_test is built by 'cmake --build BUILD_DIR')" >&2
    exit 2
fi
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT
export PS2_VULKAN_VALIDATION=1
[ -n "$blend" ] && export PS2_VULKAN_BLEND=$blend

echo "== The graphics card"
"$build/vulkan_device_test" > "$scratch/device.txt" 2>&1
code=$?
if [ $code -eq 77 ]; then
    echo "no usable Vulkan here: $(grep -h 'SKIP' "$scratch/device.txt" | head -1)"
    echo "(the game would draw with OpenGL)"
    exit 0
fi
grep -h "device 0\|device [0-9]*:\|using \|blending:" "$scratch/device.txt" | sed 's/^graphics: Vulkan: /  /' | sort -u | head -12
echo "  blending path chosen: $(grep -h 'the path is' "$scratch/device.txt" | tail -1 | sed 's/.*the path is //')"
echo "  Vulkan device test: exit $code"

echo "== The tests (with the validation layer and synchronisation validation)"
( cd "$build" && ctest -R vulkan 2>&1 ) > "$scratch/ctest.txt"
grep -E "tests passed|Failed|\*\*\*|Skipped|Not Run" "$scratch/ctest.txt" | sed 's/^/  /' | head -20
passed=$(grep -c "Passed" "$scratch/ctest.txt")
echo "  $passed tests passed ($(grep -c 'Test *#' "$scratch/ctest.txt") run)"

echo "== A replay of the game's graphics"
if [ -n "$disc" ] && [ -n "$replay" ] && [ -f "$disc" ] && [ -f "$replay" ]; then
    program="$build/biohazard-file1"
    [ -x "$program" ] || program="$build/biohazard-file2"
    mkdir -p "$scratch/settings" "$scratch/home" "$scratch/snap"
    env HOME="$scratch/home" SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy PS2_VULKAN_COUNTS=1 "$program" --disc "$disc" --headless --mute --gs vulkan --scale 1 \
        --settings "$scratch/settings" --gs-replay "$replay" --snapshots "$scratch/snap" --snapshot-every 0.1 > "$scratch/replay.txt" 2>&1
    echo "  exit $?; validation messages: $(grep -c 'validation \(error\|warning\)' "$scratch/replay.txt")"
    grep -h "gs replay: pass" "$scratch/replay.txt" | sed 's/^\[ps2\] /  /' | head -2
    grep -h "Vulkan: counts" "$scratch/replay.txt" | tail -1 | sed 's/^graphics: Vulkan: /  /' | cut -c1-400
    if [ -f "$scratch/snap/replay.txt" ]; then
        if command -v sha256sum > /dev/null; then hash=$(sha256sum "$scratch/snap/replay.txt" | cut -d' ' -f1); else hash=$(shasum -a 256 "$scratch/snap/replay.txt" | cut -d' ' -f1); fi
        echo "  replay hash (sha256 of replay.txt, one line for every picture): $hash"
        echo "  the same recording on lavapipe, the interlock path: see docs/vulkan.md ('For testers')"
    else
        echo "  no replay.txt was written: see the log's last lines"; tail -5 "$scratch/replay.txt" | sed 's/^/    /'
    fi
else
    echo "  left out: give --disc FILE.iso and --replay FILE.gsrec"
fi
