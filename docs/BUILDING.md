# Building and testing

Both games are built from the C of [the decompilation](https://github.com/HAB3X/Biohazard-1-2-Decomp). No game data is kept here: you supply your own disc.

## Build and test

Needs clang and LLVM 23 from Homebrew, the decompilation, the disc's files, and the old port (the test runs the original's code
through its translator), SDL3 for the window and the sound, and `qsb`, the shader tool in Homebrew's Qt. `tools/gamecode.py` says where it looks for them and how to change that. The decompilation is used as it
stood at the commit in `port/decomp_commit.txt`.

```
python3 -I tools/port.py build          # this Mac; or name systems, or all
python3 -I tools/port.py run            # Alt and Enter, or F11: full screen. --no-sound: play nothing
python3 -I tools/port.py launcher       # builds what is missing and opens the launcher
python3 -I tools/port.py play tests/scripts/options.txt      # a script plays; no window
python3 -I tools/launcher.py app         # both games and the launcher as an app for this Mac alone: LAUNCHER.md
python3 -I tools/port.py test           # every test on both of the Mac's processors, with a count; all adds Linux and Windows
```

All of this is for File 1. With `--game 2` anywhere in a command it is for File 2: `python3 -I tools/port.py --game 2 run`.

[docs/CONTROLS.md](CONTROLS.md) has the keys. They can be changed in `saves/file1/controls.txt`. [docs/TESTING_INPUT.md](TESTING_INPUT.md) says how a list of
keys and clicks plays the program without a window.
Saves go to `saves/file1/saves`, from the launcher and from `run`; `OUTBREAK_CARD` names another folder for `run`. [tests/scripts/README.md](../tests/scripts/README.md) explains the scripts.

## The downloads

```
python3 -I tools/launcher_kits.py       # once: Qt and SDL for each system
python3 -I tools/launcher.py downloads  # all four files and SHA256SUMS.txt, each checked, in build/downloads; or name systems
```

Homebrew's Qt runs only on this Mac's processor and newest system, so each download has a Qt and an SDL of its own, built from source with the parts the
launcher uses. What the kits need:

- Qt 6.12.1's `qtbase`, `qtshadertools` and `qtdeclarative` as `NAME-everywhere-src-6.12.1.tar.xz`, from
  [download.qt.io](https://download.qt.io/official_releases/qt/6.12/6.12.1/submodules/), in `~/Developer/openoutbreak-kits/sources`. The tool checks their sums and downloads nothing
  to the Mac by itself. SDL 3.4.16's source goes to `~/Developer/sdl3-src`.
- For the Mac: Xcode. The app is for Apple and Intel chips, from macOS 13.
- For Windows: Homebrew's `mingw-w64` and Qt 6.12.1, whose tools run during the build.
- For Linux: the Lima machine `bh-linux` with `clang`, `lld`, `llvm`, `cmake`, `ninja-build`, `patchelf` and `libwayland-bin`. Its kit is built against the headers and libraries of
  Ubuntu 22.04, which the tool fetches into `~/openoutbreak-kits` in the machine. So the downloads start on every Linux with glibc 2.35 or later.

The downloads for Linux and Windows hold `files.txt`, a list of all their files, for updates ([LAUNCHER.md](LAUNCHER.md)). The version is in `launcher/CMakeLists.txt`, with its stage (`beta`).

`KITS_JOBS=8` builds with more jobs than the usual 3. A finished part leaves a file `NAME.done` in the kit's folder; delete it to build that part again.
`tools/launcher_kits.py` has all options Qt is built with: anyone can build the same Qt and put it into a download in place of ours.

`OUTBREAK_PROGRAMS=FOLDER` takes the games from another worktree's `build/port`. `LAUNCHER_MODS` in `launcher/CMakeLists.txt` is the switch for texture packs. Off, the launcher neither
shows nor takes any.

The check unpacks the finished file and stops at a library that is neither inside nor part of the system, code for another processor, a newer glibc or macOS, a path of this
computer, a piece of the discs, or a missing licence.

The Linux systems, and the Windows program in Wine, run in the Lima machine `bh-linux` ([SYSTEMS.md](SYSTEMS.md)). Everything made goes to
`build/`, which git ignores.

The wider comparison of 23 game files with the original, from the trial, takes about 5 minutes a system:

```
python3 -I tools/trial.py test mac-arm64
python3 -I tools/trial.py tables        # the C's tables against the disc's bytes
python3 -I tools/trial.py speed
```

| Folder | What it holds |
|---|---|
| `tools/lower/` | the tool that turns 4-byte-pointer code into 64-bit code |
| `runtime/` | the game's memory and its table of functions |
| `drawing/` | the renderer, with its Metal and Vulkan versions and the shaders |
| `sound/` | the sound decoders, the voices, the echo and the mixer |
| `input/` | keys, mouse and controllers: what each does, the player's own settings, the pointer in menus, aiming, typing |
| `pages/` | our own pages: PAUSE, OPTIONS, CONTROLS and the online ones, made of the game's pictures and letters |
| `platform/` | the PC side: window, files, screen refresh, memory copier, and the answers to library calls |
| `port/` | what is added to the game's own C or used in its place: vector maths, the engine's lowest drawing calls, and lists of what is replaced and left out |
| `launcher/` | the launcher: finds and checks the disc, starts the game, looks after the saves (LAUNCHER.md) |
| `english/` | the English text, and the list of pictures with words |
| `tests/` | the comparisons with the original, the tests of the PC side, and the known differences with their reasons |
