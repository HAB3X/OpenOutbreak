# Making a release

A release is four downloads, one per system. Each holds the launcher (`launcher-qt/`: an install wizard, then the
launcher window) with both games beside it:

| Download | System | Made by |
|---|---|---|
| `OpenOutbreak-VERSION-macOS.zip` | macOS 26 or later, Apple silicon and Intel (one universal app) | `tools/make_app.py qt-launcher --release` |
| `OpenOutbreak-VERSION-Windows-x64.zip` | Windows 10 and 11, x64 | `tools/make_windows.py launcher` |
| `OpenOutbreak-VERSION-Linux-x86_64.tar.gz` | Linux, x86_64 | `tools/make_linux.py --arch x86_64` |
| `OpenOutbreak-VERSION-Linux-arm64.tar.gz` | Linux, 64-bit ARM | `tools/make_linux.py --arch arm64` |

None of them holds any of the discs' data. Each builds the English patch from the player's own disc on the player's
computer, with a Python it carries (Mac, Windows) or the system's (Linux). Why: [adr/0001](adr/0001-english-patch-in-the-app.md).
The version is `VERSION` in `tools/make_app.py` (the CMake projects carry it too).

Everything below runs on one Apple-silicon Mac. The Windows build is cross-compiled with MinGW-w64. The Linux builds are
made in a Lima virtual machine (Ubuntu 26.04 arm64; x86_64 through Debian's multiarch packages and Rosetta).

## One command

`python3 tools/make_release.py` does everything on this page up to "Publishing" and stops there: it never tags, pushes or uploads. It
runs the quick tests, builds each system without the private ported source, runs `ctest` and the runtime's test programs, packs, checks
that no download holds disc data or anything from the private decompilation, and leaves a folder for the owner
(`~/Documents/OpenOutbreak-release-VERSION`) with the downloads, `SHA256SUMS.txt`, `RELEASE_NOTES.md` (a draft from the commits) and
`CHECKS.md` (every step: done, skipped or failed). A system whose tools are missing is skipped with the reason. Useful options:
`--dry-run` (print the plan), `--only mac,windows`, `--since REF` (where the notes start), `--no-game-starts` (leave out the two `ctest`
entries that start a game for a moment), `--fresh` (delete the build folders first). Make one after every big milestone.

## What the build Mac needs

- Both disc images, the Japanese File 1 (SLPM-65428) and File 2 v1.03 (SLPM-65692), named in `local.json`.
- The python.org Python 3.13 with Pillow and NumPy (`tools/app_python.py` copies it into the Mac app), and the Intel wheels
  of the same Pillow and NumPy in a folder (`--python-wheels`).
- SDL 3.4.16: Homebrew's (arm64) and an x86_64 build (`docs/building-intel-mac.md`).
- qtbase 6.12.1 built universal (arm64 and x86_64) from Qt's source (`docs/launcher.md`). Homebrew's Qt is arm64 only.
- For Windows: Homebrew's `mingw-w64`, SDL 3 and qtbase 6.12.1 built with it, and a folder with Python 3.13's Windows
  embeddable package and the Pillow and NumPy Windows wheels (`--python`; `docs/building-windows.md`, `docs/launcher.md`).
- For Linux: the VM with clang, an SDL 3 build per processor, `qt6-base-dev` (both `:arm64` and `:amd64`) and `patchelf`
  (`docs/building-linux.md`).

## Building

From the release commit, every build made fresh from the original discs (File 1's build reads File 2's disc too, for its
transplanted enemies):

```sh
cmake -S . -B build -G Ninja -DFILE1_DISC=... -DFILE2_DISC=... && cmake --build build                  # macOS arm64
cmake -S . -B build-x86_64 -G Ninja -DCMAKE_OSX_ARCHITECTURES=x86_64 \
      -DCMAKE_PREFIX_PATH=$HOME/Developer/sdl3-x86_64 -DFILE1_DISC=... -DFILE2_DISC=... && cmake --build build-x86_64
cmake -S launcher-qt -B build-launcher -G Ninja -DCMAKE_PREFIX_PATH=$HOME/Developer/qt6-macos-universal/6.12.1 \
      -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_BUILD_TYPE=Release && cmake --build build-launcher
cmake -S . -B build-windows -G Ninja -DCMAKE_TOOLCHAIN_FILE=mingw-w64-toolchain.cmake \
      -DCMAKE_PREFIX_PATH=$HOME/Developer/sdl3-mingw64 -DFILE1_DISC=... -DFILE2_DISC=... && cmake --build build-windows
$HOME/Developer/qt6-mingw64/6.12.1/bin/qt-cmake -S launcher-qt -B build-launcher-windows -G Ninja \
      -DCMAKE_BUILD_TYPE=Release && cmake --build build-launcher-windows
```

In the Linux VM, for each processor: the games as `docs/building-linux.md` says (x86_64 with
`-DCMAKE_TOOLCHAIN_FILE=tools/linux-x86_64-clang.cmake`), and the launcher from `launcher-qt/` the same way.

Run the tests in each build folder: `ctest`, then the runtime's own programs (`ninja ps2_platform_test ps2_avetcp_test`,
and run them). Under Wine, `ps2_platform_test` skips its thread-time check.

## Packaging

```sh
python3 tools/make_app.py qt-launcher --release --arch universal --launcher-build build-launcher \
        --python-wheels $HOME/Developer/outbreak-release-deps/macos-x86_64 --out build/mac-pkg
python3 tools/make_windows.py launcher --build build-windows --launcher-build build-launcher-windows \
        --python $HOME/Developer/outbreak-release-deps/windows --out build/win-pkg
# in the VM, for arm64 and x86_64:
PS2_RUNTIME_DIR=$PWD/ps2-native-runtime python3 tools/make_linux.py --arch ARCH --build BUILD \
        --launcher-build LAUNCHER_BUILD --sdl SDL_INSTALL --out OUT
```

Each tool stops when something is missing or wrong, and checks what it made:

- **Mac** (`make_app.py`): the launcher, both games, SDL 3, Qt's frameworks and two plug-ins, the Python and the builder
  go in one app, signed ad hoc. Every Mach-O in it may load only the system's libraries or the app's own. The app's Python
  must make the same English patch, byte for byte, as the repository's builder does from the same disc.
- **Windows** (`make_windows.py`): every program and DLL in the folder may load only Windows's own DLLs or the folder's.
- **Linux** (`make_linux.py`): every ELF file may load only the folder's `lib/`, the C and C++ runtimes, and (the launcher
  only) the system's Qt 6 and OpenGL. The README it writes names the oldest glibc the programs run on.

Each download carries the licences of what it bundles in `licenses/` (the Mac app: `Contents/Resources/licenses`):
SDL 3 (zlib), Qt (LGPL 3, with all of Qt's licences and how to put in your own Qt), the MinGW-w64 runtime (Windows),
Python, Pillow and NumPy (Mac and Windows), the fonts (Apache 2.0 and SIL OFL 1.1), stb_truetype, and this project (MIT).

## Checking them

Every check runs headless: no window opens. Game runs go one at a time.

- **The launcher on each system.** `launcher_test` (docs/launcher.md) sets a game up from nothing through the wizard,
  visits every launcher page, switches Original game on and off, and presses Play. Run it once per game
  (`BH_TEST_GAME=file1` or `file2`). Under Wine, set it up in Japanese (`BH_TEST_LANGUAGE=japanese`; see "Not yet checked").
- **The games.** Run each one headless from the title to a scenario in play, with `--fps` (the frame rate) and
  `--audio-dump` (the sound, measured afterwards). The key script and snapshot times are in `STATUS.md`'s 0.2.0 entry.
- **The Mac zip as a player gets it.** Unzip it into a new folder (`ditto -x -k`) and check the signature
  (`codesign --verify --deep --strict`). Put `launcher_test` in a copy of the app's `Contents/MacOS` and leave
  `BH_TEST_BUILDER` and `BH_TEST_PYTHON` unset: the wizard then builds the English patch with the app's own Python, as a
  player's first launch does, into a new settings folder. Then start the Intel half of a game with `arch -x86_64`.
- **Linux's English patch.** Build it in the VM with the system's Python, Pillow and NumPy. It differs slightly from the
  Mac's (other Pillow and FreeType versions draw the pictures); that is expected.

A Mac player's first launch from Finder needs System Settings > Privacy & Security > Open Anyway (the signature is ad
hoc), and a disc image in Documents, Desktop or Downloads gets macOS's folder access question. Windows shows SmartScreen's
"Windows protected your PC" (More info > Run anyway) for an unsigned program.

## Publishing

The tag is `vVERSION`. The four files go on the GitHub release with the release notes. `README.md`'s Download table links
to them through `releases/latest`, so their names must match the table's.

## Release notes (a starting point)

```
Biohazard Outbreak File 1 and File 2 for PC 0.2.0

The Japanese PS2 releases of Biohazard Outbreak (SLPM-65428) and Biohazard Outbreak File 2 (SLPM-65692, v1.03), recompiled
to native code for macOS, Windows and Linux: in English, with keyboard and mouse controls in the style of the PC
Resident Evil 4 and 5, and online on obsrv.org.

Download the file for your system, unpack it and open the launcher. Its wizard asks for your disc image and makes the
English patch from it (about a minute). The downloads contain the games' recompiled code but none of the discs' data.

Bundled: ... (each library and its licence). Known issues: docs/PLAYING.md.
```

## Not yet checked

- **Real Windows.** Everything for Windows ran under Wine 8.17 on the Mac. Under that Wine the bundled NumPy can't load
  (`ucrtbase.dll.crealf` is missing from Wine 8.17; Windows 10 and 11 have it), so the English step of the wizard is
  untested on Windows.
- **Real Intel Macs.** The Intel half ran under Rosetta 2 on Apple silicon, where Metal draws. An Intel Mac's own GPU gets
  the OpenGL renderer.
- **Real Linux PCs and GPUs.** The VM draws with Mesa's llvmpipe on the CPU, through SDL's offscreen driver.
