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

## What a player would hit today

See the build note (`~/Documents/OpenOutbreak-review/file3-build/note.md`): what runs, what does not, and why.
