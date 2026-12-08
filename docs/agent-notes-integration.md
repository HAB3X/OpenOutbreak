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

### 9. online2 (329aa9d, then 4658872), which holds online (102ac99)
- online2 had merged the launcher again (launcher 34b54f8 with hints.cpp and a clipboard call); that state is now in integration too.
- Git's merge of online2 gave false conflicts (rules.cpp, rules.h, controls.cpp, menus.cpp...) and silently dropped one online change (src/file1.cpp and file2.cpp: with BH_LOBBY the DNS is the loopback) because the two sides' merge bases cross.
  Redone file by file as a 3-way merge with the explicit base 045d281 (the launcher state online2 contains); files compared with that result.
- MODS_SOURCES union (native_online.cpp, online_preview.cpp, hints.cpp ...). controls.cpp: `NativeOnline::Open()` joins the pointer line next to the launcher's `Narrator::Update()`.
  mods.cpp: Online::UseFolder, Online::AddPreviewSetting added beside the other agents' calls.
- **src/rules.cpp, the real clash:** online's host rules for a room are four numbers (virus, bite, damage, time) that act in network play (Rules::SetRoomRules, LocalChoices,
  RoomChoices). The rules agent rebuilt rules.cpp: the "time" row became "Escape time" (the labels run the other way: 200% lasts twice as long) and the
  presets are gone. Kept both: the room's four numbers still act in network play (VirusRate, BiteInfection, DamageTaken, TimePressure read the room first), with
  online's own time labels (x0.5 slower .. x2 faster); LocalChoices() turns the Escape time row into the host's time number (4 - the row's choice). The rules agent's
  new rows (enemy health, count, speed, sight, item amounts, healing, randomiser, ammo, seed) do not travel in a room yet: the lead's design (rules.h) is Rules::Snapshot and
  Rules::Restore, which online does not call yet. LEFT TO DO (online or rules agent).

### 10. partner-ai (b9811de)
- partner-ai carries its own copy (35b9407) of the launcher's preview commit. Merged file by file against base b2985df (the launcher state with that commit), so the copy
  is not a conflict.
- file1.cpp and file2.cpp: the Settings array (`game.settings = PartnerAi::Settings`) is gone in partner-ai (its rows are ModSettings rows on the Gameplay tab); kept online's
  BH_LOBBY DNS line and dropped the two settings lines.
- ui/menus.cpp and native_settings.cpp: the tab "Game settings" is now "Gameplay" (partner-ai's rename); tab order is Controls, Camera, Gameplay, Comfort, Difficulty,
  Cheats, Saves, Help, Display, Audio, Language, Default (12 tabs; see the tab-count note in note.md). The Comfort blurb stays.
- mod_settings.cpp: partner-ai's AddFold/Shown (a fold row) and the rules agent's Initial/ChoiceCount both kept. mods.cpp includes: both.
- config/*.toml: overrides lists merged by address (inventory_size overrides added; no address clashes).

### 11. mouse (0fef117)
- src/controls.cpp: the launcher's short labels kept; Mouse Right removed from menu_confirm, menu_back, pause_confirm and pause_back defaults (mouse's change; the old default
  is kept in the row's `retired` field so an old bindings.txt moves over). Behaviour change wanted by the owner: the right button does nothing in the menus.

### 12. decomp2 (82a3e67), which holds decomp
- docs/research/mouse-audit.md: add/add between the mouse agent's and the decomp agent's (two documents under one name). The mouse agent's keeps the name; the decomp agent's is
  docs/research/mouse-click-order-decomp2.md (docs/agent-notes-mouse.md's link follows).
- ps2-native-runtime/runtime/src/sound/output.cpp: decomp2's lockstep guard in SoundInit goes after the sound agent's stream-open return (git put it in the wrong function).

### 13. Newer tips merged in a second pass
- sound 92f1013, camera b95a7f2, comfort b631d44: clean. rules ab89365 and 570773d (rule sets): MODS_SOURCES union; mods.cpp `RuleSets::Load(settingsDir)` beside Jukebox::Prepare and
  Comfort::SettingsFolder; native_settings.h: online's PlaySound declaration and the rules agent's AddFooterButton/AskText/Typing both kept.

## Not merged
gallery (parked costume picker, character gallery), costumes and hidden (no commits), re4-*, ai, ui, and the other old branches: not in the list.

### 14. First build and the fixes the combination needed
- ps2-native-runtime/runtime/src/input.cpp and include/ps2/runtime.h: camera2 and comfort both added `ps2_control_held` (identical): one kept.
- src/pointer.cpp: the mouse agent's click hook (a native screen takes a click first) and decomp2's "one click at a time" loop both rewrote the click loop; the `continue` of
  the first no longer had a loop. The hook is now part of the loop's condition: a click the hook takes is not pointed.
- tools/sound_check.py and the notes: see 4.

### 15. Third pass (newer tips: sound, sound2, camera, rules, comfort, online2, decomp2)
- sound2: mods.cpp FrameEnd: Jukebox::Frame(c) beside the launcher's Controller::Frame and Stats::Frame.
- camera b5addbd (the F7 view switch is gone): the launcher's short labels in controls.cpp kept, the "Switch camera view" F7 row removed.
- rules: native_settings.h: AddFooterButton is gone in the rules agent's newer version; PlaySound (online) stays.
- comfort: its own copy of the "settings rows can be hidden" commit (da59330) is the older form of partner-ai's (no second tab); partner-ai's AddFold/Row.alsoTab kept.

### 16. Fourth pass (launcher 0cefd17 and the newest agent tips) and the test results
- launcher (8 newer commits): MODS_SOURCES union. sound2: tools/sound_check.py of sound2 follows into tools/jukebox_check.py. comfort: its newer tip dropped the
  comfort_pause_workers override (renamed to comfort_pause_script and comfort_pause_things): a union of the overrides lists had kept the old one, which no longer links; removed.
  A union of two `overrides` lists keeps what a branch deleted: after every merge that touches config/*.toml, rebuild.
- online2 (rankings): no conflict.
- Tests: ctest 20/20 (the online tests' stand-ins for ModSettings needed Initial and ChoiceCount, and the rules a stand-in for Rules::NewScenario).
- Both games, headless and muted, through the game slot: title menu, scenario, 150 s of play, no errors. File 1 reached the title at 20 s and play at 60 s; File 2 at 21 s and 76 s.
- Mod settings rows: File 1 184 of 256, File 2 159 of 256 (the Add() capacity; the lead's note said 192).
- Settings round trip: options.txt and graphics.txt, see ~/Documents/OpenOutbreak-review/integration/note.md.
- The settings dump (BH_DUMP_SETTINGS) now also prints the mod row count and capacity (ModSettings::Count and Capacity).

### 17. Last pass before the report
- display (notes), camera2 (short names for the look keys: "Look left" ...), rules (it merged the launcher), comfort (quick turn): camera2's shortened look labels kept with the launcher's short camera labels in src/mods.cpp.
- After it: build clean, ctest 20/20, both games boot, play 120 s without errors, previews for every tab of options, pause and custom drawn with no --check complaints.

### 18. Fifth pass (2026-12-09): camera2 09ba141, rules 751739c, comfort 443a3d0
- comfort (its hold-to-skip, virus readout scale, quick turn, screenshot and recording fixes were missing from 11c11eb): src/controls.cpp includes comfort.h next to narrator.h and native_online.h; nothing else conflicted.
- Hook chaining checked in src/file1.cpp and file2.cpp: `single_partner_think` is Comfort::PartnerThink (a partner told to Stay or Hold) and then PartnerAi::Think and then the game's own;
  `guest_characters_update` is Comfort::PauseWorkers (left out while the status screen pauses) and then GuestWeapons::CharactersUpdate and then the game's own. The comfort and partner-ai
  hooks both run, comfort first (a paused game or a held partner skips the rest). A run of both games with Partner AI = Improved and the comfort rows on logged the partners
  thinking (BH_AI_LOG, 400+ lines) and played 96 s without errors.
- Runtime edits of comfort: the Comfort tab is in menus.cpp's tab order once (after Gameplay); ps2_control_held, ps2_screenshot (gs.cpp) and ps2_set_speed (kernel.cpp) are each defined once.
- After it: build clean, ctest 20/20, both games play 123 s with no errors, previews drawn for every tab (10 tabs; rows File 1 / File 2: Controls 83, Camera 35, Gameplay 10, Comfort 15 / 14,
  Saves 5, Help 13, Display 22, Audio 22, Language 1, Default 11, Custom page 21; plus headings), mod rows 184 / 159 of 256, options.txt and graphics.txt round trip as before.
