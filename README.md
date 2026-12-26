# OpenOutbreak

<a href="https://recomplauncher.com/game/openoutbreak"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

OpenOutbreak lets you play Biohazard Outbreak File 1 and File 2 on macOS, Windows and Linux. These are the Japanese PS2
versions of Resident Evil Outbreak. The games run as native programs instead of in an emulator. Both are in English, and
you can play them online through [obsrv.org](https://obsrv.org).

This project is not affiliated with Capcom or Sony. You need your own discs. No game data is included.

## Download

Get the files from the [latest release](https://github.com/HAB3X/OpenOutbreak/releases/latest).

| System | File | Needs | Tested on |
|---|---|---|---|
| macOS, Apple silicon and Intel | [OpenOutbreak-0.01-beta-macOS.zip](https://github.com/HAB3X/OpenOutbreak/releases/latest/download/OpenOutbreak-0.01-beta-macOS.zip) | macOS 26 or later | An Apple-silicon Mac (M4), with the English patch. Intel only through Rosetta 2 on that Mac |
| Windows 10 and 11, x64 | [OpenOutbreak-0.01-beta-Windows-x64.zip](https://github.com/HAB3X/OpenOutbreak/releases/latest/download/OpenOutbreak-0.01-beta-Windows-x64.zip) | 64-bit Windows 10 or 11 | Wine on a Mac only. The English patch step has not been tried on Windows |
| Linux, x86_64 | [OpenOutbreak-0.01-beta-Linux-x86_64.tar.gz](https://github.com/HAB3X/OpenOutbreak/releases/latest/download/OpenOutbreak-0.01-beta-Linux-x86_64.tar.gz) | glibc 2.43 or later (Ubuntu 26.04), Qt 6, Python 3 with Pillow and NumPy | A virtual machine running Ubuntu 26.04, drawn in software, under Rosetta 2 |
| Linux, arm64 | [OpenOutbreak-0.01-beta-Linux-arm64.tar.gz](https://github.com/HAB3X/OpenOutbreak/releases/latest/download/OpenOutbreak-0.01-beta-Linux-arm64.tar.gz) | The same as x86_64 | A virtual machine running Ubuntu 26.04, drawn in software |

This is the 0.01 beta edition. Only the Apple-silicon Mac build has been played. The Windows, Linux and Intel Mac downloads
were built and checked by tools, but nobody has played them on those systems yet. Many features have been seen only in
pictures and tests. The release notes list them.

A full decomp build is coming. Today OpenOutbreak runs the games from the PS2 program code, translated for your computer. The
next big step is to run them from the readable C code the decompilation project rebuilt, which will make fixes, new
features and mods much easier to add.

## Install

You need a disc image of Japanese File 1 (SLPM-65428), File 2 (SLPM-65692 v1.03), or both.

1. Unpack the download and open the launcher. It is called OpenOutbreak on a Mac, OpenOutbreak.exe on Windows and
   `biohazard-launcher` on Linux. (Release 0.2.0 calls them Biohazard Outbreak Launcher and Biohazard Outbreak.exe.)
   - On a Mac, the first time, macOS blocks it. Open System Settings > Privacy & Security and choose Open Anyway.
   - On Windows, if you see "Windows protected your PC", choose More info, then Run anyway.
2. The install wizard opens. Pick your disc image. The wizard builds the English patch from it, which takes about a
   minute.
3. Press Play.

On Linux, install the packages the launcher and the patch builder need before step 1:
`sudo apt install libqt6widgets6 qt6-qpa-plugins python3 python3-pil python3-numpy`.

More help is in [docs/PLAYING.md](docs/PLAYING.md). Known bugs are in [KNOWN BUGS.md](KNOWN%20BUGS.md). To report a new
one, [open an issue](https://github.com/HAB3X/OpenOutbreak/issues/new/choose).

## Features

- Both games in one launcher, in English
- Widescreen and 4x resolution, drawn with Metal on Apple silicon and OpenGL everywhere else
- 60 fps animation (File 1, experimental)
- Keyboard and mouse controls like RE4 and RE5 on PC. Every control can be rebound, on the keyboard and on PlayStation,
  Xbox, Switch or other controllers
- Snippy's ModernCam (over the shoulder), first person and cheats
- HD texture packs and character mods
- Brightness, gamma, colour-blind filters, reduce flashing, a bigger interface and high-contrast text
- Skip intro movies, hold to skip scenes, quicker room changes, save backups and save profiles
- Optional smarter partner AI
- Online login, lobby and rooms

The full list, with what is done and what is planned, is in [docs/FEATURES.md](docs/FEATURES.md).

## Screenshots

These come from the games running. The settings screens are the games' own, drawn with their boxes and font. In the
options, Up and Down change tab and Right opens one.

| | |
|---|---|
| ![Controls](docs/images/game/options-controls-file2.png) | ![Gameplay](docs/images/game/options-gameplay-file2.png) |
| Controls: each key and button is a row you can change | Gameplay: partner AI, item slots, run timer, cheats menu |
| ![Comfort](docs/images/game/options-comfort-file2.png) | ![Saves](docs/images/game/options-saves-file2.png) |
| Comfort: aids that stay off until you switch them on | Saves: profile, backups, restore, import a PCSX2 card |
| ![Help](docs/images/game/options-help-file2.png) | ![Display](docs/images/game/options-display-file2.png) |
| Help: what's new, statistics, hints, problem report | Display: window, picture fit, resolution, anti-aliasing |
| ![Camera](docs/images/game/options-camera-file2.png) | ![Audio](docs/images/game/options-audio-file2.png) |
| Camera: the rebuilt third-person camera | Audio: volumes and output device |
| ![Gameplay, File 1](docs/images/game/options-gameplay-file1.png) | ![Pause settings in File 1](docs/images/game/pause-file1.png) |
| The same Gameplay tab in File 1 | The pause settings in File 1 |
| ![Picture fit](docs/images/game/picture-fit-wide.png) | ![In-between frames](docs/images/game/in-between-frames.png) |
| Picture fit in a wide window: Fit, Fill or Stretch | In-between frames in the 60 fps mode |

The online pages follow the look of the original lobby. These were taken in File 2 against a local test server, not a real
one.

| | |
|---|---|
| ![Online browser](docs/images/game/online-browser-file2.png) | ![Host a game](docs/images/game/online-host-file2.png) |
| Browser: servers, rooms, join, host | Host a game: scenario, difficulty, rules |
| ![Waiting room](docs/images/game/online-room-file2.png) | |
| Waiting room: ready, vote, chat | |

Choosing an OpenOutbreak server in the browser hands over to the game's own online screens, driven by the server's own lobby (File 2, headless run on this machine against `lobby_server_main`; the PS2 servers still go to the game's own login). The console's questions (the NET file, the memory card) are answered for the player.

| | |
|---|---|
| ![Room list](docs/images/game/online-original-room-list-file2.png) | ![Waiting room](docs/images/game/online-original-waiting-room-file2.png) |
| The game's own ROOM LIST with a room made on our lobby | Its own waiting room, with the rule set, partners, difficulty, players and the hidden address on the window |

![SMAA](docs/images/game/smaa-compare.png)

SMAA anti-aliasing, off and on.

## Build it yourself

```sh
brew install cmake ninja sdl3
python3 -m pip install pillow numpy
cmake -S . -B build -G Ninja -DFILE1_DISC=/path/to/file1.iso -DFILE2_DISC=/path/to/file2.iso
cmake --build build
./run.sh file2 --english
```

The steps for other systems:

- Intel Macs and universal apps: [docs/building-intel-mac.md](docs/building-intel-mac.md)
- Windows, cross-built from a Mac with MinGW-w64 and tried under Wine, not yet on a Windows PC: [docs/building-windows.md](docs/building-windows.md)
- Linux, x86_64 and arm64: [docs/building-linux.md](docs/building-linux.md)
- The launcher and install wizard (Qt 6, in `launcher-qt/`): [docs/launcher.md](docs/launcher.md)

## Credits

- Snippy: Outbreak ModernCam
- RaccoonRecomp: REO-ModernCam, First Person, cheats, launcher and control ideas
- Cheat codes: Codejunkies, Code Master, Lajos Szalay, Jay007, VirusPunk, Jarnold83, MadCatz, bungholio, 47iscool
- [reo](https://github.com/sp00nznet/reo) by sp00nznet and [REOF2](https://github.com/caprado/REOF2) by caprado, used as references
- [obsrv.org](https://obsrv.org), for keeping Outbreak online

The full list is in [docs/CREDITS.md](docs/CREDITS.md).

## Licence

[MIT](LICENSE). Biohazard and Resident Evil are trademarks of Capcom. PlayStation is a trademark of Sony Interactive
Entertainment.
