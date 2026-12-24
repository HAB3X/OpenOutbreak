# The Original gate, instant menu fades and fast loading (24 December 2026)

Branch `oo-core`, cut from `openoutbreak-one`. Everything here is built and unit-tested. Nothing was run in a game: each part lists
what a run still has to show.

## 1. The Original gate

`Mods::Original()` (src/original.h) is true while the scenario being played is the PS2 game untouched. It is the one thing every
change to how the game plays asks.

**How the player reaches it** (owner, 8 December: Classic is an option, not a mode):

- The scenario rules screen (the Difficulty page, opened from Custom on the difficulty box) has a first row, **Classic (PS2)**, Off or
  On. START from that page with it On plays the scenario with the gate on. The gate clears when the title's code loads again, the
  same life as the Custom level.
- The Controls tab's **Control scheme** row is unchanged. It sets the control rows alone to the PS2's.
- There is no launcher mode and no global options row.

**How code uses it:**

- A feature that reads its row with `ModSettings::Choice(row)` needs nothing more. While the gate is on, `Choice` returns the PS2
  game's value: the row's `initial`, or the value given by `ModSettings::OriginalIs(row, choice)` for a row that starts at our choice.
  So a new row is gated the day it is added, as long as its `initial` is the original behaviour.
- A row a PC needs to play at all is added with `ModSettings::AddKept`. The gate leaves it alone.
- A screen or a saved list reads `ModSettings::Stored(row)`: the player's own choice. The gate never changes what is stored, so the
  player's settings come back when the scenario ends.
- A change with no row asks `Mods::Original()` at the point where it decides to act.
- While the gate is on, the rows it holds are off their pages (the pause settings list only what still acts), and a page left with
  nothing on it is not listed.

**Kept rows** (`AddKept`): the game's own options (controller type, vibration, stereo, music and effects volume, brightness, screen
position, quit the scenario), menu style, the six extra volume rows, language, save profile and last result, the Help tab's what's
new, statistics and report rows, online preview mode, and the Classic (PS2) row itself. The runtime's own rows (window, resolution,
widescreen, V-sync, master volume, key bindings) are not ModSettings rows and are untouched.

### Every hook and how it is gated

Both games have the same hooks unless a line says otherwise. "Row" means the hook acts only on what `ModSettings::Choice` returns,
so the gate holds it with no check in the hook.

| Hooks | What gates them |
|---|---|
| Cameras: `mods_pad_map`, `game_walk_step`, the three `game_camera_*_cut`, `game_camera_follow`, `game_gun_elevation`, `room_group_draw` (restroom mirrors), the mouse stick | Row: Camera > View reads Original; the aim rows read Off (the Classic control table gives their PS2 values) |
| First-person aim: `guest_fire`'s first link, the crosshair | Row (follows View) |
| 60 fps: `sixty_draw_phase`, `re4_skeleton_walk` / `sixty_skeleton_walk`, the frame end | Row: Frame rate reads 30 |
| Scenario rules: `rules_enemy_set_up`, `rules_enemy_notices`, `rules_item_spots`, `guest_heal`'s rules link | Row: every number reads the game's own |
| Cheats: the 15 (File 1) or 10 (File 2) `cheat_*` hooks | Row: the switch and every cheat read Off |
| Partner AI: `single_partner_think`, `single_partner_perceive`, `single_partner_pick_item` | Row: Partner AI reads Original; the command keys read Off |
| Inventory size: the 11 `inventory_*` hooks | Row: every size reads the game's own |
| Comfort: `comfort_door`, `comfort_pause_script`, `comfort_pause_things`, `comfort_pause_time`, `guest_characters_update`'s pause link, `comfort_subtitle`, `comfort_fade_step`, `comfort_read_status`, and the frame's readouts, health bars, aim dot, quick turn, skip, remember, unlock, fast forward, screenshot and recording keys | Row: each reads Off |
| HUD extras: run timer, performance counter, hints, light bar, audio cues, read aloud | Row: each reads Off |
| Intro: `intro_start_pressed` | Row (and it runs before any scenario) |
| Jukebox: `jukebox_request`, `jukebox_script_music`, the frame | `Mods::Original()` in `FileFor`: the room's own music plays (the jukebox keeps its choices itself, not in rows) |
| RE4 enemies: `re4_enemy_frame`, `re4_enemy_spheres`, `re4_aim_target`, `cheat_enemy_damage`'s and `guest_control_step`'s first links, the thrown things and effects in `game_frame` | `Mods::Original()` in `EnemyFrame`: no RE4 brain is taken, so every later hook finds none and passes through |
| RE4 room objects: `game_frame`'s `Re4Objects::Frame`, the zombie frame's door check, `guest_control_step`'s objects link | `Mods::Original()` in `Re4Objects`' `Acting()` |
| RE4 weapon rules: `guest_control_step`, `cheat_enemy_damage`'s weapons link, `guest_load_rounds`, `guest_magazine_swap`, `guest_reload_slot`, `guest_shot_frame`, `guest_sweep`, the damage and critical hooks | `Mods::Original()` in `GuestWeapons`' `Single()`: the rules stand aside as they do in network play |
| RE4 pack plumbing: `guest_heap_top`, `guest_file_read`, `guest_texture_unpack`, `guest_texture_take`, `guest_icon_setup`, `guest_icon_address`, the three `guest_message_*`, `guest_heal`'s RE4 item link | Not gated, on purpose: they hold up memory the pack already laid out at start, or serve an RE4 item that already exists. Bypassing them mid-session would break what is loaded |
| Leon (File 1): `text_draw`'s card link, `select_step`, `leon_*` | Not gated: the character is chosen before the difficulty box, so the gate comes too late. See "Left" |
| File 2's enemies in File 1: `game_enemy_stand_in` | Not gated: it is the only AI those enemy kinds have, and they exist only in rooms a Studio build made |
| Parked rows: costume picker, extra characters | Row (and hidden from players) |
| What a PC needs, kept: text map, pointer and the lobby cursors, typing and the software keyboard, the six network steps, widescreen projection, the settings screen (`native_*`), the Host/Join box, the notice skip at start-up, statistics | Not gated: the earlier Original setting kept the same list (controls, pointer, online, display) |
| File 3's five `file3_*` hooks | Not gated: File 3 is its own game; its rows are held like any others |

### Tests

`tests/original_test.cpp` (ctest `original`): the gate against the rows (held, kept, `OriginalIs`), the stored choices, the scenario
rules' numbers, the Classic control table, and which rows are on their pages. It fails with the gate's line in `Choice` removed.

### Needs a run

- START from the rules page with Classic (PS2) On: the log line `[original] the untouched game is on for this scenario`, the fixed
  camera at 30 fps with the player's own Camera rows unchanged in options.txt, and the line `... is off` back at the title.
- The pause settings in a Classic scenario: only kept rows listed; the Camera, Comfort and Cheats pages gone; all back afterwards.
- With the RE4 pack on and a Studio-built room: no `re4` log lines in a Classic scenario.
- A picture of the rules page with the new row, for the owner's review (none was taken: no game runs today).

### Left, and decisions for the lead

- **Leon and the gate.** A player can pick Leon and then turn Classic (PS2) on. Either the row hides while Leon is the highlighted
  character, or Classic starts are refused for him. Not built.
- **Heading rule changed.** A heading used to follow its first row; it now stays while any row under it shows. This is visible outside
  Classic too: a group whose first row is hidden keeps its heading.
- **Online.** The gate is set only from the single-play rules page. A host's "Classic" room rule is not built.
- **Hard and Very Hard shown from the start** and the start-up notice skip act before any scenario, so the gate cannot reach them.

## 2. Instant menu fades (item 11)

Row: Comfort > Saving time > **Instant menu fades**, Off by default.

The menus fade with two of the game's covers, the full-screen fade and the area fade (the decompilation's
`engine/drawing/fade.c`). A menu starts one with a number of frames and waits for it to arrive. One function steps both once a frame
(`Fade_StepFullAndArea`, File 1 0x1BA570, File 2 0x1BB740). With the row On, that function runs 120 times in a frame while a menu is
up (`BiohazardControls::InMenu()`: the game's menus, the status screen, the map, the pause), so a fade arrives in the frame it starts
and the wait ends. The room changes' cover (the level fade), cutscenes, movies and play are untouched.

Needs a run: the title's menus, the selects, the status screen and the collection with the row On, both games. Check that no menu
waits on something else (a fixed frame counter) and that nothing flashes.

Left: waits in the menus that are plain frame counters, not fades. None were looked for one by one.

## 3. Fast loading (item 13)

Row: Comfort > Saving time > **Fast loading**, Off by default.

What was found: the runtime emulates no disc timing. A read from the image is done before the call returns (`runtime/src/iop/servers.cpp`,
the N command read). The wait that is left is inside the game's own file library, CRI's ADXF. A read is started, the library's file
server moves it on once each vertical blank (a megabyte at most each time), and the game's loaders sit in a loop asking for its state
(`archive_files.c`: `while (ADXF_GetStat(file) != 3)`). So each file costs a few sixtieths of a second however small it is.

With the row On, the override of `ADXF_GetStat` (File 1 0x129A88, File 2 0x129A08) runs the file server (`ADXT_ExecFsSvr`, 0x129D60
and 0x129CE0) there and then while the read is still going, up to 64 times an ask. CRI's server guards itself against being entered
twice, and CRI's build without a blank thread calls it from the main thread in the same way.

Needs a run, and a measurement: time from a door to the next room and from START to play, row Off against On, both games. No load
time was measured, so the gain is not known. Also check the music and voice streams (they use the same server) do not stutter or
skip during a load.

## 4. Sweep finding M9

The ported source is now compiled with `-fwrapv -fno-strict-aliasing` beside `-ffp-contract=off` (CMakeLists.txt,
`DECOMP_COMPILE_OPTIONS`). Built; the verify mode was not run.
