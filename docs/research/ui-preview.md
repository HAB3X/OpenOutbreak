# Looking at the native screens without a game

One command draws a native screen to a picture in about a second, with no game boot and no game slot:

    python3 tools/ui_preview.py custom --game file2 --row 1 --scale 3 --out custom.png
    python3 tools/ui_preview.py options --game file1 --page Gameplay --out options.png
    python3 tools/ui_preview.py pause --all --out ~/pictures/pause/        # every tab

Screens: `options` (the main menu's Options), `pause` (the pause settings), `custom` (the Custom difficulty page). `--page` takes a tab's name or number,
`--row` the row the cursor is on (-1: the tab list), `--scroll` the first row shown, `--style 0|1|2` the three looks, `--background PICTURE` a game
screenshot to draw over (the character select behind the difficulty box, for instance), `--scale N` the size (3 is 1920 x 1344).

## How it works
- `src/native_settings.cpp` draws only through `Box` and `Text` (and a few game calls). `NativeSettings::RecordDrawing` makes them write what they would
  draw to a list instead; `PreviewScreen` draws one screen into it. The game's own build is unchanged.
- `tests/ui_preview.cpp` (target `ui_preview`) is that code with stand-ins for the game side, plus the settings model read from a file.
- The file is written by the game itself: `BH_DUMP_SETTINGS=FILE` makes a game binary write every tab and row of the title, pause and Custom screens at
  its first frame and end. `tools/ui_preview.py` does this by itself the first time and whenever the game binary is newer (`--refresh` to force it), keeping the
  files in `~/.cache/openoutbreak-preview/`. New rows (a new agent's) show up after the game is rebuilt: no game boot is needed to change layout, only to change rows.
- `tools/ui_render.py` draws the list as a picture (`--check` prints text that runs out of its box or the picture). Text uses a monospaced stand-in font at the
  game's letter width (half the font size); the game's own glyphs can replace it (`--glyphs`, to come: a one-time cut of the game's font, kept out of the repository).

## What it does not show
The game's own pieces (the pause window's sprites, the portraits, the select screens) and what other agents' screens draw with the game's own
functions; use a `--background` screenshot for what is behind. Look at the real game once before calling a screen done.
