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

1. Download the file for your computer from the [latest release](https://github.com/HAB3X/OpenOutbreak/releases/latest)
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
- **Settings** are in the game: OPTIONS › Controller opens them, and so does Escape while you play. The settings changed most often come first on
  each tab, the technical ones sit under Advanced at the bottom, and the last row puts the tab back as it was.
- **Leaving a scenario:** Escape, then Quit, the last tab (press Up once). It asks first. The results are shown, then the main menu.
- **Online**: the DNS server used for obsrv.org.
- **Advanced**: the game's settings folder and options for testing.

## Controls

| Key | In play | In menus |
|---|---|---|
| W A S D | move | move |
| Right mouse (hold) | ready weapon, aim | nothing |
| Left mouse | attack, fire | click |
| E, Return | action, pick up | confirm |
| Left Shift (hold) | run | back |
| R | reload | |
| Space | ad-lib | |
| M | map | |
| 1–4 (F to call a partner) | appeals | |
| Tab | status screen | |
| Escape | pause menu | back |
| C / V / middle mouse or B | recenter / alt view / swap shoulder (Modern camera) | |

Everything can be rebound in the settings' Keys tab (OPTIONS › Controller › Keys in the game, or the launcher). Controllers work as a PS2 pad.

## Online

Make an account on [obsrv.org](https://obsrv.org) first. In the game: NETWORK PLAY, let it make a NET file, then log in with
your forum ID and password. Details: [network.md](network.md).

## Drawing the graphics

OPTIONS › Display › Renderer picks how the picture is drawn. It takes effect the next time you start the game.

- **OpenGL** is what Windows and Linux use unless you choose otherwise. On a Mac with Apple silicon the default is Metal.
- **Vulkan** is new and is never chosen for you. It appears in the list only where the program was built with it. If your
  graphics card has no Vulkan driver, or can't do what the game needs, or the window can't use it, the game says why in
  `logs/latest.log` and draws with OpenGL instead.
- **Software** draws on the processor. It is slow, and it is there for testing.

If the graphics card stops answering while you play on Vulkan, the game does not crash: the picture stops updating, the log says why,
and the next start uses OpenGL. Choose Vulkan again in the list to try it once more. (The same switch for a single run is
`--gs vulkan`, `--gs hardware` for OpenGL.)

Vulkan keeps what it has learned about your card in `vulkan_pipelines.cache` in the settings folder, so the second start is
quicker. Delete it any time; it is made again.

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
| Vulkan's cache and its "card stopped" note | `vulkan_pipelines.cache`, `vulkan_lost.txt` |
| Logs | `logs/latest.log`, `logs/previous.log` |

## If something goes wrong

Send `logs/latest.log` with your [bug report](https://github.com/HAB3X/OpenOutbreak/issues/new/choose). After a
crash and a restart, the crash is in `logs/previous.log`. Known bugs: [KNOWN BUGS.md](../KNOWN%20BUGS.md).

## Licences

Biohazard Outbreak belongs to Capcom. The downloads include SDL 3, Qt, the fonts Luckiest Guy, Fredoka, Arimo, Archivo
Narrow, Barlow, Nunito Sans and Inter, and stb_truetype; the Mac and Windows downloads also include Python, Pillow and
NumPy, and the Windows one the MinGW-w64 runtime. Their licences are in `licenses/` (on a Mac:
`Contents/Resources/licenses` inside the app).
