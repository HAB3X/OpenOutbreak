# OpenOutbreak

OpenOutbreak plays Biohazard Outbreak File 1 and File 2 (the Japanese PS2 releases of Resident Evil Outbreak) as native
programs on macOS, Windows and Linux. Not emulated. Both games are in English and play online on [obsrv.org](https://obsrv.org).

Not affiliated with Capcom or Sony. You need your own discs; no game data is included.

## Download

From the [latest release](https://github.com/HAB3X/OpenOutbreak/releases/latest):

| System | Download | Needs | Tested how |
|---|---|---|---|
| macOS, Apple silicon and Intel | [Biohazard-Outbreak-0.2.0-macOS.zip](https://github.com/HAB3X/OpenOutbreak/releases/latest/download/Biohazard-Outbreak-0.2.0-macOS.zip) | macOS 26 or later | On a real Apple-silicon Mac (M4), English patch included. Intel only under Rosetta 2 on that Mac, not on a real Intel Mac |
| Windows 10 and 11, x64 | [Biohazard-Outbreak-0.2.0-Windows-x64.zip](https://github.com/HAB3X/OpenOutbreak/releases/latest/download/Biohazard-Outbreak-0.2.0-Windows-x64.zip) | 64-bit Windows 10 or 11 | Only under Wine on a Mac, not on a Windows PC. The English patch step is untested on Windows |
| Linux, x86_64 | [Biohazard-Outbreak-0.2.0-Linux-x86_64.tar.gz](https://github.com/HAB3X/OpenOutbreak/releases/latest/download/Biohazard-Outbreak-0.2.0-Linux-x86_64.tar.gz) | glibc 2.43 or later (Ubuntu 26.04), Qt 6, Python 3 with Pillow and NumPy | In a virtual machine (Ubuntu 26.04) with software rendering, under Rosetta 2 |
| Linux, arm64 | [Biohazard-Outbreak-0.2.0-Linux-arm64.tar.gz](https://github.com/HAB3X/OpenOutbreak/releases/latest/download/Biohazard-Outbreak-0.2.0-Linux-arm64.tar.gz) | the same as x86_64 | In a virtual machine (Ubuntu 26.04) with software rendering |

You also need a disc image of the Japanese File 1 (SLPM-65428) and/or File 2 (SLPM-65692 v1.03).

1. Unpack the download and open the launcher ("OpenOutbreak" on a Mac, "OpenOutbreak.exe" on Windows,
   `biohazard-launcher` on Linux; release 0.2.0 calls them "Biohazard Outbreak Launcher" and "Biohazard Outbreak.exe"). The first time, macOS asks you to allow it in System Settings › Privacy &
   Security › Open Anyway; Windows may say "Windows protected your PC" (More info › Run anyway).
2. The install wizard asks for your disc image and makes the English patch from it (about a minute).
3. Press Play.

On Linux, first install the launcher's and the patch builder's packages:
`sudo apt install libqt6widgets6 qt6-qpa-plugins python3 python3-pil python3-numpy`.

More help: [docs/PLAYING.md](docs/PLAYING.md). Bugs: [KNOWN BUGS.md](KNOWN%20BUGS.md) ·
[report one](https://github.com/HAB3X/OpenOutbreak/issues/new/choose).

## Features

- Both games in one launcher, in English
- Widescreen, 4x resolution; Metal on Apple silicon, OpenGL elsewhere
- 60 fps animation (File 1, experimental)
- Keyboard and mouse like RE4/RE5 on PC, fully rebindable; PlayStation or Xbox controllers
- Snippy's ModernCam (over the shoulder), first person and cheats
- HD texture packs and character mods
- Brightness, gamma, colour-blind filters, reduce flashing
- Skip intro movies, save backups, save profiles
- Optional smarter partner AI
- Online: login, lobby and rooms

## In the game

Pictures taken from the games running. The settings screens are the games' own screens, made with their own boxes and font.

| | |
|---|---|
| ![Options in File 2](docs/images/game/options-file2.png) | ![Pause settings in File 1](docs/images/game/pause-file1.png) |
| The main menu's Options (File 2) | The pause settings (File 1) |
| ![Game settings, File 2](docs/images/game/options-game-settings-file2.png) | ![Saves, File 2](docs/images/game/options-saves-file2.png) |
| Game settings: partner AI, cheats menu, the run timer | Saves: profile, backups, put back, bring in a PCSX2 card |
| ![Help, File 2](docs/images/game/options-help-file2.png) | |
| Help: what's new, statistics, hints, problem report | |
| ![Picture fit](docs/images/game/picture-fit-wide.png) | ![In-between frames](docs/images/game/in-between-frames.png) |
| Picture fit in a wide window: Fit, Fill, Stretch | The 60 frames a second mode's in-between frames |

![SMAA](docs/images/game/smaa-compare.png)

SMAA anti-aliasing, off and on.

## New settings screens

Pictures of the games' newest settings tabs are still to come from the games; these are drawn by the preview tool. The settings are screens of the games themselves (in the pause menu and the main menu's Options), made with the game's own boxes and font and
used with the keyboard, the mouse or a controller. These pictures are drawn by `tools/ui_preview.py` with a stand-in font (the games use their
own), so they show the layout, not the exact look.

| | |
|---|---|
| ![Game settings](docs/images/options-game-settings.png) | ![Saves](docs/images/options-saves.png) |
| Game settings: partner AI, tools, cheats menu | Saves: profiles, backups, bring in a PCSX2 card |
| ![Help](docs/images/options-help.png) | ![Custom difficulty](docs/images/custom-difficulty.png) |
| Help: what's new, statistics, hints, problem report | Custom difficulty: the numbers behind the difficulty box's Custom |
| ![Controls](docs/images/options-controls.png) | ![Display](docs/images/options-display.png) |
| Controls: every key a row you can change | Display: window, picture fit, resolution |

## Building

```sh
brew install cmake ninja sdl3
python3 -m pip install pillow numpy
cmake -S . -B build -G Ninja -DFILE1_DISC=/path/to/file1.iso -DFILE2_DISC=/path/to/file2.iso
cmake --build build
./run.sh file2 --english
```

For Intel Macs (x86_64) and universal apps: [docs/building-intel-mac.md](docs/building-intel-mac.md).
Windows (cross-built from a Mac with MinGW-w64; tried under Wine, not yet on a Windows PC): [docs/building-windows.md](docs/building-windows.md).
Linux (x86_64 and arm64): [docs/building-linux.md](docs/building-linux.md).
The launcher and install wizard for macOS, Windows and Linux (Qt 6, `launcher-qt/`): [docs/launcher.md](docs/launcher.md).

## Credits

- Snippy: Outbreak ModernCam
- RaccoonRecomp: REO-ModernCam, First Person, cheats, launcher and control ideas
- Cheat codes: Codejunkies, Code Master, Lajos Szalay, Jay007, VirusPunk, Jarnold83, MadCatz, bungholio, 47iscool
- [reo](https://github.com/sp00nznet/reo) by sp00nznet and [REOF2](https://github.com/caprado/REOF2) by caprado (references)
- [obsrv.org](https://obsrv.org) for keeping Outbreak online

Full list: [docs/CREDITS.md](docs/CREDITS.md).

## License

[MIT](LICENSE). Biohazard and Resident Evil are trademarks of Capcom. PlayStation is a trademark of Sony Interactive
Entertainment.
