# Display agent's log (branch display)

My items (owner's split, 2026-12-08): 6 (ultrawide and HUD placement), 8 (60 fps: File 2), 9 (MSAA and Auto internal resolution), 25 (steady 30 fps in
heavy scenes), 83 (no shader stutter). Items 122, 137, 147, 190, 191 are display2's (branch display2); I left v-sync, SMAA, fit modes and the
in-between frames alone.

## Base
The worktree was first cut from openoutbreak-launcher's last commit, which lacked the lead's uncommitted base code (src/hud.*, perf_counter.*,
rules.*). I committed a copy of it, then rebased onto the lead's own commit of it (b2985df) when it appeared; the copy was dropped.

## What is in the branch
- **Aspect choices** 4:3, 16:9 (default), 21:9, 32:9 and Window (the window's own shape). graphics.txt `widescreen` 0-4. The factor (the picture's width over
  4:3's) is `ps2_widescreen_factor()`; the games' projection aspect is multiplied by it (src/widescreen.cpp), the GS squeezes the 2D by its reciprocal
  (gs.h SetWidescreen(on, numerator, denominator); exact fractions 3/4, 4/7, 3/8 for the fixed shapes, 1024/n for Window), the mouse's 2D rectangle is
  the middle 1/factor of the picture (display.cpp DisplayPresent). Window follows the window once its size has been steady 15 pictures.
- **HUD placement** Centred / Edges (graphics.txt `hud_placement`). The game side (src/mods.cpp FrameEnd) tells the GS every picture whether its 2D is play's
  or a scene's (`ps2_set_hud_zone`, `SixtyFps::PlayShown`: the status screen, menus and loads are not). With Edges the GS (gswide.cpp) anchors each 2D
  primitive to the left or right picture edge when its middle is past 0.22 / 0.78 of the width, else about the middle; small neighbours (letters) and
  anything inside the box drawn before it go with it, so a line of text is never torn.
- **Render resolution Auto** (graphics.txt `scale = 0`): ceil(the picture's height in window pixels / 448), 1x to 8x, follows the window.
- **Display rows**: Aspect ratio, HUD placement, Render resolution in runtime/src/ui/menus.cpp OutbreakDisplay (the page the native pause/options screens
  show); `--control display NAME VALUE` sets them from a script (a test tool, not a player feature).
- **Pipelines remembered** (item 83, Metal): hw/hw/metaldevice.mm writes each specialised pipeline's key to `shader-cache/metal-pipelines.txt` in the settings folder
  and makes them all in the background at the next start, so the general (slower) shader is not used for them while they compile. The general pipelines and
  the compute kernels were already made at start. The OpenGL program-binary cache I wrote was removed: this Mac's OpenGL gives no program binaries, so it could not
  be tried (not shipped untested).
- tools/display_shots.py: pictures of the window headless at a chosen shape (`--variants`, `--keys`, `--options`), through ai_scenario's Run.

## MSAA (item 9)
Not done, by decision with the lead (the safe route): true multisampling of the GS's targets is not feasible (GS memory is read back as textures, the depth
buffer is an integer the shader compares, blends read the destination in the shader). See ~/Documents/OpenOutbreak-review/auto-resolution/note.md.

## Item 8 (60 fps, File 2)
File 2 was already wired (src/file2.cpp's SixtyFps layout from the twin names). Seen running: the zoo gate with `Display: Frame rate = 60`, 60 frames and 60
vblanks a second for 25 seconds in a row (the 30 mode shows 30 frames, 60 vblanks); VU1 thread about 270 ms a second and the render thread about 235.
Not checked by eye in a window; known issues in docs/research/sixty-fps.md stand.

## Item 25
The Metal renderer has no destination copies (programmable blending, docs/metal.md); File 2's zoo gate, File 1's bar and the zoo opening all held 30 frames
and 60 vblanks a second in every run of this branch at 4x. The zoo with zombies could not be reached in a run (no recording in the tree); the numbers in
docs/PERFORMANCE.md (GPU 8-13 ms of 33 on the M4) stand. Nothing more to remove without a recording to measure against.

## Checked for hotkeys (owner's order)
None added. The old Cmd+F / Alt+Enter window toggle is the runtime's; the Display tab has a Window mode row for it. F7 (camera view) is not mine.

## Pictures
~/Documents/OpenOutbreak-review/ultrawide-and-hud, display-tab, auto-resolution (both games; WAITING FOR REVIEW).
The Edges placement was seen with the performance counter in both games (File 1 once play had control: its opening dialogue is not counted as play);
subtitles were seen whole in Edges mode (old build, before the neighbour rule) in File 1.

## Left
- The real in-play HUD (status panels) was not pictured: both games' opening scenes hide it. Thresholds (0.22 / 0.78 of the width) are a guess for them.
- Cheats (QUEUE 13) not started; its claim was released.
