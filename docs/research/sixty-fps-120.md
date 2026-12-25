# 120 frames a second and more: what exists, what it would take

Written 2026-12-25 (branch oo-sound). Nothing in the code changed for this note: the extension that looked small is not (see "Why
not just more halfway pictures"). Read `docs/research/sixty-fps.md` first; this note only adds what 120 needs.

## What exists today: two layers

1. **The game's pictures (the "Frame rate: 60" row, `src/sixty_fps.cpp`).** The game's logic runs 30 steps a second and shows a
   picture every second vertical blank (the flip interval is 1: `flPS2State.swapWait`). With 60 on, each step draws two pictures with
   the game's own draw phase: first one with every skeleton's bones, the room's objects and the camera put halfway between last step
   and this one (`SixtyFps::Halfway`, `src/sixty_fps_blend.cpp`), shown at the first blank; then the step's own, shown at the second
   (the game's own flip time). So 60 real pictures a second, 30 real steps. Both games have a layout (`src/file1.cpp`,
   `src/file2.cpp`).
2. **The window's in-between frames (Display tab, `in_between`, `ps2-native-runtime/runtime/src/interpolate_shaders.h`,
   `display.cpp` `InBetweenActive`).** When the display refreshes at least 1.8 times faster than the game's pictures come (the picture
   gap is measured, smoothed), the window shows a frame at each refresh between the picture before and the newest, made by a block
   search of the motion between them (8 by 8 blocks, 12 pixels' reach). Its phase is the time since the newest picture over the picture
   gap, so it makes as many frames as the display has refreshes: a 120 Hz display with the game at 30 pictures gets 3 in-between
   frames a picture, with 60 pictures it gets 1; 144 Hz and 60 gets 1.4 on average. It never runs headless (it needs a window).

So **120 frames a second shown is already possible**: Frame rate 60 plus In-between frames on, on a 120 Hz display (60 real, 60 made
by the window). The window's frames are an estimate from two pictures, not new drawing: fast, thin or newly uncovered things
show errors. `docs/agent-notes-display2.md` records that the OpenGL window's shaders and the in-between frames have never run in a game
window (only the Metal shaders on test pictures); that is still true, and headless runs cannot change it.

## Why not just more halfway pictures (3 or 4 a step)

Looked at as the obvious small extension: `Halfway()` is fixed at 0.5, so a phase argument is a few lines. The rest is not small:

- **A step has two blanks and pictures are shown only at blanks.** The runtime's blank is 59.94 Hz (`kernel.cpp` `g_vblankRate`); the flip
  that shows a picture is made by the vblank handler (`flPS2VSyncCallback`), and `ShowHalfway` already uses both blanks of the step
  (halfway at the first, the step's at the second: `flipInterval` 0 then 1). A third and fourth picture have no blank to be shown at.
- **Raising the blank rate is not an option.** Everything of the game's that counts time counts blanks: the step's pacing, the ADX
  sound service (`service_adx_vblank` runs each blank), the IOP's alarms, the game's frame counter. A 120 Hz blank with a flip
  interval of 3 would keep the logic at 30 steps, but every other count of blanks (sound, timers read from the vcount, the lockstep
  replays and their scripts, which are in blanks) would double. Each would have to be found and halved, the approach the 60 fps note
  rejected (B).
- **So extra pictures must reach the window without a flip**: the runtime would take the picture the game just drew (the GS's frame
  buffer after the kick) and hand it to the presenter as a picture of its own, with the time it belongs to, while the GS's own
  display circuits keep flipping at the blanks. That is new runtime work: the render thread's "shown picture" is today made at the
  flip (three slots in `display.cpp`), `--fps`, the picture gap and the in-between phase assume one picture per flip, and the GS recorder
  and replays are by blank.
- **The drawing's cost multiplies.** Every picture costs a whole draw phase: the EE's work, VU1 (27 programs) and the GS. Measured for 60
  (docs/research/sixty-fps.md): the bar's VU1 thread went 265 to 526 ms a second and the render thread 164-183 to 320; the note
  estimates a base M1 at about 85 % of a core for VU1 alone, and the zoo with zombies (File 2's heaviest) as not fitting. 120 would
  need twice that again. The window's own in-between frames cost a few GPU passes a frame and no VU1 or EE time, which is why they are
  the cheaper way to 120 or 144 on this hardware.

## What in the code assumes 30 steps a second

Checked by search (`grep` for 30, 1/30, 59.94, 60 in `src/`):

| Where | What it assumes | At more pictures a second |
|---|---|---|
| The game's own logic, all of it | One step is 2 blanks: motion plays 2 motion frames a step, timers and AI and physics count steps, `vcount` | Untouched while the logic stays 30 steps; this is what makes 60 safe |
| `src/modern_camera.cpp` 97, 281, 293 | `dt` starts at 1/30 s and is then measured from the game's frame counter; two fixed 1/30 s steps (the follow lag, the boom) | Right while the camera runs once a step, as it does (in the step's logic); its output is what the halfway pictures put halfway |
| `src/modern_camera_rig.cpp` 31 | A per-frame ease converted with `dt * 60` | Right for any `dt` |
| `src/first_person.cpp` 105, 527 | `VblankSeconds` = 1/59.94 turns its `dt` into seconds for the stick's turning | Per blank, so unchanged by halfway pictures (they add no blank); not re-read for what `dt` counts |
| `src/partner_ai_telemetry.cpp` 12, 57; `src/run_timer.cpp`; `src/stats.cpp` | Game steps / 30 | Right: they count steps |
| `src/sixty_fps.cpp` `ShowHalfway` | Exactly one extra picture, held one blank (flip interval 0 then 1) | This is the limit above |
| `display.cpp` picture gap starts at 1/30 | The in-between phase's timing | Measured and smoothed, so adapts |
| Particles, blood, sprites, muzzle flashes, the 2D | Drawn where they are at the step in both pictures | They would stay at 30 a second whatever the count: the known issue of 60, worse the higher it goes |

## What 120 real pictures would need, in the order to do it

1. **Look at what exists first (the owner, by eye).** Frame rate 60 with In-between frames on, on a 120 Hz Mac display. If it is
   good enough, 120 is done at no code cost; if it shows errors, they say what the real pictures must fix. Not possible headless.
2. **A phase for the blend.** `Halfway(before, now, out)` gets a fraction t (0.5 today) in `src/sixty_fps_blend.cpp`, tested in
   `tests/sixty_fps_blend_test.cpp` (the jump and 120-degree rules scale with t). Pure arithmetic, no disc; do it only with step 3.
3. **A runtime call that shows a picture without a flip** (the new work above), with the picture's time, so the window shows N pictures
   in a step's 33 ms and the in-between frames fill what is left up to the refresh rate. The picture gap, `--fps` and the lockstep
   replays' hashes need a rule for pictures that are not flips.
4. **`DrawPhase` draws N-1 extra pictures a step** at t = k/N, each costing a draw phase, skipping the late ones exactly as now
   (`vblanksSinceFrame != 0`), and **a cost cap**: more pictures only while the step's logic and the pictures before it left time;
   otherwise fall back to fewer (and to the window's in-between frames).
5. **Move the 30-a-second particles and 2D** onto the same phase (each effect keeps last step's position, as the skeletons do). Without
   it the higher rate shows them stepping.
6. **File 2 seen running** (its layout is File 1's by name, not yet seen: `docs/research/sixty-fps.md`).

## Risks

- **Physics and animation.** Not touched while the logic stays at 30 steps. A real 60 or 120 step logic is the rejected approach (B):
  every per-step quantity (speed, timer, animation frame, AI decision, random draw) would have to be found and scaled, and every miss
  is a speed change or a different game. Not recommended.
- **Online.** The game's online play sends and reads state by game step, and the other players (including real PS2s and every game version)
  run 30 steps. Halfway pictures draw nothing the logic reads (docs/research/sixty-fps.md measured this byte for byte), so they leave
  the traffic as it is. A faster logic would break cross-play with the PS2 and the original servers' timing. How the game's own online
  code orders its state was not re-read for this note; the claim is from the 30-step logic staying as it is.
- **Replays and tests.** `tests/replay/*.txt`, the hashes and the lockstep timer are all in blanks: any change to the blank rate would
  invalidate them. Extra pictures that are not flips keep them valid.
- **Cost.** VU1 and the render thread double per extra picture (above); a base M1 will not hold 60 real pictures in the heavy scenes,
  let alone 120. The adaptive fall-back in step 4 is not optional.
- **Latency.** None added: the pad is read once a step and no extra picture reads it; more pictures do not make input quicker either.
- **The window's in-between frames** are guesses from two pictures: artifacts on fast motion, and a picture's latency of one picture's
  time (the older picture is shown while the newest is held).

## Decision

No code change on this branch. The first step costs nothing and tells what to do next (step 1, by eye). The rest is runtime work in
the presenter and the render thread (step 3), not an extension of `sixty_fps.cpp`.

## Measured on this branch (2026-12-25)

The existing 60 mode, both games, headless in lockstep (`--replay` with `--fps`, the Display tab's Frame rate at 30 and at 60, the
runtime's `--fps` line counting pictures shown and vertical blanks each second; `tests/replay/file1_bar.txt` and `file2_zoo.txt`):

| Game | Frame rate 30 | Frame rate 60 |
|---|---|---|
| File 1, the bar, in play | 0.498 pictures a blank | 0.95-0.97 |
| File 2, the zoo, in play | 0.50 | 0.97-0.98 |

So the mode shows a picture at nearly every blank in File 2 too (it was only read from the decompilation before). It reaches 1.0 only
while the logic keeps within its blank (a late step gets no halfway picture, by design).

Not established: that File 2's 60 mode leaves the game step for step as it was. The game's frame counter and camera block are the same
in both modes for the first 630 steps of the zoo replay (before the replay's first stick input); after the input starts they differ.
Shifting the 30 mode's input script by -2, -1, +1 and +2 blanks did not bring them back, and hashing the first player's record at
each blank gave more distinct states at 60 (2,418 against 1,292), which is expected if a blank can land inside the halfway draw (its
matrices are put halfway and then back) and so says nothing either way. A fair comparison hashes at one fixed point of the step (the
frame's end hook), not at blanks; that is the first thing to do before File 2's mode is called verified.
