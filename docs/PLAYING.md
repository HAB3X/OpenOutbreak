# Playing

## You need

- One of these computers:
  - a Mac on macOS 26 or later, Apple silicon or Intel;
  - a Windows 10 or 11 PC, 64-bit (x64);
  - a Linux PC, x86_64 or 64-bit ARM, with glibc 2.43 or later (Ubuntu 26.04 or newer), Qt 6, and Python 3 with Pillow
    and NumPy (`sudo apt install libqt6widgets6 qt6-qpa-plugins python3 python3-pil python3-numpy`).
- A disc image (`.iso`, or `.cue` + `.bin`) of your own Japanese copy:
  - File 1: SLPM-65428
  - File 2: SLPM-65692, v1.03

Other versions (USA, Europe) aren't supported. obsrv.org only accepts the Japanese discs.

## First run

1. Download the file for your computer from the [latest release](https://github.com/HAB3X/Biohazard-Outbreak-PC/releases/latest)
   and unpack it anywhere.
2. Open the launcher: "OpenOutbreak" on a Mac, "OpenOutbreak.exe" on Windows (release 0.2.0: "Biohazard Outbreak Launcher" and "Biohazard Outbreak.exe"), `biohazard-launcher`
   on Linux. The first time, macOS blocks it (System Settings › Privacy & Security › Open Anyway), and Windows may show
   "Windows protected your PC" (More info › Run anyway).
3. The install wizard asks for your disc image and the language. In English it makes the English patch from your disc
   (about a minute). Add the other game the same way from the launcher's Play page.
4. Choose File 1 or File 2 and press Play.

If macOS asks whether the app may access a folder, click Allow: that's where your disc image is.

## The launcher

- **Play**: choose the game, add a game, and start it.
- **Graphics, Sound, Controls**: the same settings as the in-game F10 menu.
- **Mods**: Original game (everything as on the PS2), HD texture packs and character mods.
- **Online**: the DNS server used for obsrv.org.
- **Advanced**: the game's settings folder and options for testing.

## Controls

| Key | In play | In menus |
|---|---|---|
| W A S D | move | move |
| Right mouse (hold) | ready weapon, aim | confirm |
| Left mouse | attack, fire | click |
| E, Return | action, pick up | confirm |
| Left Shift (hold) | run | back |
| R | reload | |
| Space | ad-lib | |
| M | map | |
| 1–4 (F to call a partner) | appeals | |
| Tab | status screen | |
| Escape | pause menu | back |
| F10 | settings | |
| F8 | camera settings while playing | |
| C / V / middle mouse | recenter / alt view / swap shoulder (Modern camera) | |

Everything can be rebound in F10 › Controls. Controllers work as a PS2 pad.

## Online

Make an account on [obsrv.org](https://obsrv.org) first. In the game: NETWORK PLAY, let it make a NET file, then log in with
your forum ID and password. Details: [network.md](network.md).

## Where your files are

Each game has its own settings folder, `SLPM_654.28` (File 1) or `SLPM_656.92` (File 2), in:

- macOS: `~/Library/Application Support/PS2 Native Runtime/` (in Finder: Go › Go to Folder);
- Windows: `%APPDATA%\PS2 Native Runtime\`;
- Linux: `~/.local/share/PS2 Native Runtime/` (or `$XDG_DATA_HOME`).

The launcher's Advanced page shows the folder it uses.

| What | File |
|---|---|
| Saves | `memcards/port0.ps2` (backups in `memcards/backups`) |
| Settings | `options.txt`, `graphics.txt`, `bindings.txt` |
| Logs | `logs/latest.log`, `logs/previous.log` |

## If something goes wrong

Send `logs/latest.log` with your [bug report](https://github.com/HAB3X/Biohazard-Outbreak-PC/issues/new/choose). After a
crash and a restart, the crash is in `logs/previous.log`. Known bugs: [KNOWN BUGS.md](../KNOWN%20BUGS.md).

## Licences

Biohazard Outbreak belongs to Capcom. The downloads include SDL 3, Qt, the fonts Luckiest Guy, Fredoka, Arimo, Archivo
Narrow, Barlow, Nunito Sans and Inter, and stb_truetype; the Mac and Windows downloads also include Python, Pillow and
NumPy, and the Windows one the MinGW-w64 runtime. Their licences are in `licenses/` (on a Mac:
`Contents/Resources/licenses` inside the app).
