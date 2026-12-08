# File 3 feasibility: can one game hold every map and character of File 1 and File 2?

Started 2026-12-09 on branch `file3-feasibility`. Every number below was measured by a command in this worktree this session unless a line says
otherwise. "Seen working" means seen in a real headless run of the game with a picture or a log line. The earlier plans (file3 project plan,
technical roadmap, cut-content notes) are not repeated; this document tests their guesses.

## 1. The short answer (updated as findings come in)

**Feasible, after a defined amount of work. Nothing found makes it impossible.** In File 2's real program, headless and muted, File 1's bar room walks, File 1's
whole first scenario (1 860 files, 60 rooms) loads and a door between two of its rooms works, and 3 of the other 4 File 1 scenarios show their rooms. File 1's own scenario
event script crashes File 2's program (op handlers differ), no File 1 enemy was created, and File 2's program never reads File 1's map, document and item text files.
Base: File 2's program extended. Slice (one File 1 map and one File 2 map selectable in one game): 28 to 46 agent-days, widest uncertainty in the text and menu work.
Details: section 7; what the owner must decide: section 8; what was not checked: section 9.

## 2. What exists today (measured)

### 2.1 The two programs are one engine at different addresses
- `tools/bh_transplant.py match file1 file2` (this build, 5 seconds): functions that are the same code except for the addresses they hold.
  The executable (`main`): 4198 of 5489. `submain`: 126 of 189. `game` (the overlay with the game's rules): 1986 of 4572. `single`: 211 of 338.
  6184 data addresses map one to one. Strict test: one changed offset in a structure makes a function "different", so these are lower bounds.
- The two games build as two separate programs (`biohazard-file1`, `biohazard-file2`). Their generated code uses the same function names
  (`game_005cfc50` exists in both), so they cannot simply be linked into one program. Each overlay sits at a different address in each game
  (File 1's `single` overlay at 0x820000, File 2's at 0x7D2000). One program that runs both is not a realistic route.

### 2.2 The port's own code is already mostly shared
Counted from `CMakeLists.txt`: of File 1's 99 source files (32 443 lines) 80 files (24 713 lines, 76 percent) also build into File 2.
File 1 only: 19 files, 7 730 lines (the RE4 pack glue, Leon, the File 2 enemy transplant, `file1.cpp`). File 2 only: 3 files, 424 lines.
The shared hooks take a per-game `Layout` table of addresses (for example `NativeSettings::Layout`, `SixtyFps::Layout` in `src/file2.cpp`), so a hook
is written once and each game fills in its own addresses.

### 2.3 Tools that already move data between the games
`tools/bh_transplant.py` carries File 2's enemy AI (8 kinds, 98 functions, 40 292 bytes) into File 1 at build time. The build log line is
"Carrying File 2's enemy AI into File 1". `tools/bh_studio_build.py` (`compose`) and `tools/bh_vdisc.py` rebuild the disc with members of any size.
`tools/bh_model.py` already imports an object with its pictures from any scenario of either game.

## 3. The two games' data (measured)

- File 1's scenarios are numbers 1, 2, 28, 35, 41; File 2's are 6, 10, 15, 20, 26, 40. No number is shared, and a scenario is one archive
  (`r001.afs`, with `r001_h.bin` beside it) in `NETBIO00.DAT`. So both games' scenario archives can lie side by side in one disc without a clash.
- The playable characters are the same eight (PL00 to PL07) in both games. Their costume models (`Pnn_cc.NBD`) are byte for byte the same in 16 of the 19
  names both games have (P01_01, P06_01 and P07_02 differ a little; File 2 adds costumes 02 to 04: 10 more models). The two games' enemy and NPC models share names but differ in bytes (561 of 970 common romdata
  member names differ).
- Script ops: both games' op tables hold about 445 handlers with the same op numbers (File 1's table is at 0x708490, File 2's at 0x74CCE0).
  Of 444 handlers, 348 are the same code apart from addresses and structure offsets; 73 differ in length; 23 differ in other ways. File 1's scripts
  hold 9 179 records; 722 of them (7.9 percent, 25 different ops) use an op whose handler differs in File 2. Its scenario event file `r001.evb` adds two more (0x62, used 12 times, and 0xea).
- Enemy AI: File 1's scenarios use 29 enemy kinds, File 2's use 46. Of the kinds that have AI in a game, 5 are the same code in both, 16 are the
  same kind with changed code, 8 are File 1 only (kinds 9, 10, 17, 26, 27, 37, 38, 52), 25 are File 2 only. File 1 scenarios running in File 2's engine need
  the 8 File 1-only kinds' code; the reverse needs 25.
- Format versions differ in some scenario files: `r0NN.sto` is version 2 in File 1 and 3 in File 2 (72 against 88 bytes, other record layout);
  the `dm*.bin` demo files, the `.npc`, `.rtp` and `.epp` files differ in size and header. Room files (`.rdt`, `w`/`g` collision, `.LIG`, `.FOG`, `.nbd`)
  have the same layout; the only difference found is the ground height rule (File 1's people stand at the triangles' y, File 2's at its negation).
- Enemy tables: File 1 keeps four copies of a room's enemies (one per difficulty); File 2's tables are one copy (docs/research/rdt-format.md).

## 4. Spike 1: a File 1 room in File 2's engine (seen working)

Tool: `tools/bh_cross_room.py` (tests: `tests/test_cross_room.py`, 4 pass), driver `tools/file3_probe.py`.
Command (this session): `bh_cross_room.py file1 0010100 file2 0400300 bar_in_zoo.patch build/english-file2.patch`. It takes File 1's bar (`r0010100`) and lays it
in the slot of File 2's zoo room 3 (`r0400300`): the room file, walls, light, fog, the ground with File 2's height rule, and the model with its 37
pictures brought into scenario 40's archive (pictures 733 to 769) and its picture list renumbered. No code changed.
Result, File 2's program (`build/biohazard-file2`), headless, muted, scale 2, through the menus into Wild Things:
```
in play
start: room_word=0x3 x=8396.0 z=13156.0      (File 1's bar start spot; File 2's own zoo start is x=11912 z=11109)
walking: room_word=0x3 x=8299.6 z=13513.2
end: room_word=0x3 x=8172.3 z=13600.0
```
Pictures: `~/Documents/OpenOutbreak-review/file3-feasibility/spike1_*.jpg` (the bar fully textured with Kevin standing in it, the camera changing
as he walks) against `baseline_f2_zoo_start.jpg`. Not tried in spike 1: doors, enemies, items, the scripts of the room.

## 5. Spike 2: File 1's whole first scenario in File 2's engine (partly seen working)

Tool: `tools/bh_cross_scenario.py`. It renames every member of File 1's `r001.afs` to carry scenario number 40, writes a new archive and list file
(`r040_h.bin`), and lays them in place of File 2's scenario 40 (Wild Things). `--keep PATTERN` keeps File 2's own members of those names.
Four runs, File 2's program, the menus as for Wild Things, headless and muted (the log of each is the game's own `game.log`):

| run | what was File 1's, what File 2's | result |
|---|---|---|
| t2 | all of File 1's scenario 1 | `fatal: call to 007d4370: not a function start of BIN/8.DAT` right after "Play" starts. The game's mode byte (0x4912A0) went to 7, the step that belongs to the network overlay (BIN/9.DAT); the single play overlay (BIN/8.DAT) is in memory. |
| t3 | the same, File 2's own `r040.sto` kept | the same fatal, so the `.sto` format difference (version 2 against 3) is not the cause |
| t4 | the same, File 2's own `r040.sto` and `r040.evb` kept | **in play**: Kevin stands in File 1's toilets (room 3), walks, the game's mode byte is 2 (normal play) 95 seconds later (`start: x=9686 z=13207`, `end: x=9450 z=13350`) |

So the cause is File 1's scenario event script run by File 2's op handlers (see section 3: op 0x62 and others differ). With File 2's own event file, every other
file of File 1's scenario (about 1 860 members: 60 rooms with models, collision, light, fog; 775 pictures; enemy, item, NPC and demo files) loaded and ran
in File 2's engine without a crash. Pictures: `spike2_*.jpg` (File 1's restroom drawn by File 2's program).
What is not seen yet: doors between File 1 rooms (queued), File 1's enemies and items working, File 1's events and cutscenes, the map, document and item text screens
(File 2's program never reads File 1's `map`, `file` and `itmsg` files: see needs-functions.md, group D).

### 5.0 The other four File 1 scenarios (same config as t4, started in each one's first room)

| File 1 scenario | start room | result (headless, File 2's program) |
|---|---|---|
| 28 | 2 | in play: a hospital reception (`start: room_word=0x2 x=5652 z=2935`), the player moves a little (blocked by furniture or a prompt: not checked) |
| 35 | 1 | in play: a railway tunnel with three characters standing on the tracks, walks 340 units |
| 41 | 1 | in play: a barred sewer passage, walks |
| 2 | 27 | **stays on the "NOW LOADING" screen** for the whole run (three pictures 30 seconds apart are the same); no crash, cause not found |

So the data of 4 of the 5 File 1 scenarios shows in File 2's engine with no change to the data but the two files named above; scenario 2's load hangs. Pictures: `spike2_scenario*.jpg`.

### 5.1 Doors and the other direction (seen working)

- **A door between two File 1 rooms in File 2's engine.** Config t4 (File 1's scenario 1, File 2's own `.sto` and `.evb`), then the player stood in room 3's door
  area (the door's centre from `bh_rdt`: x 9370, z 13200; it leads to room 1) with `file3_probe.py --hop 9370,13200`:
  `hop 1 (9370.0, 13200.0): room_word=0x1 x=9225.0 z=13220.7`. The game changed to room 1 (File 1's bar and its hall) and drew it with its camera; a
  Japanese examine prompt ("a variety of condiments are lined up") appeared with Yes and No, so a message from File 1's room data shows in File 2's engine.
  Picture: `spike2_door_toilets_to_bar_hall_in_f2_engine.jpg`.
- **File 2's room in File 1's engine (symmetry check).** `bh_cross_room.py file2 0400300 file1 0010100`: File 2's zoo gate laid in the slot of File 1's bar,
  File 1's program, File 1's scenario 1 (Outbreak), headless: `start: room_word=0x1 x=11912.0 z=11109.0`, walked to `x=11871 z=10800`. Picture:
  `spike3_f2_zoo_gate_in_f1_engine.jpg`. So rooms go both ways; what differs between the games is code, not room data.

## 6. What blocks combining, layer by layer

### 6.1 The executables (a)
- One program that runs both games is not realistic. Both generated code sets use the same names for different addresses (`game_005cfc50` is in both), the
  overlays sit at different addresses (File 1's `single` overlay at 0x820000, File 2's at 0x7D2000), the globals pointer differs (File 1 0x241C70, File 2 0x2510F0)
  and records differ in size (enemy record 0xD90 bytes in File 1, 0xDB0 in File 2: `docs/research/rdt-format.md`).
- So File 3 is one of the two programs extended, with the other game's content converted into its formats and the other game's behaviour added where the
  content needs it. File 2 is the better base (measured): the 8 File 1-only enemy kinds are the only AI File 2 lacks for File 1's scenarios (File 1 as a base would lack
  25 File 2 kinds), its rooms, models and tables load File 1's data without conversion (spike 1, 2), and it is the later engine (more ops, more rooms: 271 against 166).
- The cost of File 2 as the base: the File 1-only parts of the port (19 files, 7 730 lines: the RE4 glue, Leon, the transplant) would have to be ported to File 2's
  layout later. None of it is needed for the slice.

### 6.2 The data (b)
| layer | state | evidence |
|---|---|---|
| rooms: `.rdt`, collision, light, fog, model, pictures | works as it is (ground height rule converted) | spike 1 and 2, both directions |
| scenario pack names, list file, archive | works (renamed; `bh_cross_scenario.py`) | spike 2 |
| characters (PL00 to PL07) and their costumes | the same files in both games (16 of 19 shared names byte-identical) | section 3 |
| enemy and NPC models | same names, different bytes; the packs that hold them load without a crash | no File 1 enemy has been on screen in File 2's engine yet (see 5.2) |
| scenario event file `.evb` (script) | **breaks**: File 1's, run by File 2's handlers, crashes (op 0x62 and others differ) | spike 2, t2 against t4 |
| script ops in rooms | 92 percent of File 1's room-script records use ops whose handler is the same code in File 2; 25 ops (722 records) differ | section 3 |
| `.sto` (character start values) | format version 2 against 3: File 2 refuses File 1's file | loader check; t3 shows it is not the first blocker |
| `.npc`, `.rtp`, `.epp`, `dm*.bin` | headers and sizes differ; not tried one by one | section 3 |
| map, documents, item and door text (`map`, `file`, `itmsg`, `door`, `dlmsg`) | **File 2's program never reads these files**; it has its own `pit_s%03d.dat` | strings of both game overlays (needs-functions.md D) |
| enemy tables | File 1 keeps 4 copies (one per difficulty), File 2 one copy with a mode mask | `rdt-format.md`; not converted yet |
| sound: music, voice, ambience | File 1 has per-scenario ambience (`s01env.afs` and four more, 87 MB) and its own `bgm`/`voice` tables; File 2 has none of those; track numbers mean different tracks | NETBIO01 listing of both discs; jukebox log lines |
| movies | File 1's are in `NETBIO02.DAT` (1.9 GB); File 2 has no such file | disc listing |

### 6.3 The game flow (c)
Not tested. The scenario, character and partner selects and the difficulty screen live in File 2's demo overlay (`BIN/1.DAT`) and read a scenario list I
did not find by data search; they need the decompiled select functions to extend (needs-functions.md). The port already draws its own rules screens on both games
(`src/rules.cpp`, `src/native_settings.cpp`), so a rules menu is not a new kind of work.

### 6.4 Saves and online (d)
- Saves are the game's own memory card image (`port0.ps2`). File 2's save has room for File 2's scenarios and flags only, so File 3 needs its own save layout
  (a decision, below). A File 3 save cannot be a PS2 save.
- Online: the revived servers accept only the Japanese discs and the original rules (`docs/online.md`), so File 3 sessions must use OpenOutbreak's own servers (they exist);
  cross-play with PS2 players is for the unmodified games only.

### 6.5 The port's hooks (e)
76 percent of the port's code (80 of File 1's 99 source files) already builds into both games, driven by per-game `Layout` tables. File 3 on File 2's engine needs those
tables for File 2 only, which exist. Features that exist only for File 1 (RE4 enemies, Leon, weapons) are an extra port job after the slice.

### 5.2 Enemies: not yet working (seen not working)
Config t4 (File 1's scenario 1, File 2's `.sto` and `.evb`), room 3 (File 1's toilets, which has one enemy of kind 59 at (9940, 50, 13212) in each of its four
difficulty copies, `bh_enemies.py`). After 15 seconds in the room, File 2's enemy table (0x403DB0, 0xDB0 bytes a record) was all zeros for slots 0 to 4:
`peek 403db8: 00000000 00000000`, `peek 403de8: 00000000 00000000 00000000` (and the same for the other four slots). No enemy was created. Cause not found; the likely ones are
File 1's four-copy enemy file read where File 2 expects one copy with a mode mask (`rdt-format.md`) and the creation being started by File 1's event script, which
File 2's own `.evb` does not hold. This is why the first slice step needs the enemy-file converter and the script ops (section 7).

## 7. Recommendation

**Feasible, after a defined amount of work; nothing found makes it impossible.** The spikes show the hardest guess in the earlier plans (that File 1's content can run in File 2's
engine at all) is true for rooms, collision, cameras, models, pictures, doors and a whole scenario's pack. What is left is behaviour: scripts, enemies, text, sound and the
menus. All of it is known by name and measured below. "Feasible now" is true for a File 1 room in a File 2 game, not yet for a File 1 scenario you can play to its end.

**Base: File 2's program, extended.** Reasons, each measured: the engine is one family (43 to 76 percent of functions identical by address-free comparison); File 2 lacks the AI
of 8 File 1 enemy kinds where File 1 would lack 25 of File 2's; rooms, models, pictures, collision and doors needed only the height rule converted (spikes 1 and 2); the port's code is 76 percent
shared already. A "new shared program" that holds both engines side by side is not recommended now: it needs the finished decompilation and one data layout schema first;
it can come later by replacing the extended File 2 piece by piece.

**How File 1's behaviour runs inside File 2's program.** A scenario carries a "source game" flag. Its scripts run on that game's op table (File 1's handlers for the 25
ops that differ, carried across with `tools/bh_transplant.py`, which already builds 6 of the 8 File 1 enemy kinds for File 2); its enemies use the transplanted AI;
its text files are read by hooks. Data stays in the source game's format and is read natively; the converters are small: the `.sto` file, the enemy file, the item tables.

### Phases to a playable slice (one File 1 map and one File 2 map selectable in one game)
Estimates are agent-days of one agent working alone on the repo, from what these spikes cost and found; the range is the honest uncertainty. A day here is a working
session, not a calendar day; three agents in parallel is the team limit.

| phase | what | agent-days | exit check |
|---|---|---|---|
| 0 (done) | rooms and a whole scenario's data in File 2's engine; tools; this report | 0 | seen in headless runs |
| 1 | File 1 scenario 1 plays from the start to its first locked door: second op table for File 1's scripts (27 ops: the 25 that its room scripts use and 0x62 and 0xea of its event file), File 1's event file runs; the 8 File 1 enemy kinds carried (6 build today; 2 need data mapping); enemy file converter (4 copies to one with a mask); `.sto`, `.npc`, `.rtp`, `.epp` and demo files checked one by one | 12 to 20 | the bar, toilets and hall with their zombies, doors and the first event, in a scripted run with picture hashes |
| 2 | text and map: File 1's `file`, `itmsg`, `map`, `door`, `dlmsg` files read by hooks into File 2's screens (or converted into `pit` files); sound: per-scenario music and ambience mapping | 8 to 14 | an item's description, a document and the map screen show File 1's text; music matches |
| 3 | game flow: the scenario select lists File 1's 5 and File 2's 6 scenarios, the difficulty and partner screens work for both; both discs read as one (the runtime reads a second disc image so the patch holds no copy of File 1's 4 GB) | 8 to 12 | choose either game's scenario from one menu, play 3 minutes in each |
| 4 | saves (a File 3 layout), rules menu on the combined select, a first online session on OpenOutbreak's servers | 10 to 16 | quit and reload keeps both games' progress; two players in one File 1 room |
| slice total | phases 1 to 3 (what the owner called a slice) | **28 to 46** | |
| the other four File 1 scenarios | each is data checking and fixes once phase 1 to 3 exist | 2 to 4 each | |

How these numbers were made: a room import (phase 0) took one agent session; the script op carry reuses `bh_transplant.py`, which built 6 of 8 enemy kinds without change;
the text, menu and save items are the least known (nobody has decoded the `pit` file or the scenario list), so their ranges are the widest. Treat the slice total as a planning range,
not a promise.

### Risks
1. Script ops: 27 ops differ for File 1's data, plus about 200 undecoded ops in both games (`docs/research/script-ops.md`); the first one that matters for a puzzle may be a deep one. Mitigation: carry File 1's handlers whole.
2. Memory: more kinds' AI code (about 40 KB per kind carried) and bigger packs (File 1's scenario 1 is 104 MB, 1 860 members) in File 2's fixed pools; not measured under load. Mitigation: high-water marks per scenario (the roadmap's spike 7).
3. Behaviour that lives in File 1's game overlay outside scripts and enemy AI (scenario-specific rules in scenarios 2, 28, 35, 41): nothing is known; only scenario 1 was looked at.
4. Translation: the English patches are laid on each game's own archive; combining must apply File 1's patch before the data is moved, or File 1's maps stay Japanese.
5. Decompilation timing: if the decomp's matched functions for File 1's script ops and AI arrive first, carrying machine code is replaced by clean ported code; if not, the machine-code carry is the working route.

## 8. Decisions the owner must make

1. **Base: File 2's program extended** (recommended) or File 1's. File 2 needs the 8 File 1 enemy kinds carried; File 1 would need 25 of File 2's.
2. **Faithful or uniform File 1 scripts.** Faithful (recommended): File 1's scenarios run on File 1's op handlers, so they play as they did. Uniform: convert them to File 2's
   handlers; simpler to maintain, but File 1 puzzles may change.
3. **Both discs needed to play File 3.** The File 3 data is built on the player's machine from both Japanese discs, like the English patch. Confirm that is acceptable (it is the only
   way that keeps disc data out of the repository).
4. **Where the carried code comes from now.** Machine-code carry (`bh_transplant.py`, works today) for the slice, replaced by ported decompiled functions later, or wait for the
   decompiled functions first (needs-functions.md lists them). Recommended: carry now.
5. **Save layout.** A new File 3 save (not readable by a PS2) or keep each game's own cards and run File 3 progress as a separate file.
6. **Online scope for File 3.** OpenOutbreak's own servers only, no PS2 cross-play (the PS2 servers accept the unmodified games only).
7. **Classic modes inside File 3.** The previous decision (a "Classic (PS2)" preset) applies to File 3 as to the others; confirm it holds when the scenarios come from different games.
8. **Slice choice.** Which File 1 map and which File 2 map first. This session's runs make File 1's scenario 1 (the bar) the best known; File 2's Wild Things is the base.

## 9. What was not checked

- Whether any File 1 enemy, item pickup, cutscene, puzzle or event works in File 2's engine (no enemy was created in the one room checked; no item was picked up; no demo was played).
- Which of the ops 0x62, 0xea or 0x155 turns File 1's event file into the crash (the file as a whole is the cause; the op is not pinned).
- Why File 1's scenario 2 hangs on the loading screen.
- The scenario list in File 2's menu (where it lives; whether a File 1 scenario can be added without code), the character, partner and difficulty screens.
- Sound with a real ear (all runs were muted); the music numbers for File 1's rooms mean other tracks in File 2.
- Memory use, frame rate with the larger packs, and the 30 fps budget; one run's frame lines were normal (30 frames a second) but under load from other jobs.
- The English patch on File 1's text in File 2's engine.
- Whether `r0NN.npc`, `.rtp`, `.epp` and the demo (`dm`) files of File 1 work unchanged; they were loaded with the scenario and nothing crashed, but nothing used them visibly.
- The Windows and Linux builds; every run was on this Mac.
- Wall-clock note: the machine clock on this Mac showed about 35 minutes between the first build and the last run, although the jobs queued for game slots (other agents held them); times in this report are run counts, not hours.

## 10. Files made

- `tools/bh_cross_room.py` (a room of one game into another game's room slot), `tools/bh_cross_scenario.py` (a whole scenario, with `--keep` and `--start-room`),
  `tools/file3_probe.py` (the headless driver: menus, door hops, memory peeks, watch addresses), the small change to `compose()` in `tools/bh_studio_build.py` (`archives`),
  `tests/test_cross_room.py` (9 tests; the ground test was seen failing with the conversion removed).
- Pictures and the list of functions for the decompilation side: `~/Documents/OpenOutbreak-review/file3-feasibility/` (note.md, needs-functions.md, 13 pictures).
- No disc data is in the repository (`tools/release_check.py`: nothing of the private decompilation found). The patches the runs used (a few hundred MB, they hold disc bytes) were deleted.
