# OpenOutbreak: one build, and where every feature stands (2026-12-24)

Branch `openoutbreak-one` holds every piece of work from the 8 to 9 December agent run in one source tree. Nothing from those branches is
left outside it. This note lists what went in, what state each feature group is in, and how the owner's 20 new items of 24 December
sit against what already exists.

## 1. How the branches fitted together

`release-0.3.0-test1` was the newest real line. It already held most of the run: 283 commits past `openoutbreak-launcher`.

| Branch | Where it was | What it added to the one build |
|---|---|---|
| comfort, online, online2 to online6, rules, sound, sound2, display, display2, camera, camera2, partner-ai, mouse, decomp, integration, shots, input-audit | Already inside `release-0.3.0-test1` | Nothing new (online6 holds online to online5; integration and shots are the same commit) |
| costumes, hidden, main | No commits of their own | Nothing |
| decomp2, decomp3, decomp4 | 6 commits outside | Verify mode (nested checks, a runaway guard, v0-only and f0-only counts), replay scripts for menus, combat and network play, the hooked-function report |
| gallery | 7 commits outside | The inventory of every character model on both discs, the Extra characters row (File 1), the costume picker |
| file3-feasibility, file3-build | 43 commits outside (build holds feasibility) | File 3: registry, data builder, event file converter, scenario select, room browser, Game rules tab, title banner, tour and probe tools, tests, notes |
| re4-ideas | 1 commit outside | docs/re4-ideas.md |
| pads | 2 commits outside | A change and its own revert: nothing |
| origin/main | 1 commit outside | A README change the release branch already had |
| backup-before-attribution-rewrite | Skipped | The old history before the rewrite; not work |

Two more pieces were lying uncommitted in the archived work folders (`archive-worktrees-2026-12-23` in the main checkout) and are now
committed here:
- **sound**: the audio cues read File 1's own area list (0x23BD90) and areas stored as whole numbers. Not checked in a run.
- **shots**: `tools/shots_run.py`, the picture driver.

Not carried from that archive: the decomp4 patch (it is decomp3's last commit, already in) and the online2 patch (three logs of failed
driver runs from 8 December that the later online work replaced).

## 2. Conflicts and what was chosen

- **Character select hook (File 1, 0x545AB0).** Leon's select step and the costume picker both wanted it. Both kept: one override,
  `select_step`, runs the game's step through Leon's and then draws the picker. (Leon: removed from this release, switch OO_LEON.) File 2 gains `select_step` at 0x553C30.
- **Drawing helpers.** gallery had split the settings screen's box and text helpers into `src/native_ui.cpp`. The release line had since
  grown its own, better ones in `src/native_settings.cpp` (they can also record drawing for the previews). The release line's are kept;
  the picker now calls `NativeSettings::DrawBox` and `DrawText`; `native_ui.cpp` and `.h` are not carried. Same thing done twice, one kept.
- **Source list, settings rows, frame hooks** (CMakeLists.txt, src/mods.cpp, src/file1.cpp, src/file2.cpp): both sides kept.
- **File 2's title overlay overrides**: `file3_select_sprites`, `select_step`, the difficulty step and the network row all kept.
- **tests/ui_preview.cpp**: both sides' stand-ins kept.
- **README.md**: the release branch's kept (origin/main's change was the same edit on an older page).

### One decision to confirm: the parked rows

The owner parked the Extra characters row and the costume picker on 8 December ("I don't want you or him to work on the cut
content"). Their code is now in the build so it is not lost, but neither row is offered to a player: each appears only in a test run
that sets `BH_PARKED`. Un-parking is a one-line change in `src/costumes.cpp` and `src/extra_characters.cpp`.

## 3. Build and tests

Built on this Mac (Apple Silicon, Release, with the private ported source through `-DDECOMP_PORT_DIR` and both Japanese discs):

- `biohazard-file1`, `biohazard-file2` and `biohazard-file3` all build and link. Both discs were found. The File 2 disc used is the
  Japanese image named in local.json.
- One fix the merge needed: File 3 swaps in the decomp's ported functions like File 2 does, but its target was never given their
  source, so it did not link (the file3 branch had been built without the ported source). CMakeLists.txt now gives it File 2's.
- `ctest`: 29 of 29 pass (the 20 from the integration pass, plus the online, File 3 registry, UI kit, controls and UI text checks).
- Python tests: `test_file3_convert`, `test_file3_data` and `test_cross_room` pass. `test_studio` runs 37 tests with 1 error:
  `test_each_choice_a_free_class_and_its_brain` needs the Resident Evil 4 disc image, and the one local.json names is no longer on
  this Mac.
- No game was run. The merge is built and unit-tested, not played.

## 4. Every feature group and its state

"Works" means it was seen working in a headless run by the agent that made it. "Built only" means it compiles and its rows show, but
nobody saw it do its job. Nothing below was re-run in a game for this merge (no game windows today); the states come from each
group's own notes and the test build 2 release notes.

| Group | What is in the one build | State | What is left |
|---|---|---|---|
| Launcher and settings base | Qt launcher (discs, packs, saves folder), the game's own settings screen in pause and main menu, Help tab, what's new page, statistics, hints, report a problem, run timer, performance counter | Works | Owner's review of the pictures |
| Mouse and keyboard | Pointer in every menu, click acts on what is under it, right click does nothing, key rebinding in the Controls tab, no hidden hotkeys | Works | Items in docs/research/mouse-audit.md and input-audit.md |
| Display | Auto resolution, widescreen and ultrawide, HUD placement, 60 fps with in-between frames, V-sync Off/On/Adaptive, FXAA and SMAA, picture fit, texture upscale | Works headless | Auto resolution, the OpenGL window's SMAA and in-between frames, 120 and 144 Hz: not seen in play |
| Camera | Third-person camera and Camera tab, first person, free aim and crosshair | Built, partly seen | First-person aiming and the third-person camera at doors and stairs not seen in play |
| Sound | Master volume and eight buses (the game's Music and Effects; our Voice, Menu sounds, Movie, Weapon, Enemy, Ambience), output device row, Speakers row (Stereo or Surround 5.1), samples made ahead of the device with a cushion that grows, jukebox, text to speech for menus, audio cues | Jukebox and volumes work; the crackle work and surround are built and unit-tested, not heard (docs/notes/oo-media.md); cues do not work yet (today's uncommitted fix is in, unchecked) | A run with sound to read the two `audio:` log lines; cues; the paused-music check under movies was argued, not measured |
| Rules | Difficulty screen with Custom rows (enemy health, count, speed, sight, ammunition, healing, item randomiser with a seed, escape time), named rule sets, Classic controls | Works | Enemy respawn, friendly fire, key item placement |
| Partner AI | Improved partner AI with ability switches, inventory size | Works (partners seen thinking, tests pass) | Healing check when no partner carries an item |
| Comfort | Door speed, real pause, hold to skip, remember choices, quick turn, unlock all, screenshot key, recording key, fast forward, partner commands, virus percent, subtitle box, enemy health bars, damage numbers, aim dot | Mixed: virus percent and File 1 hold-to-skip work; health bars, subtitle box and File 2 hold-to-skip do not; damage numbers, aim dot and door speed not seen | The broken and unseen ones |
| Online | Host/Join box, Rule-style pages, the game's own lobby screens with our rows, our lobby server, room directory, join by address, LAN list, UPnP, room codes, rankings store, host rules sent to all, PS2 chores answered, two File 2 games on one Mac stay connected | Works on one Mac, File 2 | Two real computers; File 1 joining; map vote, mute, kick; rules seen changing play; voice chat; Daily Challenge |
| Controller | Each PS2 button's pad button (bindings.txt), Reset the controller, light bar by health | Built | Not tried on a real controller |
| Saves | Profiles, backup, restore, PCSX2 card import, automatic backup at each start; saves as plain files with slots and a chosen folder (docs/notes/oo-saves.md) | Card saves work; save files built and unit-tested, not played | Autosave, quick save, rewind; a game run of save files |
| Port from the decomp | Translator, verify mode, replay scripts, hooked functions converted (File 1 441, File 2 689 at decomp2) | Works (verify runs) | File 1 engine part, poll counts, libraries |
| Characters (parked) | Model inventory, Extra characters row, costume picker | In the build, rows hidden | Parked by the owner |
| File 3 | `biohazard-file3` target: File 2's program with File 1's scenarios, scenario select, room browser, Game rules tab | Built; the build's own tests pass | Needs both discs (the owner's one-disc rule is not met yet); see docs/file3-build.md |
| RE4 pack | As on the launcher line | Works | Needs the player's own RE4 disc; that disc image is missing on this Mac |
| Leon (File 1's ninth character) | `src/leon.*`, `tools/guest/re4_leon*.py`, CMake option `OO_LEON` | Removed from this release, switch OO_LEON | Off by default (owner, 26 December 2026: he comes back later). `cmake -DOO_LEON=ON` builds him in again |

### The Original mode rule

The owner's rule says every hook checks `Mods::Original()`. That gate now exists (src/original.h, 24 December). It is on for a scenario
started from the scenario rules screen with the Classic (PS2) row On; there is no launcher mode and no global row. While it is on,
every settings row reads as the PS2 game's value, so each feature is held without a check of its own. The hooks, the kept rows and
what a run still has to show are in docs/notes/oo-core.md.

## 5. The owner's 20 items of 24 December

| # | Item | Verdict | Where it is now, and what is new work |
|---|---|---|---|
| 1 | Native renderer | Partly | The runtime draws the PS2's graphics chip commands on Metal (default, 4x) or OpenGL (`ps2-native-runtime/runtime/src/gs.cpp`, `presentmetal.mm`). A renderer that draws the game's models and rooms directly is new; the groundwork is docs/research/renderer.md |
| 2 | Full-res shadows | Built, not played | A test with no game showed the shadows were already drawn at the output resolution on Metal; what was off was the last step, the shadow buffer laid over the picture half a texel out. Display row "Shadow quality: Original / Sharp" fixes that (`src/shadow_quality.cpp`, the runtime's `HardwareSetSharpShadows`); off by default and under Classic. Needs a game run: docs/research/native-renderer-plan.md section 6 |
| 3 | Look choice: original, cleaned, modern | Partly | The parts exist as separate Display rows (resolution scale, texture upscale, FXAA/SMAA, console brightness). One three-way Look row that sets them together is new |
| 4 | HD texture packs (launcher only) | Done | `src/packs.cpp`: any folder in the launcher's Packs folder is a texture pack (PCSX2's replacement pictures by hash). The manifest with hash checks and conflict refusal (item 193) is not built |
| 5 | Photo mode | New | Only a screenshot key and a hide-the-HUD key exist (`src/comfort_screenshot.cpp`, `comfort_recording.cpp`); the free camera is new |
| 6 | Modern video playback | Built, not played | `tools/convert_movies.py` converts the player's own disc's movies to AV1 (File 1's opening keeps 26%, a File 2 ending 7%); the runtime's `ps2/movie.h` player and `src/converted_movies.cpp` play them, falling back to the disc's `.sfd`; Display > Movie files, Disc by default and in Classic. Needs a game run; see docs/notes/oo-media.md |
| 7 | Native audio: per-channel volume, no crackle, surround | Built, not heard | Per-channel volume was already done (eight buses, `src/sound_mix.cpp`, `src/tsnd.cpp`). Crackle: the device no longer waits on the game (samples made ahead, `runtime/src/sound/ring.h`), and a stream that runs out of data fades instead of clicking (containment; its cause is open). Surround 5.1 from the game's two channels (Sound > Speakers). Needs a run with sound; see docs/notes/oo-media.md |
| 8 | Subtitles everywhere | Partly | The game's own subtitles show, with an optional dark box that does not work yet (`src/comfort_subtitle.cpp`). Subtitles for lines the game never subtitled are new |
| 9 | Real keyboard typing in lobby, chat, name entry | Done | `src/typing.cpp` types into the game's software keyboard; `src/native_online.cpp` takes the name; the waiting room chat takes keys. Not seen on File 1's lobby |
| 10 | Full remapping | Mostly done | Keyboard and mouse: every action in the Controls tab, kept in bindings.txt. Controller: each PS2 button's pad button. Left: hold-to-toggle for every held control, and a real controller test |
| 11 | Instant menus | New | Door speed and fast forward exist; nothing shortens the menus' own fades and waits |
| 12 | Native save files | Built, not played | `src/save_card.cpp`, `save_file.cpp`, `save_slots.cpp`, `saves.cpp`: one file a save, any number of slots, a folder the player picks, safe writes, one-time import of the card image, off by default ("Keep saves as"). Needs a game run; see docs/notes/oo-saves.md |
| 13 | Faster loading | New | No load-time work is recorded; docs/PERFORMANCE.md measures frame time only |
| 14 | Reliable hosting: UPnP, errors, reconnect | Partly | UPnP is done with a test (`src/online_upnp.cpp`), errors are worded on the Host and Help pages. Reconnect after a drop is new, and nothing has been tried between two real computers |
| 15 | Co-op enemy desync fix | New | No desync work is recorded; the game's own server relay is used as it is (docs/research/game-server-relay.md) |
| 16 | Cross-version play | New | Only the Japanese discs run. The plan is items 199 to 201 in the handoff list (US disc support first); nothing is built |
| 17 | Automated playthrough test | Partly | Replay scripts reach menus, combat and the network login in both games (`tests/replay`, `tools/replay_run.py`, `replay_queue.py`), and `tools/ai_scenario.py` drives runs. A start-to-credits playthrough of each scenario is new |
| 18 | RecompLauncher listing | New | Nothing in the tree |
| 19 | Frequent test releases | Partly | The release steps and checks exist (docs/RELEASING.md, `tools/release_check.py`, `make_app.py`, `make_windows.py`, `make_linux.py`); two test builds went out. There is no automatic build on each change (no CI workflow) |
| 20 | File 3 groundwork | Done as groundwork | The whole file3-build branch is now in: registry, data builder, select, room browser, tests, architecture notes. Left: play past the first rooms, and the one-disc rule |

Count: 3 done, 9 partly done, 8 new.

## 6. What to do next

1. Run both games headless from this branch (title, a scenario, two minutes of play) once the owner is away from the Mac: the merge
   was built and unit-tested, not run.
2. Confirm the parked rows stay hidden.
3. Start the eight new items from the top of the owner's list; the three-way Look row (item 3) and plain save files (item 12) build
   on the most existing code.
