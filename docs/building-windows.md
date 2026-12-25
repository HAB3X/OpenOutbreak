# Building for Windows

The games build for Windows x64 with MinGW-w64, cross-compiled from a Mac. The disc's recompile (Python: the runtime's
`recomp/`, this repository's `tools/`, File 1's transplant with both discs) runs on the Mac; only the generated C, the runtime
and the game layer are compiled for Windows. Graphics on Windows use the runtime's OpenGL device (Metal is Apple's only), or Vulkan when
the build has it (below).

What has and hasn't been checked is at the end: **no build has been run on real Windows hardware yet.**

## What the Mac needs

- Homebrew's `cmake`, `ninja` and `mingw-w64` (gcc 16): `brew install cmake ninja mingw-w64`.
- SDL 3 built for MinGW-w64, installed in a folder (`bin/SDL3.dll`, `lib/libSDL3.dll.a`, `include/`, `lib/cmake/SDL3`). From
  SDL's source (3.4.16 here):

  ```sh
  cmake -S sdl3-src -B sdl3-build-mingw -G Ninja -DCMAKE_TOOLCHAIN_FILE=/path/to/mingw-w64-toolchain.cmake \
        -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=$HOME/Developer/sdl3-mingw64
  cmake --build sdl3-build-mingw && cmake --install sdl3-build-mingw
  ```

- A CMake toolchain file for MinGW-w64, e.g. `mingw-w64-toolchain.cmake`:

  ```cmake
  set(CMAKE_SYSTEM_NAME Windows)
  set(CMAKE_SYSTEM_PROCESSOR x86_64)
  set(CMAKE_C_COMPILER x86_64-w64-mingw32-gcc)
  set(CMAKE_CXX_COMPILER x86_64-w64-mingw32-g++)
  set(CMAKE_RC_COMPILER x86_64-w64-mingw32-windres)
  set(CMAKE_FIND_ROOT_PATH /opt/homebrew/opt/mingw-w64/toolchain-x86_64)
  set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
  set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
  set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
  ```

- The Mac's own Python 3 with Pillow and NumPy (as for the Mac build), which runs the recompiler and the patch tools.
- Your disc images, as for the Mac build.

## Building

```sh
cmake -S . -B build-windows -G Ninja \
      -DCMAKE_TOOLCHAIN_FILE=/path/to/mingw-w64-toolchain.cmake \
      -DCMAKE_PREFIX_PATH=$HOME/Developer/sdl3-mingw64 \
      -DFILE1_DISC=/path/to/file1.iso -DFILE2_DISC=/path/to/file2.iso
cmake --build build-windows > build-windows/build.log 2>&1; echo $?
grep -E "error|FAILED" build-windows/build.log | cut -c1-200 | head
```

This makes `build-windows/biohazard-file1.exe` and `biohazard-file2.exe` with `SDL3.dll` copied beside them and the
runtime's manifest in each (`ps2_windows_program`: UTF-8 file paths, long paths, per-monitor DPI), and the disc-free tests (`partner_ai_brain_test.exe` and the others). The programs are linked `-static`: libgcc, libstdc++ and
winpthreads are inside them, so SDL3.dll is the only DLL they need besides Windows's own.

On Windows the game's settings, keys and saves are in `%APPDATA%\PS2 Native Runtime\<the disc's executable>` (the
runtime's choice; `ps2-native-runtime/docs/windows.md` has the runtime's side of the port).

### With Vulkan

Add `-DPS2_VULKAN=ON` to the configure line for a download that can draw with Vulkan (a choice in the game's Display tab; OpenGL stays
the default). Nothing else is needed on the Mac: the Vulkan headers are in `third_party/vulkan-headers`, and without `glslc` the
build uses the shaders committed in `ps2-native-runtime/hw/hw/shaders/vulkan/generated`. The program does not link Vulkan: it opens
`vulkan-1.dll` (the graphics card's driver installs it) when the player chooses Vulkan, and draws with OpenGL if it is not there.
`ps2-native-runtime/docs/vulkan.md` has the rest. `tools/make_windows.py` packages the build as it is; it needs no option for Vulkan.

GNU ld reads static libraries once, left to right, and the runtime's VU1 translator reads tables in the game's recompiled
code, so on MinGW each game links its code and the runtime as one group (`$<LINK_GROUP:RESCAN,...>`, in `CMakeLists.txt`).

gcc is about four times slower than clang on the generated code (File 2's `code_000.c` at -O1: 5.6 s against 1.2 s; the
largest VU1 file 17.5 s against 3.8 s), but a whole build is still minutes on a 10-core Mac, so the build uses gcc.

## The folder for players

```sh
python3 tools/make_windows.py both --build build-windows [--python DIR]
```

makes `build-windows/dist/Biohazard-Outbreak-File1-Windows/` (and File 2's) and a zip of each: the game, SDL3.dll, `Play.cmd`,
the English patch builder, the licences and a README. The player opens `Play.cmd`: the game asks for the disc image the first
time, `tools/windows_play.py` makes the English patch from it, and the game starts in English (as the Mac app does,
docs/adr/0001).

The patch builder needs Python with Pillow and NumPy on the player's computer. With `--python DIR` the folder carries its own:
DIR must hold Python 3.13's Windows embeddable package and the Windows wheels of Pillow and NumPy (`tools/make_windows.py`
says where each comes from; the tool downloads nothing). Without it, `Play.cmd` uses the computer's own Python (`py -3`),
which suits a developer's machine only.

Why the embeddable Python: it is the official python.org build, 10 MB zipped, needs no installer and nothing outside the
folder, and the Mac app already works this way (a bundled Python makes the patch). The alternatives were worse: shipping a
ready-made patch isn't possible (it holds data from the disc), asking players to install Python and two packages is a
support burden, and freezing the builder into an .exe (PyInstaller) needs a Windows machine to build.

## Testing with Wine on the Mac

Wine runs the Windows programs on the Mac (x86_64 under Rosetta). Use a prefix of your own:

```sh
export WINEPREFIX=$HOME/wine-bh WINEDEBUG=-all WINEDLLOVERRIDES="mscoree,mshtml="
wine64 wineboot --init
wine64 build-windows/partner_ai_brain_test.exe
wine64 build-windows/biohazard-file1.exe --disc 'Z:\path\to\file1.iso' --patch 'Z:\path\to\english-file1.patch' \
       --headless --mute --run-seconds 120 --snapshots 'Z:\tmp\shots' --snapshot-every 10 \
       --memcards 'Z:\tmp\card' --settings 'Z:\tmp\card' --audio-dump 'Z:\tmp\audio.wav'
WINEPREFIX=$HOME/wine-bh wineserver -k   # stops what's left in that prefix
```

(`Z:` is the Mac's `/`.) `--key S:KEY:HOLD,...` presses keys at game time S (the vertical blanks counted: the same on any
machine), which takes a headless run through the menus.

## From a Windows machine (MSYS2)

Not tried here (there is no Windows machine). The same steps should work in an MSYS2 **MINGW64** shell, configuring without a
toolchain file; the 32-bit Outbreak-PC project (GalaxyNostalgia, public domain) builds its own port this way in MINGW32 and
on GitHub's Windows runners (`msys2/setup-msys2`), which is where this recipe's shape comes from:

```sh
pacman -S git mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake mingw-w64-x86_64-ninja mingw-w64-x86_64-sdl3 \
          mingw-w64-x86_64-python mingw-w64-x86_64-python-pillow mingw-w64-x86_64-python-numpy
cmake -S . -B build-windows -G Ninja -DFILE1_DISC=C:/path/to/file1.iso -DFILE2_DISC=C:/path/to/file2.iso
cmake --build build-windows
```

Treat it as a starting point: the package names are MSYS2's usual ones but weren't checked, and `tools/make_windows.py`
reads `objdump` and the licence files from the Mac's paths (MinGW's `COPYING`, SDL's licence), which need adjusting there.

## What was checked, and what wasn't

Checked on 2026-12-01, on an Apple-silicon Mac (macOS 26), Wine 8.17 (x86_64 under Rosetta, winemac's OpenGL):

- Both games cross-build and link (the whole Windows build, both discs, 2.5-3 minutes with gcc on 10 cores). The programs
  load only Windows's own DLLs (KERNEL32, WS2_32, IPHLPAPI, AVRT, the Universal C Runtime's `api-ms-win-crt-*`) and SDL3.dll.
  Homebrew's MinGW-w64 targets the Universal C Runtime: Windows 10 and later have it; Windows 7 and 8 need Microsoft's UCRT
  update.
- The five disc-free tests (`partner_ai_brain_test`, `modern_camera_rig_test`, `sixty_fps_blend_test`, `collision_ray_test`,
  `re4_ganado_test`) pass under Wine.
- File 1 under Wine, headless, with the English patch: the logos, the title menu, single play, the scenario and character
  selects, the opening credits skipped, then Kevin in play in J's Bar with the English subtitles; 30 frames and 60 vertical
  blanks a second. The GS drew through the OpenGL device. Sound: the runtime's `--audio-dump` has the logos' and the bar's
  sound (loudness 2,000-5,000 RMS, 76% of the samples not silent).
- File 2 under Wine, headless, without the English patch: the title menu, Wild Things chosen, the characters, the opening
  movie and the zoo's gate with the player and partners; sound in the dump throughout. **But** the only File 2 image on the
  build Mac isn't the v1.03 disc the config is made for (its executable's SHA-1 differs); the build used the v1.03 executable
  kept from an earlier build, and the English patch can't be made from that disc. File 2 needs checking again with the
  v1.03 disc.
- `tools/make_windows.py both` makes both folders and zips (13 MB each without a Python). `tools/windows_play.py` was run on
  the Mac against the packaged builder files and the Mac build: it made the English patch through the game's `--disc-check`,
  byte for byte the same as `tools/bh_build_patch.py`'s, and started the game with it.
- The arm64 Mac build from the same branch is unchanged (the Windows parts are behind `MINGW`/`WIN32`/non-Apple) and boots
  File 2 to its title.

Not checked:

- **Nothing has run on a real Windows PC.** Wine is close but not Windows: the OpenGL driver, the audio device, the file
  dialogs, paths with non-ASCII characters, Windows Defender's reaction to an unsigned program, and the speed on real
  hardware are all unknown.
- Sound through the audio device: headless runs write the mixed sound to the dump and don't open SDL's audio device. A
  windowed run (which would) wasn't done.
- A window (not headless), the mouse and keyboard, gamepads, fullscreen, the PC settings (the game's OPTIONS).
- `Play.cmd` and the folder's own Python on Windows: the embeddable Python and its wheels weren't downloaded, so the folder
  with `--python` hasn't been made, and `Play.cmd` hasn't been run.
- Online play (the runtime's sockets on Windows) and the `--control` test pipe.
- Building on Windows itself (MSYS2).
