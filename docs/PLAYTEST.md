# The playthrough test

`tools/playtest.py` plays each game with no window and no sound and says whether it held up. It starts a game, goes through the menus into
a scenario, plays with random or scripted input, takes pictures, and ends with one word for the run: PASS, CRASH, HANG, STUCK or MISSING.
It was written on 24 December 2026 and **has not been run against a game yet**: its parts are checked against a stand-in program
(`tests/test_playtest.py`, 38 checks). The first real run will show which of the unmeasured parts below need a fix.

A run needs one game's disc and nothing of the other game's. `all` skips the game whose disc or program is missing and says so.

## The commands

```sh
SLOT="python3 $HOME/Developer/outbreak-decomp/scratch-search/slot.py -k game -n 3 --"
# every scenario of both games for one minute, normal and Classic: 22 runs, about 1 hour 15 minutes
$SLOT python3 tools/playtest.py all tests/playtest/runlist-quick.tsv --out ~/Documents/OpenOutbreak-review/playtest/quick
# the full list: a tour of the rooms, three minutes of play, the Classic pass and forced actions for each scenario: 44 runs, about 5 hours
$SLOT python3 tools/playtest.py all tests/playtest/runlist.tsv --out ~/Documents/OpenOutbreak-review/playtest/full
# one game only, or one scenario, or carry on after a stop
$SLOT python3 tools/playtest.py all tests/playtest/runlist.tsv --out DIR --game file2 --only s40 --resume
# one run by hand: File 2, Wild Things, start in room 7, 90 seconds
$SLOT python3 tools/playtest.py run file2 40 --room 7 --seconds 90
```

The number after the game is the scenario's own number, not its place in the select. File 1's are 1 Outbreak, 2 Below Freezing Point,
28 The Hive, 35 Hellfire and 41 Decisions, Decisions. File 2's are 20 Training Ground, 40 Wild Things, 10 Underbelly, 26 Flashback,
15 Desperate Times and 6 End of the Road. A number that is not the game's own is refused before a game starts (`run file2 1` says
"file2 has no scenario 1").

The times are estimates (about two minutes from start to play, then the run's own length). They have not been measured. The longest
the lists can take, if every run uses its whole time limit, is 2 hours 35 minutes for the quick list and about 9 hours for the full one.
`tests/playtest/runlist-rooms.tsv` adds a run that starts in each of the 309 rooms (about 15 hours): use `playtest.py missed DIR`
instead, which lists only the rooms a tour did not reach.

Each run leaves a folder with `game.log`, `shots/`, `sheet.png` (its pictures on one page) and `result.json`. `all` writes `report.md`
(the counts, every run that did not pass and why) and `report.tsv`.

## What each verdict means

| Verdict | What happened |
|---|---|
| PASS | The run reached play and lasted its time with none of the below |
| CRASH | The program ended by itself, or its log says `fatal` |
| HANG | The game's frame counter stopped for 20 seconds, the game stopped answering, or the run's time limit ran out |
| STUCK | The menus did not lead into the scenario, another scenario or room came up, a door did not open, the Classic gate did not come on, or play did not come back for 90 seconds |
| MISSING | The log names a file the disc does not have |
| FORCED | A forced-action run did not pass. An action number the game never uses can stop the original game too, so a person has to look |

Lines the original game also causes can be listed in `tests/playtest/known_log_lines.txt` with the reason; they are then not counted.

## How it works, and where the method comes from

- **Into a scenario.** The menu presses and the checks of where the game is are `tools/ai_scenario.py`'s, which earlier runs used.
  File 2's scenarios are chosen by the byte its scenario select writes (measured in `tools/file3_probe.py`).
- **Into a room.** Two ways. `--warp start` builds a small patch from the player's disc that changes the room the scenario's opening
  records name (`tools/bh_studio.py`). `--warp doors` puts the player in each door on the way. Four scenarios have no such records
  (Outbreak, Decisions Decisions, Underbelly, End of the Road), so they use the doors.
- **A tour** visits every room the doors reach, nearest first, and notes each door that did not open.
- **Random input** comes from a seed, so the same seed presses the same keys. **Scripted input** is a steps file
  (`tests/playtest/steps-example.txt`).
- **Forced actions** store each action number in the player's record and in every active enemy's record.
- **The Classic pass** (`--classic`) switches the "Classic (PS2)" row on and starts the scenario from the Custom page, then looks in
  the log for the line the Original gate prints when it comes on.

The random input mix, the room tour, the forced actions and the picture sheet follow the test scripts of the CC0 upstream PC port
(`tools/dev/session/rnd.py`, `rooms.py`, `force_actions.py`, `sheet.sh`); each place in the code has a `src:` note. Ours is written for
this runtime: it drives the game through the `--control` FIFO, not a debugger.

## Not measured yet (the first run will tell)

1. **File 1's other four scenarios.** A new card opens only the first. The run switches "Unlock everything" on and presses Right on the
   scenario select; whether Right is the key and the save is unlocked in time is not known. A wrong scenario ends as STUCK and says so.
2. **The Classic pass's presses** (Down to the Custom box, confirm, START on Tab). If they are wrong the run ends as STUCK with "the
   Classic (PS2) gate did not come on".
3. **File 2's action byte.** The place an action is stored (+8 in a record) is the upstream port's for File 1; File 2's records share
   their first fields, but this one was not checked.
4. **The stage word** (the scenario number two bytes before the room) is read from a note in `docs/agent-notes-sound2.md`.
5. **The missing-file lines.** The original game may ask for files that are not there as a matter of course. If so, the first run shows
   MISSING everywhere and the lines go in the known list.
