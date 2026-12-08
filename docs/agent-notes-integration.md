# Integration branch log (agent "integrate", 2026-12-08)

Branch `integration`, cut from openoutbreak-launcher (045d281). Each feature branch is merged in one at a time; this file lists every conflict,
the files, how it was resolved and any behaviour change. Nothing is merged back into the launcher or an agent's branch; nothing is pushed.

## How the merges were made
- Several agents branched from a snapshot commit of the lead's working copy ("Base code from the lead's working copy": aeeeaef, 7c3710b, d5df8a8;
  all three have the identical tree). The launcher has the later, committed state of those same files (b84bea1 and after), so a plain merge
  reports add/add conflicts in files nobody on the branch touched (rules.cpp, cheats.cpp, native_settings.cpp, mods.cpp ...). Before merging such a
  branch the snapshot commit is merged first with `-s ours` (the launcher's content stays; the snapshot becomes the common ancestor), so the real
  merge is a three-way merge of the agent's own changes against the launcher's. No content is lost: the snapshot is older than the launcher's.

## Merges, in order

### 1. display (5d14c1e)
- Conflict: ps2-native-runtime/runtime/src/display.cpp, OpenWindow. The launcher added SDL_DisableScreenSaver() after the window is made;
  display added the $PS2_HIDDEN_WINDOW size. Kept both.

### 2. display2 (1706c76)  (snapshot aeeeaef merged with -s ours first)
- control.cpp: both agents added a `display NAME VALUE` test command. One command now takes all names: aspect, hud, autoscale, scale, aa
  (the row's own number), vsync, fit, inbetween, and `antialiasing` (display2's menu-choice numbering, mapped by DisplayAntiAliasingValue). `size` and `phase` kept.
- display.cpp (7 hunks): PictureRect takes the shape factor (display) and the Fit mode (display2: fit, fill, stretch); AutoScale (display) and the
  in-between/refresh helpers (display2) both kept; the widescreen bool of display2 is dropped for display's aspect number (g_aspect, factor); g_vsync is display2's
  0/1/2 (off, on, adaptive); anti_aliasing is read up to display2's SMAA value 4 (display's AntiAliasingCount constant removed: display never used value 4, so the
  values do not collide: 0 off, 1 FXAA, 2 and 3 supersampling, 4 SMAA). The window-follow code (display) and ApplyVsync/AdaptivePicture (display2) both stay.
  The mouse's picture rectangle uses display's factor with display2's fit.
- ui/menus.cpp: the Display reset-to-default list has display's HudPlacement and AutoScale and display2's Fit and InBetween; the V-sync row has
  display2's three choices (Off, On, Adaptive) after display's HUD placement row.
- Behaviour change: none beyond the union. A Fill or Stretch picture fit with Edges HUD placement or a wide aspect is untested until the combined run.

### 3. sound (f5ca732)
- CMakeLists.txt MODS_SOURCES: one long line that every agent edits. Merged as the union of both lists (launcher's saves/stats/report/run_timer/controller plus
  sound_mix/narrator/audio_cues). Same resolution every time below ("MODS_SOURCES union").
- No other conflict.

### 4. sound2 (833f56c)  (snapshot 7c3710b merged with -s ours first)
- MODS_SOURCES union (adds jukebox.cpp). src/mods.cpp: the launcher's Saves/Stats/Report/Controller/RunTimer `AddSettings()` lines and sound2's `Jukebox::AddSettings()` kept, in that order.
- tools/sound_check.py: add/add. The two agents wrote two unrelated tools under one name (sound: the mix's bus levels; sound2: the jukebox and
  the music under cutscenes). sound's keeps the name; sound2's is now tools/jukebox_check.py (its usage line and docs/agent-notes-sound2.md say so).

### 5. camera (12dd96e)
- No conflict (the ccache commit is already in the launcher's history under another hash and merged as nothing).

### 6. camera2 (e30c16c)
- MODS_SOURCES union (adds first_person_aim.cpp).
- src/file1.cpp, file2.cpp: the launcher's Jukebox layout and camera2's FirstPersonAim layout sit side by side in main(); both kept.
- src/mods.cpp: the camera control rows keep the launcher's shortened labels ("Swap shoulder", "Recenter camera", "Alt camera view") over camera2's old long ones;
  camera2's four keyboard look rows (J, L, I, K; "First person: look left" ...) are kept.
- Interaction to test: camera2's first person calls the Modern camera's API that camera rewrote (compile and run).

### 7. rules (9cbfff0, without its copy 00c3842 of the launcher's preview commit)
- Rules' last commit 00c3842 is the launcher's b2985df "native screens can be drawn to a picture" again under another hash (same patch). Merging it as it stands gave
  add/add conflicts in tests/ui_preview.cpp and tools/ui_render.py against the launcher's later edits, so 9cbfff0 was merged and 00c3842 recorded with `-s ours`.
- config/file1.toml, file2.toml: each has one long `overrides = {...}` line; merged as the union of addresses (no address clashes). Adds rules_enemy_set_up,
  rules_enemy_notices, rules_item_spots.
- src/mods.cpp: includes of classic_controls.h and the launcher's run_timer/saves/stats side by side. MODS_SOURCES union (classic_controls.cpp, rules_hooks.cpp).

### 8. comfort (824eeca)  (snapshot d5df8a8 merged with -s ours first)
- Comfort's changes against the launcher state it had merged (b2985df) are small; the big conflicts git showed in src/rules.cpp and rules.h were the lead's earlier
  Difficulty-screen version in comfort against the rules agent's newer one: the rules agent's (current) files kept, comfort changes none there.
- ui/menus.cpp tab order: "Comfort" goes after "Game settings"; the launcher's "Saves" and "Help" stay after "Cheats". Tab order now: Controls, Camera, Game settings, Comfort,
  Difficulty, Cheats, Saves, Help, Display, Audio, Language, Default.
- controls.cpp: the Appeal shift row keeps the launcher's short label with comfort's extra field (hold to toggle). controls.h: InPlay() was in both: kept once; InCutscene() and
  StatusScreen() from comfort added; controls.cpp had InPlay() twice: one removed.
- mods.cpp: Comfort::SettingsFolder after Jukebox::Prepare, Comfort::AddSettings after Jukebox::AddSettings, Comfort::AddControls after the look rows.
- file1.cpp/file2.cpp: Comfort's four MOD_OVERRIDEs (door, pause workers, pause time, subtitle) added next to the rules' overrides / camera's cut handlers.
- Camera/comfort check needed: comfort's overrides at game_0063cad0 etc. must not be the same function as any other agent's override (checked by the build, a duplicate would not link).
