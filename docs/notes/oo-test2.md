# oo-test2: the first full playthrough run, what it found and what was fixed (24 and 25 December 2026)

Branch `oo-test2`, on top of `openoutbreak-one` 0b534e3. The games were run (no window, no sound, one at a time).

The first full run (`~/Documents/OpenOutbreak-review/playtest/full-2026-12-24/report.md`) gave 44 runs: 28 PASS, 1 HANG, 10 STUCK,
5 FORCED. One of those was a fault of the port. The rest were faults of the test tool. Each is below, then the second full run.

## 1. The HANG: a real fault of the port, fixed

**What happened.** File 2's End of the Road (scenario 6) stood still for about 30 seconds as its opening ended. The same stop is in
the plain run, the Classic run and the forced run of that scenario, so the Classic gate has nothing to do with it. The plain run
passed only because the stop fell between two of its looks.

**Why.** The opening is very heavy to draw: about 460 separate drawing passes a picture, where other scenes need one or two. The GPU
managed 12 to 25 pictures a second. The game's thread is meant to stay at most two pictures ahead of the drawing, but that rule only
held when the game's thread took the vertical blank itself. A game that sleeps until each blank (this one does) has its blanks
taken by the timer thread, which may not wait, so its picture was dropped and nothing held the game back. The game kept sending 30
frames of drawing a second, the pile grew to half a minute, and the first thing that needed the drawing up to date waited for all
of it.

**Proof.** With the drawing on the game's own thread (`PS2_RENDER_THREAD=0`) the same run has no stop. With the fix it has none
either: the game's thread never idles, and the scene plays at the speed the GPU allows.

**The fix** (`ps2-native-runtime/runtime/src/render_pace.h`, used by `kernel.cpp` and `render.cpp`). A blank taken while the game
sleeps leaves a wait owed when its picture had to be dropped. The game's thread makes that wait at its next poll point, until the
render thread has room for the next picture. A slow scene now plays slowly and does not stop. `tests/render_pace_test.cpp` (ctest
`render_pace`) checks the rule and plays a small model of it: without the wait the drawing piles up for as long as the scene lasts,
with it the game stays at most four frames ahead.

**Still open.** Why that opening needs 460 passes a picture is a question for the renderer (`TWIN_HW_STATS=1` shows it: "compute 462,
render (with depth) 464, draw 708" a picture, against "compute 0.5, render 1" in the room afterwards). Until that is looked at, the
opening of End of the Road plays at about half speed on this Mac.

## 2. The STUCK runs: the menu presses, fixed

**File 1's scenarios 2, 28 and 35 came up as 41.** The tool switched "Unlock everything" on and pressed Right on the scenario select.
The select's code (the decompilation's `run_scenario_step`) shows two things the guess had wrong. The wheel is not in story order:
it is Outbreak, Hellfire, The Hive, Below Freezing Point, Decisions Decisions. And once the last scenario is open and unplayed the
cursor starts on it, where Right does nothing. So every run got Decisions, Decisions (41).

The tool now does for both games what it did for File 2: it confirms the select on the scenario a new card offers, then stores the
wanted scenario where the select stores its choice. That is two bytes of the record a new game is set up from: the scenario's number
and its place on the wheel (the place decides the partners). Nothing is unlocked, so a run changes no setting.

**The Classic pass did not switch the gate on in File 1.** File 1 has one screen fewer than File 2 between the title and the
difficulty box, so the tool's last press before the box had already confirmed Normal and started the game. The presses are now
listed for each game screen by screen (a picture after each press was looked at), and the Classic pass leaves from the difficulty
box in both games.

## 3. The FORCED runs: the tool forced actions that cannot be started bare

Of the five, three were the menu fault above (File 1's 2, 28, 35) and one was the HANG (File 2's 6). One was a stop caused by a
forced action: File 1, Outbreak, "call to 00000000".

**Why.** The player's table of actions has 226 routines, the same numbers in both games, and none is missing. But some carry on
from what the game sets up before it starts them. Action 0x17 is "walk to the door's spot and go through". Forced with no door, it
asked for a room change with no room named, the game changed room on what was left in memory, and the room's script then ran an
instruction that has no routine. The original game would do the same with that value stored: it is not a fault of the port.

**The fix.** The forced list leaves out the eleven of the first 32 that need something set up, and says so in the run: a door
(0x17, 0x18, 0x1B, 0x1D), a lift (0x0F, 0x10), an item to pick up (0x16, 0x1A), a spot to walk to (0x12, 0x13, 0x14). A number past
the table's 226 is refused.

**Enemies are no longer forced.** The tool stored the player's numbers in every enemy's record too. An enemy type reads tables of its
own, each of another length, so most of those numbers named no routine of that type and read whatever lay after its table. That the
runs passed was luck. Forcing enemies properly needs each type's own table lengths from the decompilation: left for later.

## 4. The tours: every room a door leads to

A tour used to put the player in each door in turn. Locked doors did not open, so it saw 1 to 23 rooms of a scenario.

A door, when the player goes through, stores three things: the room it leads to, the door to arrive at there, and a request the
game answers in its playing phase (the decompilation's `door_zones.c` and `GamePhase_Playing`). The tool now stores the same three
and the game does the rest with its own code: fade out, load, put the player at the door. No door needs a key. The tool asks only
when the player could use a door (in the playing phase, standing or moving), because a scripted scene does not answer.

`all` gives a tour that the game ended in a further run (`-part2`, ...) that leaves out the rooms already seen and the one it ended
in, so one stop does not cost the rest of the rooms.

A room reached this way may be one the story has not opened yet. A fault seen only there needs a person's look before it is called
a bug.

**Rooms the game cannot be in.** The first such tour of End of the Road stopped the game on the way into room 67 ("call to
27bdffe8: no code there", in the room script's interpreter). On entering a room the game starts the player's script thread from
that room's table in the scenario's offline script (`Script_RunOwnRoomThread`, the decompilation's `gPartnerRooms`). Read from the
game in play, End of the Road's offline script has tables for 45 rooms and none for rooms 24 and 67 to 73, whose files are on the
disc all the same. Entering one runs a script from address 0. The same end as section 3's forced door, and for the same reason:
a room change to a room the script has nothing for. No door leads a player there offline, so this is not a fault of the port. The
tour now asks the game's own table before each jump, leaves such rooms out and lists them.

## 5. Found on the way

- **Training Ground cannot be played as Classic (PS2).** File 2's Training Ground starts from the second partner's confirm and shows
  no difficulty box. The Custom page, where the Classic row takes effect, hangs under that box, so neither the tool nor a player can
  switch the gate on for it. (The first full run "passed" this because it left Wild Things' place in the boot record, which made the
  game show a box the real Training Ground never has.) The Classic run of Training Ground is left out of the lists with that reason.
  The lead decides whether Training Ground needs another way to the row.
- **A pause menu left up.** A press lost during a room change left the pause menu open, and the tool's way out of a screen pressed
  only Tab, the status screen's key. It now presses Tab and Escape in turn.

## The second full run

`~/Documents/OpenOutbreak-review/playtest/full-2026-12-25/report.md`: **43 runs, 43 PASS** (the list is 43 now: Training Ground's
Classic run is out). Each run's pictures are in `<run>/sheet.png` beside the report.

| Scenario | Tour: rooms seen | Play | Classic | Forced (21 actions) |
|---|---|---|---|---|
| File 1, 1 Outbreak | PASS, 17 of 24 | PASS | PASS | PASS |
| File 1, 2 Below Freezing Point | PASS, 24 of 24 | PASS | PASS | PASS |
| File 1, 28 The Hive | PASS, 25 of 26 | PASS | PASS | PASS |
| File 1, 35 Hellfire | PASS, 20 of 25 | PASS | PASS | PASS |
| File 1, 41 Decisions, Decisions | PASS, 48 of 54 | PASS | PASS | PASS |
| File 2, 20 Training Ground | PASS, 6 of 6 | PASS | none (no difficulty box) | PASS |
| File 2, 40 Wild Things | PASS, 19 of 20 | PASS | PASS | PASS |
| File 2, 10 Underbelly | PASS, 21 of 28 | PASS | PASS | PASS |
| File 2, 26 Flashback | PASS, 20 of 28 | PASS | PASS | PASS |
| File 2, 15 Desperate Times | PASS, 20 of 21 | PASS | PASS | PASS |
| File 2, 6 End of the Road | PASS, 37 of 53 | PASS | PASS | PASS |

The tours saw 257 of the 309 rooms on the two discs (the first run: 59). The 52 not seen are listed in the report by scenario:
47 that no door leads to (rooms entered by a fall, a lift or a cutscene) and End of the Road's 67 to 71, which its offline script has
nothing for. `playtest.py missed DIR` writes a run that starts in each; that works for the scenarios with opening records (seven of
the eleven).

Two things to know about this run. Forty of its runs were made with the tool one commit before the last; the three small changes
after that (Training Ground's presses, when the offline script is asked, the pause menu) touch only the two tours that were run
again (Desperate Times, End of the Road) and Training Ground. And a tour's picture of a room is taken as the player arrives, with
the camera on the door, so many are dark.

## Checks

`python3 tests/test_playtest.py` (53 checks) and `ctest -R 'render_pace|playtest_tools'` pass. Both games build.

## Left to do

1. The renderer: why End of the Road's opening needs about 460 passes a picture (section 1).
2. The 47 rooms no door leads to: a jump that arrives as the game's exits do (a fall, a lift), or a start patch for the four
   scenarios without opening records.
3. Forced actions for enemies, from each type's own tables; and the player's actions past 0x1F (the table has 226).
4. Training Ground and Classic (section 5): the lead's decision.
5. A tour's pictures at the end of each room's stay, not on arrival.
