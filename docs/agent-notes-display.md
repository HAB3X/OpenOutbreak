# Display agent's log (branch display)

My items (owner's split, 2026-12-08): 6 (ultrawide and HUD placement), 8 (60 fps: File 2), 9 (MSAA and Auto internal resolution), 25 (steady 30 fps in
heavy scenes), 83 (no shader stutter). Items 122, 137, 147, 190, 191 are display2's (branch display2); I left the v-sync and fit modes alone.

## Base
The worktree was cut from openoutbreak-launcher's last commit, which lacked the lead's uncommitted base code (src/hud.*, perf_counter.*,
rules.*, the settings screen changes). I committed the lead's working copy (everything but docs/) as the branch's first commit so the work
builds; when the lead commits the same files the merge is the same change on both sides.

## Done so far
- Aspect choices 4:3, 16:9, 21:9, 32:9 and Window (the window's own shape): runtime display.cpp (factor, graphics.txt `widescreen` 0-4),
  the GS squeeze generalised (gs.h SetWidescreen(on, numerator, denominator), gswide.cpp), the game's projection widened by
  `ps2_widescreen_factor()` (src/widescreen.cpp), the mouse's 2D rectangle follows.
- HUD placement Centred / Edges (graphics.txt `hud_placement`): with Edges, the 2D of a picture made in play (SixtyFps::PlayShown) is
  anchored to the nearer picture edge instead of the middle (gswide.cpp), told to the GS in step with the picture's data
  (`ps2_set_hud_zone`, src/mods.cpp FrameEnd).
- Internal resolution Auto (graphics.txt `scale = 0`): the picture's lines in the window over 448, rounded up, follows the window once its
  size has been steady for 15 pictures.

## To do
- Build and look at pictures in both games; fix what looks off.
- Item 8: File 2's 60 fps seen running. Item 9: MSAA. Items 25, 83.
