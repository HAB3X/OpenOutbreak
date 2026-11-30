# Building and running on Linux

Both games build and run natively on Linux, on x86_64 and arm64 (64-bit ARM). This page says what to install, the exact
commands, how they were tested, and what has not been tested yet. How the runtime handles Linux is in
`ps2-native-runtime/docs/linux.md`.

You need your own disc images of the Japanese releases: File 1 (SLPM-65428) and/or File 2 (SLPM-65692 v1.03).

## What to install

You need clang, CMake 3.20 or later, Ninja, Python 3, SDL 3.4 or later, and Pillow and NumPy for the English patch.

**Ubuntu 26.04 and Debian** (the packages used for the tests below):

```sh
sudo apt install clang lld cmake ninja-build python3 python3-pil python3-numpy pkg-config \
  libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxss-dev libxfixes-dev libxtst-dev \
  libxkbcommon-dev libwayland-dev wayland-protocols libdecor-0-dev libegl-dev libgl-dev libgles-dev \
  libdrm-dev libgbm-dev libasound2-dev libpulse-dev libpipewire-0.3-dev libudev-dev libdbus-1-dev
```

The `lib*-dev` packages are what SDL 3 needs to build with X11, Wayland, PulseAudio, PipeWire and ALSA. If your
distribution has an SDL 3.4 package (`libsdl3-dev`), you can install that and skip building SDL.

Other distributions need the same pieces under their own names. Only Ubuntu 26.04 has been tried.

## SDL 3

Build SDL 3.4.16 from its source (the release the Mac and Windows builds use) and install it in a folder of its own:

```sh
cmake -S SDL3-3.4.16 -B build-sdl -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang \
  -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF -DSDL_STATIC=OFF -DCMAKE_INSTALL_PREFIX=$HOME/sdl3
cmake --build build-sdl --target install
```

Check that its summary lists `wayland` and `x11` under video drivers and `pipewire` or `pulseaudio` under audio drivers.

## The games

```sh
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_PREFIX_PATH=$HOME/sdl3 \
  -DFILE1_DISC=/path/to/file1.iso -DFILE2_DISC=/path/to/file2.iso
cmake --build build
./run.sh file1
```

The build recompiles each game's code from your disc (a few minutes with 8 cores). The programs find SDL through the build's
own library path, so `build/biohazard-file1` and `build/biohazard-file2` run from where they are.

Settings, memory cards and logs go in `~/.local/share/<the game's folder>/` (or `$XDG_DATA_HOME` when it is set).

### English

`./run.sh file1 --english` builds the English patch from your disc, then plays with it. **On Linux this does not work yet**:
the patch builder (`tools/bh_pictures.py`) draws the translated pictures with macOS's own fonts (DIN, Arial, Avenir, Helvetica
Neue, Arial Unicode from `/System/Library/Fonts`). Until it has fonts it can carry, build the patch on a Mac and copy it over:

```sh
# on a Mac, in this repository
PS2_RUNTIME_DIR=$PWD/ps2-native-runtime FILE1_DISC=/path/to/file1.iso python3 tools/bh_build_patch.py file1 english-file1.patch
# on Linux
build/biohazard-file1 --disc /path/to/file1.iso --patch english-file1.patch
```

The patch is the same file on every system.

### x86_64 from an arm64 machine

`tools/linux-x86_64-clang.cmake` aims clang and lld at x86_64 on an arm64 Debian or Ubuntu with multiarch. Add the amd64
architecture, install the `:amd64` versions of the `lib*-dev` packages above plus `libc6-dev:amd64` and
`libstdc++-16-dev:amd64`, then pass `-DCMAKE_TOOLCHAIN_FILE=tools/linux-x86_64-clang.cmake` to both SDL's and the games'
configure. Two snags seen on Ubuntu 26.04:

- `libsndfile1` had a newer security build for arm64 than for amd64, and multiarch needs the same version of both: install
  `libsndfile1:arm64=1.2.2-4 libsndfile1:amd64=1.2.2-4`.
- `libxtst-dev:amd64` clashes with arm64's copy of one manual page. Leave it out and build SDL with `-DSDL_X11_XTEST=OFF`.

## Packaging (decided, not built yet)

A Linux release would be one folder per game and architecture, shipped as a `.tar.gz`:

```
Biohazard-Outbreak-File1-Linux-x86_64/
  biohazard-file1        the game, debug information stripped, RPATH $ORIGIN/lib
  lib/libSDL3.so.0       SDL 3 (it loads X11, Wayland, PipeWire, PulseAudio and ALSA itself when they are there)
  play.sh                finds the disc (asking the first time), builds the English patch when it is due, starts the game
  english-patch/         the patch builder's files (the same set as the Mac app's: tools/make_app.py builder_files)
  licenses/              SDL (zlib), the fonts (Apache 2.0, SIL OFL 1.1), stb (public domain or MIT), this project (MIT)
  README.txt
```

- The game links only to glibc, libstdc++, libgcc and SDL. It should be built on the oldest distribution it is meant for
  (glibc is compatible forwards only).
- The patch builder uses the system's Python 3 with Pillow and NumPy (`python3-pil python3-numpy` on Debian and Ubuntu).
  `play.sh` would do what `tools/windows_play.py` does on Windows (branch port-windows-game), which could serve both once
  the two branches are merged.
- It is blocked by the fonts above: the player's machine can't build the patch until the builder carries free fonts.
- Follow-ups: an AppImage (one file, runs on most distributions) or a Flatpak (sandboxed, needs the disc folder granted).

## How it was tested

Everything ran in a Lima virtual machine (Ubuntu 26.04 arm64, 8 virtual CPUs, 8 GiB) on an Apple M4 Mac, headless. x86_64
programs ran in the same machine under Rosetta 2. There is no GPU in the machine: OpenGL was Mesa's llvmpipe, which draws
on the CPU, reached through SDL's `offscreen` video driver (EGL without a display).

```sh
limactl create --name=bh-linux --vm-type=vz --rosetta --cpus=8 --memory=8 --disk=40 --mount-type=virtiofs \
  --mount-only "$PWD:w" --mount-only "$HOME/Downloads" template://ubuntu-lts
limactl start bh-linux
limactl shell bh-linux
# inside: install the packages above, build SDL and the games, then
SDL_VIDEO_DRIVER=offscreen build/biohazard-file1 --disc /path/to/file1.iso --headless --scale 1 --run-seconds 150 \
  --snapshots shots --snapshot-at 40,60,122 --audio-dump audio.wav --fps --patch english-file1.patch \
  --key 20:Escape:0.3,27:Escape:0.3,34:Escape:0.3,41:Escape:0.3,52:E:0.3,56:E:0.3,61:E:0.3,65:E:0.3,69:E:0.3,73:E:0.3,90:Escape:0.3,100:Escape:0.3,118:W:3
```

(`--snapshots`' folder must exist.) Results, 1x resolution:

| game | arm64 | x86_64 (Rosetta) |
|---|---|---|
| File 1 | title, scenario, character select, the bar in play; 28.0 frames a second of 30; sound | the same; 28.9 frames a second; sound |
| File 2 | title, scenario and partner select, Training Ground in play, walking; 26.2 frames a second (29.4 over a 240 s run); sound | the same; 26.3 frames a second; sound |

Sound was proven from `--audio-dump`: loud from the title on (RMS in the thousands, peaks at full scale). The frame rates
are the mean of `--fps`'s per-second counts with llvmpipe drawing on the CPU; most seconds were 30, a few loading and menu
seconds lower. The first run of an x86_64 program under Rosetta starts slowly while Rosetta translates it (about 5 s late
for File 1), which throws timed `--key` scripts off; later runs start on time.

## Not tested

- **Real Linux hardware and GPUs.** Only llvmpipe has drawn the games. AMD, Intel and NVIDIA drivers, and higher
  resolutions than 1x, are untested.
- **Windows on the desktop**: no X11 or Wayland session has shown a window; only the headless path ran.
- **Sound through a device**: only the dump. PipeWire, PulseAudio and ALSA output are untested.
- **Controllers** (SDL's evdev and hidapi), and the keyboard and mouse through a real window.
- **Online play** (AVE-TCP on Linux sockets): `ps2_avetcp_test` passes; the games have not been online from Linux.
- **gcc**: only clang has built it (see `ps2-native-runtime/docs/linux.md` for why gcc may need `-U_FORTIFY_SOURCE`).
- **Frame-deadline scheduling**: Linux gives none to an ordinary program, so a busy machine may drop frames where a Mac
  would not.
