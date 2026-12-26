# The launcher and install wizard

`launcher-qt/` is the games' launcher for macOS, Windows and Linux: one Qt 6 Widgets program in C++. Its layout and flow
follow OpenMW's launcher and wizard (OpenMW is GPL-3: its code was read for the layout, none of it was copied).

It replaces, once it has been tried by players:

- the SwiftUI launcher in `launcher/` (macOS only), and the per-game apps' shell launcher `tools/app_launcher.sh`;
- `Play.cmd` and `tools/windows_play.py` in the Windows folders.

Those stay in the repository until then. `tools/make_app.py qt-launcher` and `tools/make_windows.py launcher` make the new
app and folder; the old commands still make the old ones.

## What the player sees

**The install wizard** opens at the first start, and again from the launcher (the Play page's "Add this game", or Advanced's
"Run the install wizard"):

1. Welcome: what the launcher plays and what the player needs.
2. Installation method (as OpenMW's wizard asks): look for my disc images, choose my disc images, or I don't have one.
   - Look: the wizard searches Downloads, Documents, Desktop, Movies, `~/Games` and `~/ISOs` (three folders deep, files over
     400 MB) in the background and lists the images of the two games, each named as the game it is. The player ticks
     the games to set up: File 1, File 2 or both, one image for each. The first image found of each game not set up yet is
     ticked already. One it found but can't use is greyed with the reason. "Choose another file" adds one by hand.
   - Choose: the disc image page has a box for each game: an .iso, or a .cue with its .bin. Filling in one box is enough. The
     wizard reads each disc itself and says which game it is; a disc in the other game's box is refused. It accepts only the supported Japanese discs: File 1 (SLPM-65428) and File 2 (SLPM-65692, version 1.03). It names and
     refuses anything else plainly: another game, an American or European disc, another version, or a fan translation (the
     File 2 image on the development Mac is an English fan translation of version 1.03, and is refused as one).
   - None: a page that says what is needed and that OpenOutbreak can't supply it; Finish ends the wizard.
3. The language: English (a patch made from the disc) or Japanese (the disc as it is, no patch). It is one choice for both
   games; to give each its own, set them up one at a time.
4. Import saves (as OpenMW's import page): optionally a PCSX2 memory card, copied in as the card of each game being installed.
5. Installing: the games are installed one after the other. Each one's English patch is made with a progress bar and a log
   (about 20 seconds on an M4). Japanese has nothing to make. A game that is done stays set up if the next one fails or the
   player cancels.
6. Ready: says what was set up and what was brought in; Finish opens the launcher.

**The launcher** has its pages as icons across the top and a Play button at the bottom right:

| Page | What it has | Where it's kept |
|---|---|---|
| Play | File 1 and File 2: choose one, or "Add this game" for one not set up | the launcher's `launcher.ini` |
| Content | the content packs in the launcher's `Packs` folder, each on or off (RE4 content is held back from this release and isn't shown) | the game's settings |
| Online | how Network Play on obsrv.org works, and the DNS server (`--dns`) | `launcher.ini` |
| Advanced | the disc, language and folders; open the settings and logs folders; run the wizard; make the English patch again; use a PCSX2 memory card (its saves become the game's, the card they replace kept in `memcards/backups`); look for a newer version | |

The game's settings (controls, camera, game settings and cheats, display and renderer, audio, language, content packs, and putting
each back as it was) are in the games themselves, not in the launcher: they were here until 2026-12-08 and moved so that nothing is
set in two places. The launcher still uses the game's `--menu-json` and `--menu-set` to put the wizard's language in the game's
Language setting. There is no Classic mode: OpenOutbreak is File 1, File 2 and, later, File 3, each with the fixes on.

No new game-side setting was needed. Two things the owner listed have no setting in the games, and the launcher doesn't
invent one:

- **An obsrv.org account.** The games log in on obsrv's own web page inside the game, typed with the keyboard
  (docs/network.md). The launcher explains this and keeps no account or password.
- **Fixes.** The port's fixes to the games' data (`tools/bh_data_fixes.py`) come with the English patch; a game set up in
  Japanese plays the disc unchanged.

**Play** makes the English patch first when it's due (none yet, the disc or the builder changed, or `bindings.txt` is newer
than the patch: its button pictures show the keys), the character mods' patch when `characters.txt` switches any on, then
starts the game with the patches in the old launchers' order (English, edited rooms, characters). The game's output goes to
`launcher-game-output.log` in its settings folder; its own log is `logs/latest.log` there. Closing the window never stops a
running game: the launcher quits when the game ends.

## Where things are

The launcher finds what it drives relative to its own program:

| | macOS app | Windows folder | Linux folder |
|---|---|---|---|
| the launcher | `Contents/MacOS/biohazard-launcher` | `OpenOutbreak.exe` | `biohazard-launcher` |
| the games | beside it in `Contents/MacOS` | beside it | beside it |
| the patch builder | `Contents/Resources/english-patch` | `english-patch\` | `english-patch/` |
| Python (Pillow, NumPy) | `Contents/Resources/python` | `python\` (embeddable) | `python/` if there, else the system's `python3` |
| Qt | `Contents/Frameworks`, `Contents/PlugIns` | `Qt6*.dll`, `platforms\`, `styles\` | the system's Qt 6 (see Linux) |

The launcher's own settings (`launcher.ini`: the games set up, their disc, language and settings folder, the last game,
the DNS server) are in `Biohazard Outbreak Launcher/` (the folder keeps its old name so nobody's saves or settings move) beside the games' settings folders: `~/Library/Application Support`
on macOS, `%APPDATA%` on Windows, `~/.local/share` on Linux. The games keep their settings where they always have.

Options, for a development build or a test (`biohazard-launcher --help` isn't one: an unknown option prints this):

```
--games DIR          the folder with biohazard-file1 and biohazard-file2
--builder DIR        the English patch builder's root: the repository, or an english-patch folder
--python PROGRAM     the Python that runs it (with Pillow and NumPy)
--config DIR         the launcher's own settings folder
--game-settings DIR  each game's settings in DIR/file1 and DIR/file2
-- OPTIONS...        passed on to the game when Play starts it
```

### Portable mode

Put a file named `portable.txt` (it can be empty) in the folder that holds the launcher: beside the app on a Mac, beside
`biohazard-launcher.exe` on Windows, beside the program on Linux. The launcher then keeps its own settings in `data/launcher`
there, and starts each game with its settings, saves and mods in `data/file1` and `data/file2`. Copy the folder to another
computer or a USB stick and everything goes with it. Without the file nothing changes. `--config` and `--game-settings` still
win over it. Only a game started from the launcher is portable; a game started by itself uses the usual folder.

### Started by RecompLauncher

`recomplauncher.json` (at the repository's root, put at the top of each download by the packaging tools) tells RecompLauncher
how to set the games up and start them. It uses two options that need no window:

```
biohazard-launcher --prepare --file1=DISC [--file2=DISC]   the disc checked and the English patch made, if it's due
biohazard-launcher --play --file1=DISC                     what Play does, for one game; waits for it and gives its exit status
```

`--prepare` prints `progress FRACTION TEXT` lines, `wrong-input file1 REASON` for a disc that can't be used, and
`progress 1.00 Already built` when nothing is due. `--play` shows a small progress window only when the patch is due (keys
changed in the game).

RecompLauncher sets `RECOMPLAUNCHER_DATA`, the folder for everything the games write. The launcher and the games then keep it
all there, over portable mode: `file1` and `file2` (settings, saves, logs), `Biohazard Outbreak Launcher` (`launcher.ini`,
`Packs`) and `screenshots`. With `RECOMPLAUNCHER=1` the launcher doesn't look for newer versions. Without these variables
nothing changes.

### Update check

When the launcher opens it asks GitHub's public release list for `HAB3X/OpenOutbreak` (through the system's `curl`; nothing
about the player is sent). If a release is newer than the launcher, a notice at the top shows its name and the first lines of
its notes, with **Open the download page**, **Not now** and **Skip this version**. It never downloads or installs anything.
The Advanced page turns the check off, and includes test builds (releases marked as pre-releases) if asked. A missing `curl`
or a failed request shows nothing. The version compared is the launcher's CMake `VERSION`.

## Building

The launcher is its own CMake project: the games don't need Qt. It needs Qt 6.5 or later (6.12.1 is what was used).

**macOS** (Homebrew's Qt is for this Mac's processor only):

```sh
brew install qt
cmake -S launcher-qt -B build-launcher -G Ninja -DCMAKE_PREFIX_PATH=$(brew --prefix qt)
cmake --build build-launcher
./build-launcher/biohazard-launcher --games build --builder . --python python3
python3 tools/make_app.py qt-launcher [--release]   # OpenOutbreak.app, both games inside
```

The Qt launcher's app is called "OpenOutbreak"; the older SwiftUI launcher (`make_app.py launcher`) is still called "Biohazard Outbreak
Launcher". `make_app.py qt-launcher` puts the launcher, both games (each one built), SDL3, Qt (with `macdeployqt`), the Python and the
builder into one app, signs it ad hoc and checks that nothing in it loads from outside the system or the app. `--release`
also checks that the app's Python makes the same English patch as the repository's, byte for byte, and zips it as
`Biohazard-Outbreak-VERSION-macOS.zip`. The app carries the Qt the launcher was built with (the launcher build's `Qt6_DIR`).

**A universal Mac app** (`--arch universal`, what releases are) needs a universal Qt: Homebrew's is arm64 only. qtbase
6.12.1 is built once from the same checksum-checked source as Windows's (below), for both processors in one build, with
its own copies of the libraries it uses (nothing from Homebrew), into `~/Developer/qt6-macos-universal/6.12.1` (about 20
minutes on 10 cores, 120 MB installed):

```sh
cmake -S qtbase-src -B qtbase-build -G Ninja -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0 \
      -DCMAKE_IGNORE_PREFIX_PATH="/opt/homebrew;/usr/local" -DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF \
      -DCMAKE_INSTALL_PREFIX=$HOME/Developer/qt6-macos-universal/6.12.1 -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=ON \
      -DQT_BUILD_EXAMPLES=OFF -DQT_BUILD_TESTS=OFF -DFEATURE_sql=OFF -DFEATURE_network=OFF -DFEATURE_dbus=OFF \
      -DFEATURE_printsupport=OFF -DFEATURE_concurrent=OFF -DFEATURE_openssl=OFF -DFEATURE_zstd=OFF -DFEATURE_icu=OFF \
      -DFEATURE_glib=OFF -DFEATURE_system_zlib=OFF -DFEATURE_system_png=OFF -DFEATURE_system_jpeg=OFF \
      -DFEATURE_system_harfbuzz=OFF -DFEATURE_system_freetype=OFF -DFEATURE_system_pcre2=OFF \
      -DFEATURE_system_doubleconversion=OFF -DFEATURE_system_textmarkdownreader=OFF
cmake --build qtbase-build && cmake --install qtbase-build
cmake -S launcher-qt -B build-launcher -G Ninja -DCMAKE_PREFIX_PATH=$HOME/Developer/qt6-macos-universal/6.12.1 \
      -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_BUILD_TYPE=Release
```

One universal build was chosen over joining two single-processor Qt builds with `lipo`: Qt supports it directly, both
halves are the same Qt by construction, and `macdeployqt` then copies frameworks that are already universal. An arm64-only
app made from it keeps universal Qt frameworks (only the launcher is thinned), which costs some size.

Or with the games, from the top level: `cmake -S . -B build -DBH_BUILD_LAUNCHER=ON -DCMAKE_PREFIX_PATH=$(brew --prefix qt) ...`.

**Windows** (cross-built on the Mac with Homebrew's MinGW-w64, as the games are). Qt's own prebuilt MinGW package can't be
used: it is built with MinGW 15.1 against the old MSVCRT C runtime, while Homebrew's MinGW-w64 (gcc 16) uses the UCRT, and
the two runtimes can't be mixed in one program. So qtbase is built from Qt's source with Homebrew's MinGW-w64, once
(about 25 minutes on 10 cores, 250 MB installed):

```sh
curl -LO https://download.qt.io/official_releases/qt/6.12/6.12.1/submodules/qtbase-everywhere-src-6.12.1.tar.xz
tar xf qtbase-everywhere-src-6.12.1.tar.xz && mv qtbase-everywhere-src-6.12.1 qtbase-src
cmake -S qtbase-src -B qtbase-build -G Ninja -DCMAKE_TOOLCHAIN_FILE=/path/to/mingw-w64-toolchain.cmake \
      -DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY -DQT_HOST_PATH=$(brew --prefix qtbase) \
      -DCMAKE_INSTALL_PREFIX=$HOME/Developer/qt6-mingw64/6.12.1 -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=ON \
      -DQT_BUILD_EXAMPLES=OFF -DQT_BUILD_TESTS=OFF -DFEATURE_sql=OFF -DFEATURE_network=OFF -DFEATURE_dbus=OFF \
      -DFEATURE_printsupport=OFF -DFEATURE_concurrent=OFF -DFEATURE_openssl=OFF -DFEATURE_zstd=OFF \
      -DFEATURE_system_zlib=OFF -DFEATURE_system_png=OFF -DFEATURE_system_jpeg=OFF -DFEATURE_system_harfbuzz=OFF \
      -DFEATURE_system_freetype=OFF -DFEATURE_system_pcre2=OFF -DFEATURE_system_doubleconversion=OFF \
      -DFEATURE_system_textmarkdownreader=OFF
cmake --build qtbase-build && cmake --install qtbase-build
```

`CMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY` keeps it from finding Homebrew's macOS libraries; OpenGL must stay on (Qt 6.12.1's
Windows platform plug-in doesn't compile without it). The host tools (moc, uic) are the Mac's Qt (`QT_HOST_PATH`), so its
version must match. Then, with Qt's own `qt-cmake` (it brings the MinGW-w64 toolchain file Qt was built with):

```sh
$HOME/Developer/qt6-mingw64/6.12.1/bin/qt-cmake -S launcher-qt -B build-launcher-windows -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-launcher-windows
python3 tools/make_windows.py launcher --build build-windows --launcher-build build-launcher-windows --python DIR
```

`make_windows.py launcher` makes one folder, `OpenOutbreak-Windows`, with `OpenOutbreak.exe` (what the player
opens), both games, SDL3.dll, Qt's DLLs and plug-ins, MinGW's C++ runtime DLLs, the builder, the Python and the licences,
and checks that every DLL each program loads is either Windows's own or in the folder.

**Linux**: the distribution's Qt 6 (Debian and Ubuntu: `qt6-base-dev`; Fedora: `qt6-qtbase-devel`) and the same CMake
steps as on macOS. A Linux folder has the launcher, both games and `english-patch/` side by side, with a `python/` folder
if it carries its own Python; Qt comes from the system (`libqt6widgets6` or the distribution's equivalent).

## Testing

`launcher_test` (built with the launcher when Qt's Test module is there) drives the real wizard and launcher headless
(`QT_QPA_PLATFORM=offscreen`): the disc checks, the wizard clicked through with a real disc (a fan-translated File 2
refused on the way), every launcher page, Original game on and off (read back from the game), and Play, which starts the
game with the options given and waits for it to end with status 0. With `BH_TEST_EVIDENCE` set it saves a picture of each
wizard page and launcher page.

```sh
mkdir -p /tmp/bh-launcher-test
QT_QPA_PLATFORM=offscreen BH_TEST_WORK=/tmp/bh-launcher-test BH_TEST_GAMES=build BH_TEST_BUILDER=. \
BH_TEST_PYTHON=python3 BH_TEST_FILE1_DISC=/path/to/file1.iso BH_TEST_FAN_DISC=/path/to/fan-file2.iso \
BH_TEST_EVIDENCE=/tmp/bh-launcher-pictures BH_TEST_GAME_ARGS="--headless --mute --run-seconds 40" \
./build-launcher/launcher_test
```

With `BH_TEST_FILE2_DISC` as well, it also sets both games up in one run of the wizard (in a temporary folder).

`BH_TEST_WORK` must be empty: the test sets up a game from nothing. `BH_TEST_LANGUAGE=japanese` sets it up in Japanese
(no patch).

Under Wine (from the Mac), copy the Windows folder, add `launcher_test.exe`, `Qt6Test.dll` and
`platforms/qoffscreen.dll` from the Windows Qt, and **take `platforms/qwindows.dll` out of the copy**. Wine 8.17 doesn't pass
`QT_*` environment variables to Windows programs, so `QT_QPA_PLATFORM=offscreen` is silently lost and Qt opens real
windows; give `-platform offscreen` on the command line instead, and without `qwindows.dll` Qt can't fall back to a window.
For pictures with text, put a TrueType font in the copy's `lib/fonts` (the offscreen platform has no fonts of its own on
Windows). Paths are Windows paths (`Z:\...`), and in a prefix used for tests set
`HKCU\Software\Wine\WineDbg ShowCrashDialog = 0`, or a crashing program opens Wine's crash window.

```sh
wine64 launcher_test.exe -platform offscreen -o 'Z:\tmp\result.txt,txt'   # with the BH_TEST_* variables as above
```

## What was checked, and what wasn't

Checked on 2026-12-01 on an Apple-silicon Mac (macOS 26), Qt 6.12.1:

- **macOS (arm64)**: `launcher_test` passed headless: the fan-translated File 2 image refused by name, the original File 2
  and File 1 discs accepted, the wizard clicked through in English (the patch made by the repository's builder, 11 MB),
  every launcher page drawn, Original game switched on and off and read back from the game, and Play starting File 1
  with the English patch (its title screen pictured at 38 seconds), the game ending with status 0.
- **The Mac app** (`make_app.py qt-launcher --release`): signed, nothing loaded from outside the app, its Python's English
  patch identical to the repository's; its launcher started offscreen and loaded only the app's own Qt and libraries.
- **Windows under Wine 8.17**: the same test passed with the folder `make_windows.py launcher` made, set up in Japanese:
  wizard, every page, Original game, and Play starting File 1 headless. In English the wizard starts the folder's Python
  builder correctly, but NumPy then stops under this Wine (`ucrtbase.dll.crealf` isn't implemented in Wine 8.17; Windows 10
  and later have it): the English step can't be tested under this Wine.

Not checked:

- **Real Windows and Linux.** Nothing has run on a Windows PC or a real Linux PC (see release 0.2.0 below).
- **The English patch under Wine** (above): the builder itself now works on Windows and Linux (free fonts,
  `translations/fonts`), proven on Linux.
- **Clicks by a person.** The tests click real widgets, but offscreen: the key capture on the Controls page (a real key
  press), file dialogs and the look in the system's own style weren't tried by hand.

## Release 0.2.0 (2026-12-01)

The launcher is what all four downloads open (docs/RELEASING.md). `launcher_test` passed for both games
(`BH_TEST_GAME=file1|file2`):

- **macOS**: in English, on arm64 from the build, and inside a copy of the unzipped universal release app with no
  builder or Python given, so the wizard used the app's own Python (its patch identical to the repository's).
- **Linux** (the Lima VM, Ubuntu 26.04, Qt 6.10.2 from Ubuntu): in English with the system's Python, Pillow and NumPy, on
  arm64 and on x86_64 (Rosetta), the games drawing through SDL's offscreen driver.
- **Windows under Wine 8.17**: in Japanese, from the unzipped release folder.

