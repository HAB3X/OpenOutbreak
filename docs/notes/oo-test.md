# oo-test: the playthrough test, the release script, the RecompLauncher draft (24 December 2026)

Branch `oo-test`, on top of `openoutbreak-one` 3ca5eca. No game was run. Everything below was built and unit-tested only.

## What is here

| Item | Files | State |
|---|---|---|
| 17, playthrough test | `tools/playtest.py`, `tests/test_playtest.py` (36 checks), `tests/playtest/` (three run lists, an example steps file, the list of known harmless log lines), `docs/PLAYTEST.md` | Written and tested against a stand-in program. Not run against a game |
| 19, release script | `tools/make_release.py`, `tests/test_make_release.py` (11 checks), a section in `docs/RELEASING.md` | Run for real for Mac and Windows up to its last gate (below) |
| 18, RecompLauncher | `docs/recomplauncher/recomplauncher.draft.json`, `docs/recomplauncher/LISTING.md` | A draft that passes their schema. Nothing sent |
| ctest | `playtest_tools`, `make_release_tools` in `CMakeLists.txt` | Passed in the arm64 and Intel Mac builds (28 of 28 entries that start no game, before the rebase onto 3ca5eca) |
| A side fix | `tests/test_studio.py` | The one check that needs the Resident Evil 4 disc is skipped when that disc is absent, in place of an error |

## The playthrough test

The commands and times are in `docs/PLAYTEST.md`. Short form, from a checkout with `build/` made:

```sh
python3 ~/Developer/outbreak-decomp/scratch-search/slot.py -k game -n 3 -- \
  python3 tools/playtest.py all tests/playtest/runlist-quick.tsv --out ~/Documents/OpenOutbreak-review/playtest/quick
```

22 runs (each of the 11 scenarios for a minute, normal and Classic), about 1 hour 15 minutes, at most 2 hours 35 minutes. The full list
(`runlist.tsv`, 44 runs: tour, play, Classic, forced actions) is about 5 hours, at most 9. The times are estimates.

Five things are not measured and the first run will settle them (the guide lists them): File 1's scenario select presses, the Classic
pass's presses to the Custom page's START, File 2's action byte, the stage word, and whether the original game logs missing files as
a matter of course. Each ends as a named STUCK or MISSING, never as a silent pass.

The Classic pass relies on the line `src/original.cpp` prints when the gate comes on. If that line changes, change `CLASSIC_LOG` in
`tools/playtest.py`.

## The release script

`python3 tools/make_release.py` (from `openoutbreak-launcher`, clean). It never tags, pushes or uploads; a test checks the script holds
no such command.

Trial on this Mac, 24 December (`--only mac,windows --no-game-starts --any-branch`): the Python tests, the arm64 build (252 s), the
Intel build (217 s), the launcher, `ctest` in both, the runtime's two test programs, the Mac pack (112 s), the Windows build (327 s)
and the Windows pack all passed. Both downloads hold no disc data (Mac 4,400 files, 111 MB; Windows 1,178 files, 74 MB). About 20
minutes in all from nothing.

It then **stopped at `tools/release_check.py --tree`**, as it should when that check fails. The check found:

- names of functions from the private decompilation in tracked files: 13 documents under `docs/` and 10 source files under `src/`
  (comments that name a game function, such as `Players_Update` in `src/comfort_pause.cpp`);
- one name inside the Mac app's bundled libpng (`_png_read_fin...`), which looks like a false match on a public library.

These were in the tree before this branch. The lead has to decide: the test build 2 notes call the decompilation a separate public
repository, so the check may be out of date, or the names have to come out. The script was not changed to pass it.

Linux was skipped: the Lima machine `bh-linux` is running but bare (no clang, no SDL builds), so the Linux builds do not work on this
Mac today. The Linux part of the script follows `docs/building-linux.md` and has not been run.

`ctest` has two entries that start each game for a moment with no window (`controls_check`, `ui_text_check`). They were left out here
(`--no-game-starts`). A real release runs them, so it needs the owner's yes for a game start.

## Left to do

1. Run the quick list once the owner agrees to game runs; fix the five unmeasured parts it shows up.
2. Decide what to do about the private-names check, then run the release script to its end.
3. Set the Linux machine up again if Linux downloads are wanted.
4. RecompLauncher: the seven gaps in `docs/recomplauncher/LISTING.md` (three launcher options, the data folder, the update check,
   the file in each download, an AppImage), and the owner's decision to list.
5. No build runs by itself on each change: the builds need the discs, which a hosted service cannot have. The release script is the
   one command to run after each milestone.
