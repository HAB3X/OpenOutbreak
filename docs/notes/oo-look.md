# Leon and Classic, photo mode, the Look row and subtitles (24 December 2026)

Branch `oo-look`, on top of `openoutbreak-one` (13a47da). Everything here is built (both games) and unit-tested. **Nothing was run in
a game**, so each part lists what a run still has to show. Two ctest entries start a game binary for a moment (`controls_check`,
`ui_text_check`) and were left out for that reason; the other 41 pass.

## 0. Leon and Classic (PS2)

Leon is this port's own character, so he cannot be played as the untouched game.

- While he is the character picked, the **Classic (PS2)** row is not on the rules page. Its heading and the rows under it stay.
- A START from that page cannot set the gate for him, even if the row still holds On from an earlier scenario with another
  character (the row is saved, so this case is real). The player's On is kept and is back when another character is picked.
- Backstop: Leon's three hooks that act in play (his motions, his voice, his name label) stand aside whenever the gate is on.

How: `Mods::ClassicNotOfferedWith` (src/original.h) takes "is the picked character one of ours"; File 1 gives it `Leon::Chosen`
(the setup block the select filled is his). Test: ctest `original` (it fails with the check taken out of `ClassicChosen`).

Needs a run: pick Leon, open Custom: no Classic (PS2) row. Pick Kevin: the row is there as left.

## 1. Photo mode (item 5)

**Where:** pause settings, Comfort tab, last heading "Photo mode": the row *Photo mode camera speed* (Slow, Normal, Fast) and the
button *Start photo mode*. Both are on the page only in a single-play scenario's pause menu, and never in a Classic (PS2) scenario.

**What it does:** the pause menu closes, the game stops, and the camera flies free from where the game's camera was. Keys, mouse
and gamepad all work; the keys are rows of the Controls tab under "Keys: photo mode" (docs/controls.md has the table). Two short
lines at the bottom, in the game's font, say which key does what, using the player's own bindings. Take picture hides everything
drawn over the picture, saves a PNG to `Pictures/OpenOutbreak`, and says so. Hide text leaves the lines, this port's extras and
the game's subtitles out until pressed again.

**How it is built** (nothing is a second copy of something else):

| Part | Reuses |
|---|---|
| The game stops | the status screen's pause (`comfort_pause.cpp`): the room's script, the players' and the enemies' updates and the clock |
| The camera | the Modern camera's `Hold`, as an RE4 object's own camera uses it (the room's nearest camera is borrowed for what is drawn) |
| The camera's geometry | `src/photo_camera.h`, pure, ctest `photo_camera` |
| The picture | the runtime's `ps2_screenshot`, into the screenshot key's folder (`Comfort::NewPicturePath`; a second picture in one second no longer replaces the first) |
| The keys | a fifth controls mode, "Photo mode" (`src/controls.cpp`); the game is given a still pad meanwhile |

New in the runtime: `ps2_read_sticks` (the sticks as the player pushes them while the pad is held from the game), and an action's
`description` and `visible` (a button can have a description line and be off its page, as a setting can).

Tests: ctest `photo` drives it frame by frame with the game stood in for (offered where it should be, starts only once play is
back, moves, zooms, takes one picture with everything hidden, hides text, leaves, ends by itself if play goes away, gives up if
the game never returns to play). It fails with the gate check or the held-key check taken out.

Needs a run (the important ones first):

1. That closing the pause settings from the button puts the game back in play (the log says `photo: on`; if it says `photo: not
   started`, the pause's own list is still up and the button must close that too).
2. That the room and the characters are still drawn while stopped, and what still moves. Effects, doors, items and the scenario's
   NPCs are not stopped by the status screen's pause, so they may move.
3. What of the game's own 2D is still in the picture. Outbreak has no fixed HUD; the subtitles are hidden, the virus meter's popup,
   item prompts and the event timer are not (each is a draw callback of the game's: `DrawCb_ResetAndRun`, File 1 0x1AED60).
4. The camera outside the room's own camera positions: parts of a room that no nearby fixed camera shows may be missing.
5. Mouse look and the wheel in the window, and a real gamepad.

Left: a tilt (roll), depth of field, filters, and stopping the things in 2 that still move.

## 2. The Look row (item 3)

**Where:** Display tab, first row under Quality: **Look**: Original (PS2), Cleaned, Modern.

| Look | Render resolution | Anti-aliasing | Texture filtering | Texture upscale | Brightness, Gamma |
|---|---|---|---|---|---|
| Original (PS2) | 1x | Off | Original | Off | left as the player set them |
| Cleaned | the default (4x on Metal) | Off | Original | Off | left as the player set them |
| Modern | the default | SMAA | Trilinear | 2x | left as the player set them |

- **Cleaned is exactly today's defaults**, so nobody's picture changes because the row exists, and the row shows no changed mark.
- The row keeps no value of its own. It reads the rows; change one afterwards and it reads **Custom**. Stepping from Custom goes to
  a look; no step lands on Custom.
- Decisions made here, for the lead to confirm: Modern does not use Auto resolution (not yet seen in play); brightness and gamma are
  not part of a look (changed 24 December on the lead's word: picking a look leaves both as the player set them, and changing
  either does not make the row read Custom);
  the game's own Console brightness is left alone (it lives in the game's save).
- The row is on the page only with a graphics-card renderer, as the rows it sets are. It is a Display row, so the Original gate
  leaves it alone (the gate keeps the window and resolution).

Code: `ps2-native-runtime/runtime/src/ui/look.h` (pure) and `LookRow` in `menus.cpp`. Test: ctest `look`.

Needs a run: each look chosen in the pause settings, the picture seen to change, graphics.txt holding the rows after.

## 3. Subtitles (item 8)

### The dark box

**What was wrong (a hypothesis, from the code and the 9 December finding "subtitles show with NO box"):** the box was drawn inside the
game's subtitle function. The game loses solid boxes asked for at the wrong moment of its frame (src/hud.h records the same for
the lobby), while its text is queued and survives. **The change:** the subtitle function now only notes what it showed; the box is
drawn at the frame's end with the other extras, where boxes are known to appear under the font's text. Test: ctest
`comfort_subtitle` (one check is that no box is ever drawn from inside the game's function).

Needs a run: Comfort > Dark box behind subtitles = Dark, File 1's opening cutscene and a spoken line in play, both games. If
there is still no box in a cutscene, the frame-end draws do not run there and the next place to look is `Hud::Frame`.

### Lines with no subtitle

Read from both discs with the new `tools/subtitle_audit.py` (it reads the disc; no game is run):

| | Messages | With words | Marks only ("...", "!?") | Empty |
|---|---|---|---|---|
| File 1 speech (spm) | 79,032 | 78,914 | 118 | 0 |
| File 1 cutscenes (dm) | 636 | 548 | 0 | 88 |
| File 2 speech (spm) | 205,259 | 204,679 | 580 | 0 |
| File 2 cutscenes (dm) | 2,333 | 1,643 | 0 | 690 |

- **Every spoken line has text in the game's data**, and the game's own speech code gives each line its text when it starts
  (`Talk_StartSpeech` in the decompilation). So there is no spoken line whose words exist but are not shown: nothing to add.
- **What has no text, so no subtitle can be made without inventing one:**
  - the empty cutscene messages: File 1 dm001 70, dm002 6, dm041 12; File 2 dm006 43, dm010 54, dm015 60, dm026 4, dm040 89, and
    in r020 dm001 172, dm002 6, dm041 12 (r020 also holds copies of dm006, dm010, dm015, dm026, dm040 with the same counts).
    `python3 tools/subtitle_audit.py file1 --list` prints each by file and number;
  - the marks-only speech lines (gasps and pauses; the game shows the marks);
  - the movies (the opening and endings are video files with their sound; the 46 epilogue lines are text and are shown);
  - grunts, screams and enemy sounds, which are not messages at all.
- Not checked: whether a voice plays with each empty cutscene message (many are likely unused slots). That link is in the speech
  tables (`sp*.bin`), which no tool reads yet.

Needs a run: one voiced cutscene per scenario watched for a line that is heard and not shown; the ad-libs with the game's own
"speaker display" option on.

## Found on the way (not changed)

`src/comfort_world.cpp`'s `ReadCamera` takes the game's field of view as radians (it refuses anything outside 0.01 to 3.0), but the
value at that address is degrees (the Modern camera reads and writes it as degrees: `fovDeg`, File 1 0x306380). So `ReadCamera`
answers false for any real camera, and the enemy health bars, damage numbers and aim dot never draw. This matches the 9 December
finding "no bar drawn over any enemy". The fix is to convert degrees to radians there; it needs a run to confirm.

## Pictures

`~/Documents/OpenOutbreak-review/look-row-and-photo-mode/` (two layout previews drawn without a game from a hand-edited copy of
the 9 December row list; real pictures need a run).
