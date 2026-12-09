# Building and running File 3

File 3 is `biohazard-file3`: File 2's program with File 1's scenarios laid into File 2's disc. It needs both Japanese discs. The data File 3 plays is built on
your computer from your two discs (a runtime patch, a few hundred MB); nothing of either game is in this repository. The design is in
`file3-architecture.md`.

## Build

```sh
cmake -S . -B build -G Ninja -DFILE1_DISC="/path/to/File 1.iso" -DFILE2_DISC="/path/to/File 2 (Japan).iso"
cmake --build build --target biohazard-file3
```

The same `build/` also holds `biohazard-file1` and `biohazard-file2` (`cmake --build build`); File 3 does not change them.

## The data (one command, a few minutes the first time)

```sh
python3 tools/bh_build_patch.py file2 build/english-file2.patch        # the English text for File 2 (once)
python3 tools/bh_build_patch.py file1 build/english-file1.patch        # and for File 1 (once)
python3 tools/bh_file3_data.py build/file3.patch --english             # File 1's five scenarios added to File 2's disc, in English
```

`build/file3.patch` holds disc bytes: keep it in `build/`, never in the repository or anywhere you share.

## Run

```sh
./run.sh file3
```

(`run.sh` makes the English patches and `build/file3.patch` on the first run, then plays File 2's disc with them.) By hand:
`build/biohazard-file3 --disc "/path/to/File 2 (Japan).iso" --patch build/english-file2.patch --patch build/file3.patch`.

File 3 starts at File 2's title. Single Play opens the scenario select: File 1's five scenarios on the left, File 2's six on the right
(arrows, mouse or pad; Enter or a click chooses; Shift goes back).

## Headless checks (no window, muted)

```sh
python3 ~/Developer/outbreak-decomp/scratch-search/slot.py -k game -n 3 -- \
    python3 tools/file3_probe.py file3 --out /tmp/f3 --patch build/file3.patch --scenario 1 --walk 4
```

`tools/file3_probe.py` plays the menus into the scenario, walks, takes pictures and prints the room and position. Tests: `ctest --test-dir build`
(the registry), `python3 tests/test_file3_convert.py` (the enemy file converter).

## Tests

`ctest --test-dir build` (the registry and its lookups, the UI elements, and the project's other tests), `python3 tests/test_file3_convert.py` (the event file and enemy file converters, against all five of File 1's
scenarios), `python3 tests/test_file3_data.py` (the text packs, the registry's order, the rooms' places to stand). The last two read File 1's disc named in `local.json`.

## What a player would hit today

- All eleven scenarios start and play; the scenario select, the room browser and the title banner are File 3's own screens.
- File 1's scenarios have no placed room objects (crates, barricades): File 2 refuses File 1's object file and the conversion needs the decompilation's field names.
- File 1 enemy kinds 9 and 27 stand still; the six other kinds File 1 alone has (10, 17, 26, 37, 38, 52) run File 1's AI as carried machine code.
- File 2's script handlers run File 1's scripts: seven of them (ops 0x62, 0x135, 0x131, 0x156, 0x49, 0x158, 0x16) behave as File 2's, so a puzzle that uses them may not behave as in File 1.
- Characters, costumes and partners are the game's own screens (File 2's rules).
- The room browser's start place is where a character stands who comes in through a door to the room; a room no door leads to uses where its first camera looks.
- Multiplayer is not in File 3 yet (it waits for the online flow being built on its own branch).
- See `~/Documents/OpenOutbreak-review/file3-build/note.md` for what was seen in runs.
