# Building for Intel Macs (x86_64)

Both games build as x86_64 macOS programs from the same sources as the Apple-silicon build. The x86_64 build goes in its
own folder, `build-x86_64/`, next to the usual `build/`.

**What has been proven, and what hasn't.** Everything below was checked on an Apple-silicon Mac (M4, macOS 26.6) running
the x86_64 programs under Rosetta 2, Apple's translator for Intel code. That shows the x86_64 code works. It does not
prove the games run on a real Intel Mac: no Intel Mac was available. The main difference on real hardware is the
graphics (see "Graphics on an Intel Mac" below).

## What you need

- Xcode (or its command-line tools), CMake and Ninja: `brew install cmake ninja`.
- Python 3 with Pillow and NumPy for the build's tools (the same as the Apple-silicon build; it can stay arm64).
- SDL3 built for x86_64. Homebrew's SDL3 on an Apple-silicon Mac is arm64 only, so build SDL3 yourself:

  ```sh
  git clone --branch release-3.4.16 https://github.com/libsdl-org/SDL.git ~/Developer/sdl3-src
  cmake -S ~/Developer/sdl3-src -B ~/Developer/sdl3-src/build-x86_64 -G Ninja \
        -DCMAKE_OSX_ARCHITECTURES=x86_64 -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 -DCMAKE_BUILD_TYPE=Release \
        -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF -DCMAKE_INSTALL_PREFIX=$HOME/Developer/sdl3-x86_64
  cmake --build ~/Developer/sdl3-src/build-x86_64 && cmake --install ~/Developer/sdl3-src/build-x86_64
  ```

  Leave SDL's tests off: one of them links Homebrew's FFmpeg, which is arm64 only, and the build stops there.

  (On an Intel Mac, `brew install sdl3` gives an x86_64 SDL3 and the usual build steps work unchanged.)
- Your disc images, as for the Apple-silicon build.

## Building

```sh
cmake -S . -B build-x86_64 -G Ninja -DCMAKE_OSX_ARCHITECTURES=x86_64 \
      -DCMAKE_PREFIX_PATH=$HOME/Developer/sdl3-x86_64 \
      -DFILE1_DISC=/path/to/file1.iso -DFILE2_DISC=/path/to/file2.iso
cmake --build build-x86_64
```

This gives `build-x86_64/biohazard-file1` and `build-x86_64/biohazard-file2`. `lipo -archs` on each says `x86_64`. The
recompiler's tools run on the build Mac's own Python, so nothing about them changes.

## What the x86_64 build needed

- One fix, in the recompiler: the register r0 read as 64 bits was written as a plain C `0`, an `int`, so a 64-bit shift of
  it by 32 or more (`dsll32`, `dsllv`) was undefined in C. The compiler could leave any value there, and different
  processors could get different values. It is now `(u64)0` / `(s64)0` (`ps2-native-runtime/recomp/codegen.py`, tested in
  `recomp/test_recomp.py`).
- Nothing else. The runtime already switches host stacks on x86-64 as well as arm64 (`runtime/src/cpu.cpp`, the System V
  calling convention), and `_longjmp` between those stacks works on macOS because it only restores registers.

## Testing under Rosetta 2

An x86_64-only program runs under Rosetta by itself; `arch -x86_64` makes that explicit (and picks the Intel half of a
universal program). Headless, with pictures and the sound written to a file:

```sh
arch -x86_64 build-x86_64/biohazard-file1 --disc /path/to/file1.iso --patch build-x86_64/english-file1.patch \
     --headless --run-seconds 90 --snapshots /tmp/shots --snapshot-at 30,60 --audio-dump /tmp/file1.wav
```

Make the English patch with `PS2_RUNTIME_DIR=$PWD/ps2-native-runtime python3 tools/bh_build_patch.py file1
build-x86_64/english-file1.patch` (the patch is the same for every processor). `--audio-dump` writes the mixed output as a
16-bit stereo WAV, so the sound can be checked without listening. `--gs hardware` uses the OpenGL renderer instead of
Metal, which is what an Intel Mac's GPU gets.

## Making the apps

`tools/make_app.py` takes `--arch arm64|x86_64|universal`. `arm64` is the default and behaves as before. `x86_64` takes the
program from `build-x86_64/`. `universal` joins the programs of `build/` and `build-x86_64/` with `lipo`, and does the
same with the SDL3 each was linked with (Homebrew's arm64 one and `~/Developer/sdl3-x86_64`'s). The launcher
(`make_app.py launcher --arch ...`) is built for the same processors.

```sh
python3 tools/make_app.py both --arch universal --out /tmp/apps
python3 tools/make_app.py launcher --arch universal --out /tmp/apps
```

A launcher made with `--out` takes the game apps from the same folder.

**Releases for Intel are blocked by the bundled Python's packages.** A release app carries python.org's Python 3.13 to
build the English patch on the player's Mac. That Python is universal (arm64 and x86_64), but Pillow and NumPy were
installed by pip for arm64 only, so `make_app.py --release --arch x86_64` (or `universal`) stops and lists the files
without x86_64 code. To fix it, get the x86_64 wheels of the same versions (Pillow 11.2.1 and NumPy 2.2.5 for CPython
3.13) and join each of their `.so` and `.dylib` files with the installed arm64 ones using `lipo -create`. That has not been
done yet.

## Graphics on an Intel Mac

The Metal renderer draws the PS2's blending in the fragment shader by reading the target it draws into. Only Apple's GPUs
can do that, so the runtime checks for one (`MTLGPUFamilyApple1` in `hw/hw/metaldevice.mm`). On an Intel Mac's AMD or
Intel GPU it logs `graphics: no Metal presenter: OpenGL draws` and uses the OpenGL renderer instead. Under Rosetta the
GPU is still Apple's, so the Metal path is what ran there. The OpenGL path was also run under Rosetta (`--gs hardware`),
but on Apple's GPU, not on real Intel or AMD graphics.

## Which Macs

The build targets the SDK's macOS by default, so the programs say macOS 26 at least (`otool -l` shows `minos 26.0`).
macOS 26 is the last macOS for Intel Macs. Apple lists four Intel models for it: MacBook Pro 16-inch (2019), MacBook Pro
13-inch (2020, four Thunderbolt 3 ports), iMac 27-inch (2020) and Mac Pro (2019).

To reach older Intel Macs, add `-DCMAKE_OSX_DEPLOYMENT_TARGET=11.0` (or later) when configuring. File 1 and the runtime
compile at 11.0 with no availability warnings, and the SDL3 above is built for 11.0. The launcher needs macOS 14. Nothing
was run on a macOS older than 26.

## What was checked (2026-12-01, Rosetta 2 on an M4)

| | result |
|---|---|
| Build | both games, x86_64, no errors |
| File 1 | title menu at 20 s, in the Outbreak scenario (J's Bar) at 63 s, 30 frames a second, Metal at 4x |
| File 2 | title menu at 21 s, in Wild Things (the zoo) at 79 s, 30 frames a second, Metal at 4x |
| Sound | the `--audio-dump` of each run has sound in most seconds after the logos, also in play (RMS about 2,000 to 6,000 of 32,767), and no clipped samples |
| OpenGL renderer | File 1 with `--gs hardware`: title menu at 19 s, in the bar at 63 s, 30 frames a second, sound |
| Apps | a universal File 1 app (`make_app.py file1 --arch universal`): program and SDL3 both `x86_64 arm64`, signature good; launched with `arch -x86_64` it ran translated by Rosetta and reached PRESS START. The default arm64 app is made as before |
| Launcher | builds universal (`swift build --arch arm64 --arch x86_64`); not bundled, since that needs both games' apps and File 2's couldn't be made here (below) |
| Tests | `ctest` passes in both build folders (the x86_64 tests run under Rosetta); the recompiler's tests pass |
| Apple silicon | the arm64 build from the same branch still builds and reaches the title menu |

File 2 was run from a disc image that is a fan translation of v1.03 (the only File 2 image on the test Mac). Its code is
the same as v1.03's and only its text differs, but the recompiler checks the executable, so the v1.03 executable from an
earlier build was put in `build-x86_64/generated/`. The English patch can't be made from that image, so File 2 ran without
it, and its dev app (which builds the patch) wasn't made.

Not checked: a real Intel Mac, real AMD or Intel graphics, macOS older than 26, game controllers, online play, and a
release (zipped) app for Intel.
