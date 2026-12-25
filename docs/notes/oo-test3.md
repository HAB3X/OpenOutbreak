# oo-test3: the STUCK tour of Decisions, Decisions, and a slowdown found on the way (25 December 2026)

Branch `oo-test3`, on top of `openoutbreak-one` 258b401. The games were run with no window and no sound, through `tools/playtest.py`.

The final full run (`~/Documents/OpenOutbreak-review/playtest/final-2026-12-25/report.md`) gave 43 PASS and 1 STUCK: File 1's
Decisions, Decisions tour, "play did not come back for 90 s (room 88)", "the tour ended in room 89". The first full run had passed the
same tour.

## 1. The STUCK: the player died, and the tool did not know the results screen

**What happened.** The player's character collapsed. The game ended the scenario as it should: it faded out, ended the game's frame
jobs and showed its results screen ("YOU DIED"), which waits for the player to press OK. The tool saw no play, pressed nothing (the
screen is none of the ones it knows), and after 90 seconds called the run STUCK. It is not a fault of the port, and no door is at
fault: rooms 88 and 89 are joined by doors (87 to 88, 88 to 89, 80, 86 and 91 to 89).

**Evidence.**

- The game log of the STUCK tour: in room 88 the game's frame jobs went from three to none in one step ("controls: Menus (tasks 0)"),
  with the game's phase at playing a second before; 11 s later one load (the game's thread busy 220 ms in a second), then the game's
  thread idle (10 ms a second) for good while the frame counter kept moving. No pause or status screen was up.
- The same tour run again here stopped the same way in room 86 (`full-s1`, 885 s). It is a matter of chance: 2 of 11 full tours
  stopped (the final run and `full-s1`), always 13 to 14 minutes in, in rooms 86 to 88, where an enemy keeps hitting the player
  (the tool refilled health 4 to 12 times in each of those rooms). Health refilled at each look does not stop every death: a hit or a
  hold between two looks can take all of it.
- Rooms 88 and 89 on their own pass: three runs of 3 minutes in room 88 (seeds 1 to 3) and four short tours of rooms 86 to 89
  (seeds 1 to 4) all passed.
- A character marked as collapsed (the game state's byte 0xA7, `ScenarioEnd_Countdown` in the decompilation) gives the same steps in
  the same order: the frame jobs gone within 8 s, phase 12 (the scenario's end), then phase 13 (the results) for as long as nobody
  presses OK, the game's thread at 10 ms a second. Its picture is the results screen, "YOU DIED".
- Ruled out on the way: a game timer (a run standing still in room 80 for 18 minutes did not stop), the pause menu's cursor (it
  starts at the top each time the menu opens), and the leave-game phase (forced by hand it gave a different end, a fatal call).

**The fix** (`tools/playtest.py`). At each look the tool reads the game's phase. In phase 12 or 13 the run ends with no fault and an
`ended` line: "the player's character collapsed in room N" (byte 0xA7 set) or "the scenario was done". `report.md` lists such runs,
and `all` goes on with the rest of a tour in a further run, the room it was going to included (before, that room was left out as if
at fault, so room 89 was never seen). `docs/PLAYTEST.md` says so. Checked against the real game: a run whose character is marked
collapsed now ends in 12 s with PASS and the `ended` line, not STUCK after 90 s.

## 2. Found on the way: the renderer slowed down a little more every second on some screens

**What happened.** While the results screen stood, the render thread's time went up by about 6 ms every second (35 ms a second to
926 ms in 90 s). The same happens in play: 80 status screens in a row took the game from 30 pictures a second to 0 to 11, 80 pause
menus the same; 80 attacks (no screen) did not. A player who opens the status screen often would see the game slow to a crawl.

**Why.** The hardware renderer keeps a record of each rectangle the CPU writes into a page whose newer copy is the GPU's, until the
rectangle is merged into memory's copy (`ps2-native-runtime/hw/hw/hwgs.cpp`, `partialWrites_`). These screens upload the same
pictures every frame into pages no draw reads from memory's copy, so the merge never came and a new record was added each frame.
The list's cap of 64 forgets only rectangles that no longer wait for a merge, so it let none go: counted in a run, 37,000 records after
a minute of status screens, every one looked through for each block of each later upload.

**The fix** (`ps2-native-runtime/hw/hw/partial_writes.h`, used by `hwgs.cpp`). A new record takes the place of the older ones it covers
(the same format, base and width, its rectangle inside the new one); their waiting pages and valid pages go to it. Nothing is lost: a
merge copies the rectangle from local memory as it is when the merge is made, so the newest rectangle's merge puts in all the older
ones would have. `tests/partial_writes_test.cpp` (ctest `partial_writes`) models a minute of the status screen (7,200 records before,
2 now) and checks what is carried over and what is kept.

**Measured with the fix**, the same probes as before: 80 status screens and 80 pause menus kept 30 pictures a second, the render
thread at 80 to 110 ms a second all through (before: up to 900 ms and 0 to 11 pictures); the results screen of a death held at 29 ms
a second for its whole wait (before: from 57 to 995 ms in 80 s). A whole tour of Decisions, Decisions peaked at 361 and 378 ms.

## Checks

- `python3 tests/test_playtest.py`: 56 checks pass (3 new: a scenario the game ends stops the run and says why; a death ends a run
  with no fault; `all` goes on with a tour the player died in and enters that room again).
- `ctest`: 56 tests, all pass (one, `picture_diff_tool`, skipped as before). New: `partial_writes`.
- Both games and File 3 build.
- File 1's Decisions, Decisions runs on the fixed build (`all tests/playtest/runlist.tsv --game file1 --only s41`): tour PASS (48 of
  54 rooms; the 6 not seen are rooms no door leads to), play PASS, Classic PASS, forced actions PASS (4 runs, 4 PASS). One more tour of
  the same: PASS, 48 of 54.
- After a death the game goes on as it should: OK on the results, then the save question, YES, back to the title, and a new game
  starts (no fatal).

## Left to do

1. The renderer's records can still wait for good on a page a target drew over before their merge (none were seen in these runs:
   all 37,000 waited on pages memory's copy was out of date for). The cap of 64 lets go only records with nothing waiting.
2. Run the whole list again (`runlist.tsv`, both games) on this build: only Decisions, Decisions' four runs were run here.

## Also seen

- With `TWIN_HW_STATS=1` the renderer's lines on stderr can land in the middle of a `peek` answer on stdout, and the tool then cannot
  read the answer (one probe stopped on "00290000encoders"). Leave it off for playtest runs, or give its lines their own stream.
