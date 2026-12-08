# A launcher for Windows: options (a proposal, nothing built)

The owner decides which, if any, before work starts.

## What there is now

- On the Mac, the launcher (`launcher/`, about 2,500 lines of SwiftUI) finds the disc images, makes the English patch with a
  progress bar (the game's `--prepare`), sets the PC menus' settings and keys (`--menu-json`, `--menu-set`, `--menu-bind`),
  imports and switches mods (zip, rar and 7z through the system's `bsdtar`), keeps save profiles and card backups, shows a
  character gallery with a 3D preview (SceneKit) and starts the games. None of it runs on Windows: SwiftUI, AppKit and
  SceneKit are Apple's only.
- On Windows, each game's folder (`tools/make_windows.py`) has `Play.cmd`: the game asks for the disc the first time,
  `tools/windows_play.py` makes the English patch in a console window, and the game starts. Settings and keys are changed in
  the game's own PC settings (OPTIONS). There are no save profiles, no mod import and no character gallery.

The launcher's real work is mostly done by the game and the Python tools already: `--disc-check`, `--prepare`,
`--menu-json`/`--menu-set`/`--menu-bind`, `tools/bh_build_patch.py`, `tools/bh_character_patch.py`. A Windows launcher would be
a front end on those, plus mod import and save profiles (files and folders).

## Option 1: our own small C++ launcher on SDL3 (recommended)

A third program in this repository, `launcher-sdl/`, built by the same CMake and MinGW-w64 as the games, drawing its few
screens with SDL3's renderer and the runtime's own UI code (`runtime/src/ui`: the PC menus' fonts, theme and widgets, which
already draw buttons, lists, sliders and key capture). SDL3 gives the file dialogs (`SDL_ShowOpenFileDialog`), message boxes
and process starting (`SDL_CreateProcess`).

- **Costs:** about 1,500-2,500 lines; 1-2 weeks. Mod archives: zip through a small library (miniz, MIT, one file); rar and 7z
  would need libarchive (BSD, a larger dependency) or be left to the player to unpack. The 3D character preview would be
  the costliest part (the runtime's GL device could draw it, but it's new work): leave it out at first.
- **For:** no new language or toolchain; ships as one more .exe next to SDL3.dll; it can be built and checked from this Mac
  like the games; it could later replace the Mac launcher too (one launcher for both systems), and it looks like the game's own
  PC menus.
- **Against:** hand-made UI (no native look, no screen reader support); everything SwiftUI did for free has to be written.

## Option 2: a .NET app (WinUI 3 or WPF)

A Windows-native app in C#, a second launcher next to the Mac one.

- **Costs:** about 2,000-3,000 lines; 2-3 weeks, much of it learning the platform. Needs a Windows machine (or a Windows VM)
  with Visual Studio to build and test it: WinUI and WPF don't build from this Mac. The 3D preview through a WPF Viewport3D or
  a WebView is possible but slow to write. Ships with the .NET runtime (self-contained: 60-150 MB) or asks players to install it.
- **For:** a proper Windows look and accessibility; .NET's zip support built in.
- **Against:** a second launcher to keep in step with the Mac one in another language; can't be built, tested or released
  from the Mac that builds everything else; big download.

## Option 3: a Python/Tk script with the folder's embeddable Python

`tools/windows_play.py` grown into a small Tk window. Python is in the folder already for the English patch.

- **Costs:** about 800-1,200 lines; a week. But the Windows embeddable Python has **no Tk** (no `tkinter`, no Tcl/Tk DLLs):
  they would have to be copied from a full Python install for Windows (about 10 MB more), which this Mac can't make by
  itself. Zip import is in the standard library; rar and 7z are not.
- **For:** quickest to write; the same language as the tools it drives; it could run on the Mac too.
- **Against:** Tk looks dated and doesn't scale well on high-DPI screens; the Tk copy is extra packaging work; a slower
  start; a second UI to keep in step with the Mac one.

## Recommendation

Option 1. It keeps the whole Windows release buildable and checkable from the Mac with the tools already in use, reuses the
PC menus' look and code, and could become the one launcher for both systems later. Start with the essentials (find or choose
the disc, make the patch with a progress bar, settings and keys through the existing `--menu-*` options, Play), then mods
(zip first), then save profiles; the 3D gallery last, if at all.

Until a launcher exists, `Play.cmd` works: the only gaps are the save profiles, mod import and the gallery. One small
improvement whatever is chosen: the game is a console program on Windows (its log goes to the console), so a console window
opens with it; a launcher would start it with no window (`CREATE_NO_WINDOW`) and keep the log in a file.
