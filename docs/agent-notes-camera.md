# Camera agent's log (branch camera, worktree ~/Documents/bh-camera)

Scope (owner, 2026-12-08, the group split in two): this agent has items 92 and 120 (the third-person camera rebuilt from the decomp, the Camera
tab's settings, removing the old adapted code of `src/modern_camera*`); camera2 has first person (93, 121), 4, 5, 13 and free aiming. The
`ModernCamera::Game` API that `src/first_person.cpp` uses (layout, SetNearFar, PlayerRecord, WriteCamera, SetFov, RestoreCutCamera,
RestoreArtwork, KeepArtwork, NearValue) stays as it is.

## Log

* 18:25 claimed. `camera` branch existed (old, merged); reset to openoutbreak-launcher. Built both games; `tools/camera_check.py` plays a game headless
  into play with a view and a script of steps, pictures at 4x. Baseline pictures of the old Modern camera in J's Bar: /tmp/cam-runs/base-f1-modern.
* Read the decomp (see docs/research/camera-decomp.md). Findings: the "near value" the old code wrote (0x306374) is the camera's look
  distance; the near plane is 0x30637C. The game has its own segment-against-collision test, used now for the boom's walls.
* New design: the three cut handlers and the follow task run the game's function and then the camera is written back over the block (was:
  handlers skipped or their writes undone, the camera written at the frame's end). Walls: the game's own test through `ps2_call`.
  Sticks and L3/R3 are read from the character's controls after the button mapper.
* New files written from the decomp's structures: `src/modern_camera_rig.*` (geometry, new tests), `src/modern_camera.cpp` (driver).
  I had read the old driver's glue for the first person and the Studio mailbox (their addresses and the F7 switch) before writing the new one,
  and the old Game class's address table; the camera logic itself is new.

* 20:00 (File 2 and File 1 runs, headless, 4x): the new Modern camera works in both games: behind the character over her right shoulder, the
  mouse turning it, W and S walking relative to it, the walls (the game's test) holding the boom in the zoo's street, shoulder swap, recenter, Alt
  view (L3/R3 read from the character's controls after the mapper), the gun's elevation following the pitch while she aims (File 2: elevation
  -16.5 degrees for 16.5 degrees looking down, as written). A key press the test harness sends is several taps (so one X tap swapped the shoulder
  three times: the harness, not the camera). First person works through the same hooks (File 1 seen).
* Seen and fixed: with a free camera the eye could go under the floor looking up from behind her (kept 25 units above her feet).
* The near plane of the camera block is +0x5C, not +0x54 (the look distance): `Layout::nearValue` now points at the real near plane
  (File 1 0x30637C, File 2 0x31358C). First person sets it to 10 (`NearInEyes`), which now takes effect; camera2 should look at that.
* b2985df (ui_preview) could not be cherry-picked: it needs b84bea1 before it (native_settings.cpp conflicts). The Camera tab has no new rows
  (30 rows as before), pictures of it come from the game's own settings screen.

## State at the end (camera group, items 92 and 120)
* Done and seen in both games: the new Modern camera (rig, driver, walls by the game's own test, the room's parts), the hooks first person uses,
  the Camera tab (30 rows, none added; the View row's text now fits). Pictures: ~/Documents/OpenOutbreak-review/third-person-camera (WAITING FOR REVIEW).
* Not checked in play: doors and item use (the follow task's hook), stairs, network play, the Studio mailbox, File 1's Camera tab picture (File 2's taken).
* Credits: `modern_camera_config.cpp/.h` still say "Adapted from REO-ModernCam": the rows' defaults and value lists are ModernCam's. The other
  camera files carry no credit now. `first_person.cpp`, `cheats.*`, `restroom_mirrors.h` are camera2's and the cheats group's; CREDITS.md,
  README.md and LICENSE keep their lines for those.
* For camera2: `Game::SetNearFar` / `NearValue` now touch the real near plane (first person's 10 takes effect now); `KeepArtwork` shows the
  parts of the nearest cuts (`ArtworkOptions` sets how many; the restroom mirror calls are kept); `PadMapApply`, `ReleaseWalkHold`,
  `WalkTurn`, `Walls`, `Slabs` and `AimMoveStep` are gone from `Game`. `Mods::Original()` does not exist on this branch; View: Original is the original camera.
* The test harness `tools/camera_check.py` (see its header) sends a key as several taps: one X tap can swap the shoulder an odd or even number of times.
