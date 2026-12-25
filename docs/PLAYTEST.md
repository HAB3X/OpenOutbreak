# The playthrough test

`tools/playtest.py` plays each game with no window and no sound and says whether it held up. It starts a game, goes through the menus into
a scenario, plays with random or scripted input, takes pictures, and ends with one word for the run: PASS, CRASH, HANG, STUCK or MISSING.
Its parts are checked against a stand-in program (`tests/test_playtest.py`), and the full list was run against both games on
24 December 2026 (`docs/notes/oo-test2.md` has the results and what the runs led to).

A run needs one game's disc and nothing of the other game's. `all` skips the game whose disc or program is missing and says so.

## The commands

```sh
SLOT="python3 $HOME/Developer/outbreak-decomp/scratch-search/slot.py -k game -n 3 --"
# every scenario of both games for one minute, normal and Classic: 21 runs, about 1 hour
$SLOT python3 tools/playtest.py all tests/playtest/runlist-quick.tsv --out ~/Documents/OpenOutbreak-review/playtest/quick
# the full list: a tour of the rooms, three minutes of play, the Classic pass and forced actions for each scenario: 43 runs, about 4 hours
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

A run takes about a minute and a half from start to play, then its own length; a tour takes about 17 seconds a room.
`tests/playtest/runlist-rooms.tsv` adds a run that starts in each of the 309 rooms (about 15 hours): use `playtest.py missed DIR`
instead, which lists only the rooms a tour did not see.

Each run leaves a folder with `game.log`, `shots/`, `sheet.png` (its pictures on one page) and `result.json`. `all` writes `report.md`
(the counts, every run that did not pass and why) and `report.tsv`.

## What each verdict means

| Verdict | What happened |
|---|---|
| PASS | The run reached play and lasted its time with none of the below |
| CRASH | The program ended by itself, or its log says `fatal` |
| HANG | The game's frame counter stopped for 20 seconds, the game stopped answering, or the run's time limit ran out |
| STUCK | The menus did not lead into the scenario, another scenario or room came up, a room did not come up when the game was asked to change to it, the Classic gate did not come on, or play did not come back for 90 seconds |
| MISSING | The log names a file the disc does not have |
| FORCED | A forced-action run did not pass. No presses of a player led to the action, so a person has to look before it is called a fault |

Lines the original game also causes can be listed in `tests/playtest/known_log_lines.txt` with the reason; they are then not counted.

A run also stops when the game ends the scenario by itself: the player's character collapsed (health is refilled at each look, but a
hit or a hold between two looks can take all of it), or the scenario was done. The game then shows its results screen, which waits
for the player's OK. That is no fault, so it is not counted: the run's `ended` line says what happened and where, `report.md` lists
it, and `all` goes on with the rest of a tour in a further run, the room it was going to included. Before this, a death showed up as
STUCK, "play did not come back for 90 s" (File 1's Decisions, Decisions tour, 25 December 2026: `docs/notes/oo-test3.md`).

## How it works, and where the method comes from

- **Into a scenario.** The presses go from the title menu to each game's scenario select and confirm the scenario a new memory card
  offers (File 1: Outbreak; File 2: Wild Things). Any other scenario is then stored where the select stores its choice: the scenario's
  number and its place on the select's wheel, two bytes of the record a new game is set up from. Nothing has to be unlocked, so the
  run changes no setting. File 1's wheel is not in story order (Outbreak, Hellfire, The Hive, Below Freezing Point, Decisions,
  Decisions), and with everything unlocked its cursor starts on the last scenario, which is why presses of Right always gave scenario 41.
- **Into a room.** Two ways. `--warp start` builds a small patch from the player's disc that changes the room the scenario's opening
  records name (`tools/bh_studio.py`). `--warp jump` asks the game for its own room change once play has started. Four scenarios
  have no opening records (Outbreak, Decisions Decisions, Underbelly, End of the Road), so they use the jump.
- **The jump.** A door, when the player goes through it, stores the room it leads to, the door to arrive at there, and a request the
  game answers in its playing phase by fading out, loading the room and putting the player at that door. The tool stores the same
  three things. The game does the rest with its own code, so no door needs a key and the player need not stand near one. A scripted
  scene does not answer the request, so the tool waits for the playing phase first. A room reached this way may be one the story has
  not opened yet: a fault seen only there needs a look by a person before it is called a bug.
- **A tour** jumps to every room a door leads to, in number order, and plays in each for a while. A room that does not come up is a
  STUCK line of the run. Two kinds of room are listed with the run and not entered. Rooms no door leads to (reached by a fall, a lift
  or a cutscene): `--room N --warp start` starts in one where the scenario has opening records. And rooms the scenario's offline
  script has no routines for: their files are on the disc, but the game cannot be in one offline (it would run a script from
  address 0), so the tool asks the game's own table before each jump. When the game ends in a room, `all` goes on with the rest of
  the tour in a further run (`-part2`).
- **Random input** comes from a seed, so the same seed presses the same keys. **Scripted input** is a steps file
  (`tests/playtest/steps-example.txt`).
- **Forced actions** store each action number in the player's record: the player's table holds 226 actions, the same numbers in both
  games. Eleven of the first 32 are left out, because they carry on from something the game sets up before it starts them: a door
  (0x17, 0x18, 0x1B, 0x1D), a lift (0x0F, 0x10), an item to pick up (0x16, 0x1A), a spot to walk to (0x12 to 0x14). Forced bare they act
  on whatever was left in the record. The run says which it left out. Enemies are not forced: each enemy type reads tables of its
  own, of other lengths, so the player's numbers mostly name no routine of theirs.
- **The Classic pass** (`--classic`) switches the "Classic (PS2)" row on and starts the scenario from the Custom page of the
  difficulty box (from Normal: Down past Hard and Very Hard to the Custom box, confirm, START), then looks in the log for the line the Original
  gate prints when it comes on. Training Ground has no Classic pass: it starts from the second partner's confirm and shows no
  difficulty box, so its Custom page cannot be reached (by a player either).

The random input mix, the room tour, the forced actions and the picture sheet follow the test scripts of the CC0 upstream PC port
(`tools/dev/session/rnd.py`, `rooms.py`, `force_actions.py`, `sheet.sh`); each place in the code has a `src:` note. Ours is written for
this runtime: it drives the game through the `--control` FIFO, not a debugger.

## What a slow picture looks like

The game's frame counter standing still for 20 seconds is a HANG. One such stop was real: File 2's End of the Road draws its opening so
heavily that the GPU fell behind, the game ran half a minute ahead of what was drawn, and then stood still while the drawing caught up.
The runtime now keeps the game in step with the drawing (`ps2-native-runtime/runtime/src/render_pace.h`), so a slow scene plays slowly
and does not stop.
