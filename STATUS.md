# Status

Biohazard Outbreak (File 1, SLPM-65428) and Biohazard Outbreak File 2 (SLPM-65692), the Japanese discs, recompiled to native
Mac code on the shared PS2 runtime (`../ps2-native-runtime`; this work is on its `biohazard` branch, in the worktree
`~/Documents/woc-agents/biohazard/ps2-native-runtime`, merged into the runtime's main on 2026-10-20 (WoC and CTTR rebuilt and
run on it); the rumble is on `biohazard-polish`, not merged yet).

## The plan (the owner's decisions)

1. Both games playable on the runtime's current graphics path (the game's own drawing, the GS drawn on the GPU), needing only
   the disc.
2. Mouse and keyboard controls like the original PC releases of Resident Evil 4 and 5 (WASD-style movement, mouse aim and
   look, the same action keys and prompts), with Esc opening the game's own native pause menu (what START does on the pad).
   The game's mentions of the PS2 (memory card, controller, button glyphs) said for a computer, unless a controller is used.
3. Online play on the revived servers (obsrv.org, which accept only the Japanese discs: these).
4. Then a native Metal renderer replacing the GS path piece by piece, checked against the working picture
   (`docs/research/renderer.md` has what's known).

## Online, 2026-12-09 (branch online4)

The games' own Network Play screens (SELECT CAPCOM ID, the message of the day, Select AREA, the area page, ROOM LIST, RULE, the waiting room, the member list) now show OUR
lobby's data: the console's questions are answered for the player, the KDDI portal's two steps end as a login that succeeded after the game's own page parser stored the
session key and one server, every name the game looks up is answered with the server's address, and the real login runs against `src/lobby_server.cpp`. Seen in real headless runs
(`tools/online_original.py`; pictures in `~/Documents/OpenOutbreak-review/online-original/`): File 2 to the waiting room with a second player and the member list, File 1 to its
main-data menu (its server list needs a character with main data). Choosing an OpenOutbreak server in our browser hands over to these screens; the PS2 server's way is unchanged. How it
works and what is open: `docs/research/online-original.md`.

## Where it is (2026-10-16)

- Both executables and their overlays recompile (File 2: 5,706 functions + 17,022 in nine overlays; File 1: 5,567 + 15,091 in
  eight) and build. The runtime gained code overlays, stripped executables, data kept in the text, encrypted (DNAS) overlays,
  the IOP version read from the reset image, CRI's ADX IOP driver (merged from `biohazard-sound`), a DMAC fix (CHCR.TAG), the
  IPU (merged from `biohazard-ipu`: MPEG-2 decoding on the registers and DMA channels) and the pad and memory card modules.
- File 2 runs its real start-up at 30 frames a second: the violence warning, the Sofdec/ADX and ACCESS logos, then **the
  opening movie plays to its end** (Capcom Presents, the credits over the RPD scenes; `milestones/file2-opening-movie.png`),
  every picture decoded by the IPU. The movie was black until the kernel's thread calls returned the thread's id: CRI's SVM
  compares ResumeThread's result with the id to wake its level 6 thread, where Sofdec's decoder runs.
  Its DualShock 2 works (SDK 2.8's dbcman and ds2o_s1, merged from `biohazard-pads`): a scripted press reaches the game's pad
  data. Its memory card is a .ps2 image (port0.ps2 in --memcards, PCSX2's layout); the game's first card commands are
  answered, no save tried yet.
- **File 2 plays**: START skips the opening movie; the title screen ("PRESS START BUTTON" over the title movie), the main menu
  (SINGLE PLAY, COLLECTION, CHARACTER LOG, OPTIONS; NETWORK PLAY is greyed), scenario, character and partner select work (○
  confirms, ✕ goes back, as the Japanese game has them), and the Training Ground scenario loads into the game: Kevin in the bar
  with the HUD and the item menu (`milestones/file2-main-menu.png`, `file2-in-game.png`). The keyboard and mouse (src/controls.h):
  WASD to move, Left Shift run (and cross: back in menus), E or Return action/confirm (circle), Left Mouse attack (square),
  Right Mouse ready the weapon (R1), Space command the partner (triangle), Q/R/F L1/R2/L2, arrows the D-pad, Left Ctrl walk;
  Escape is START, the game's own pause menu (item, special and file screens: `file2-pause-file.png`). It's the RE4/RE5 PC
  layout as far as the buttons' roles in this game allow; every control is rebindable in the PC menus. Mouse look (the right
  stick) isn't bound: the game has no free camera to aim.
- **File 1 plays too**: its memory card module (mc2_s1 2811) is in, and with the same menus (scenario, difficulty, character
  select) it loads the "Outbreak" scenario into the game with its three characters (`milestones/file1-in-game.png`). Same
  controls (src/controls.h).
- **Sound is heard** (branch `sound`, runtime `biohazard-sound`): Capcom's own IOP sound driver (DRIVE.DAT's unnamed module 10,
  `src/tsnd.cpp`, docs/capcom_sound.md in the runtime) is stood in natively on the runtime's modhsyn/modmsin synthesizer and libsd, so
  the SPU2's cores are enabled and set up as the module does. The File 2 dump has the opening movie's soundtrack, the title's
  music and the menu's confirm sounds (a burst at each START/CROSS press); no clipping. File 1 boots with the driver and is
  audible too. Not yet judged by ear: the waveform and levels are sane but the mix against the real console isn't compared.

## Integration, 2026-10-20

The open branches are merged: the runtime's `biohazard` has `biohazard-translate` (--patch) and `biohazard-input` (latched
presses, Escape bound by the game, the pointer over menus); the game's `main` has `translate` and `input`. Before this, main's
`./run.sh file2 --english` asked the runtime for --patch, which only those branches had. Checked on the merged build: File 2
with `--english` goes from boot through the title, main menu, scenario/character/partner select (English bios) into the
Training Ground (menus 30 fps, the room 30 once loaded, the load ~21); File 1 to its Outbreak scenario's opening cutscene
(median 30 fps); both with sound, no fatal. Recompiler tests pass.

## Online play (branch `online`, runtime `biohazard-online`), 2026-10-20

Network Play reaches obsrv.org's login page on both discs: the network setup (the Mac's network as the one configuration,
DNS 208.72.237.31), DHCP, DNAS to 100% (its overlays decrypted at build time, the runtime answering DNAS's IOP helper) and
the KDDI browser over HTTPS, all on the Mac's sockets. The Mac's keyboard types into the game's software keyboard (the
game's USB keyboard, while the keyboard is up): checked with test text in the login form, nothing submitted. Logging in
needs the player's own obsrv.org forum account; after login is untested. How to, what stands in for what, what's left:
docs/network.md (the runtime's docs/network.md has the design).

## Polish, 2026-10-20 (branch `polish`, runtime `biohazard-polish`)

- Rumble: the DualShock 2 driver's actuator command (ds2's SendData) rumbles the first gamepad through SDL (big motor low
  frequency, small motor high), off with the PC menus open. The game sends it (both games: a confirm on the title menu rumbles
  big then small); `--log input` shows it. Not felt: no gamepad was connected here.
- File 1's scenario and character selects step with the wheel and with clicks beside the card or on the arrows (the title
  overlay's screen byte says which select is up). File 1's options list and collection still get no menu keys from the
  keyboard (docs/controls.md says why).
- The font's ✕ means Esc in the menus and Left Shift in play: texts about play use other font cells drawn with play's keys
  ({play:cross}..., docs/translation.md).
- The English patch kept a blank line blank: empty strings in a pool's padding are kept (File 1's "no NET file" dialog
  showed 'id "Your'); the network settings' shared second line no longer says "check or change" on the delete and test
  screens. The suspected clipped line at NETWK.BIN 0xBB750 is read from its start (docs/translation.md).
- Made with tools/make_app.py and launched with `open -a` (headless for the pictures): both reach their English title menus
  with the settings and memory cards of run.sh's folder. A windowed launch from a script stays paused at the warning screen
  until the window has the focus (the PC options' pause_in_background, on in this machine's settings).
- The in-play keys follow the game's own roles (its controller settings, type A), chosen by the owner: right mouse ready,
  left mouse attack (○), E action, Left Shift run, R reload (L1), Q ready forward (R2), Space ad-lib (□), M map (△), F appeal
  shift (L2), 1-4 the appeals (the right stick), O the pause menu (SELECT), Tab/Escape START (docs/controls.md). The pause
  menu's controller readout and File 1's options legend show the menus' keys (one picture serves both).

## Mouse overhaul, 2026-10-21 (branch `mouse`)

- Every menu is found each vertical blank from the game's memory and the pointer writes the menu's own cursor (no steered
  D-pad presses): the cursor follows in 25-75 ms. Design, engines and the screen-by-screen checklist: docs/controls.md, "The
  mouse in the menus". Checked in both games: title menu and submenus, character log (pages and tabs), options and all its
  screens, selects (File 1's difficulty too), status screen, pause menu, map's Cancel, Network Play by mouse alone to obsrv's
  login page, the browser, the software keyboard (File 2), collection (File 1; File 2's grid). Map / status / pause opened
  and left 5 times in each game.
- Not verified: the lobby after login (SELECT CAPCOM ID, SELECT SERVER, area menu, room list, RULE, a room, hints): built from
  the code (src/menus_lobby.cpp, cursor-engine overrides in config/file*.toml's netwk); needs a logged-in run with
  `BH_POINTER_LOG=1` (logs each menu's targets). A room's screen is File 2 only.
- Left open: File 2's collection questions and DATA CONVERT, the results screen, File 1's software keyboard (not run),
  windowed/fullscreen mapping checked by code only (presenter and mouse share PictureRect). Since done (2026-10-23): File 2's
  collection tabs, the map's wheel zoom and drag, and the difficulty's choice byte (the title state's 0xE in both games; File 1's
  difficulty has two rows, Easy and Normal, so one key move is all there is).
- Not started: the control features modelled on RaccoonRecomp's port (remappable mouse buttons and wheel, SDL3 gamepads with
  per-pad glyphs, Xbox button symbols option, Hold To Toggle, mouse acceleration/sensitivity, Compensate Game Deadzone,
  Cross in Game Menus check, a controller button for the PC settings, docs/CREDITS.md line). Already present: right mouse
  ready (R1), left mouse fire (circle) in play.

## Keyboard and mouse audit, 2026-12-09 (branch `input-audit`)

- Every screen of both games was driven headless (tools/input_audit.py: hover, corners, flick, wheel, drag, keys, Escape, right button),
  the native settings screens included; method, tools and what to re-run after online5 and file3-build merge: docs/research/input-audit.md.
  A by-hand list for a person: docs/input-checklist.md.
- Fixed: Combine's second choice follows the pointer; the difficulty box's Custom lights under the pointer and the four boxes keep their words;
  the Custom page opens with its first row marked and without the select's banner; S no longer starts a scenario from the Custom page; the
  pause opens on its first tab; M closes the map; the settings' scroll bar drags; Square clears a key cell and resets a row (a controller has
  no Del); the Camera tab names the wheel's zoom; swap shoulder moved off X (quick turn's key); HUD placement Edges now holds for every
  readout; every label and description of the settings fits (tools/ui_text_check.py).
- Not checked: the results screen (needs a finished scenario), File 1's software keyboard (the NET file flow sits behind a server), the
  town's item shop and box (a live server), the character log's scroll-bar drag (no known place for its position), a real controller.

## Controls pass, 2026-10-20 (branch `polish`)

- Escape in play is the game's own pause (SELECT's menu: game time stops; checked by a frame counter and in a window), Tab
  the status screen (START, the game runs on behind it). Scenes the game plays itself still take Escape as skip.
- The status screen's slots: hover moves the cursor, one click opens that item's actions; the actions, the pause menu's rows
  (per game), OPTIONS' list, Network Play's dialogs, manners screen and connection list, and the browser's pointer follow the
  mouse (both games). File 1's options and collection get the menus' keys (its title state is 0x200D5C).
- Since: the title's submenus (single play, character log, File 2's collection list), the collection's grid and tabs, and
  the browser's wheel scrolling take the mouse; File 1's title menu is told by the title menus' own state (the object count
  used before was 4 after a submenu, and the pointer was ignored).
- Left open: the status screen's SPECIAL and FILE lists' hover; File 2's scenario-select hint strip's white patch over
  'title' (not reproduced in any run here, headless or windowed, with a copy of the owner's save: a picture of it is
  needed); SCREEN ADJUST / EDIT NETWORK CONFIGURATION stay (docs/controls.md says why).

## The Metal renderer (branch `metal2`, runtime `biohazard-metal2`), 2026-10-21

The plan's fourth step. The runtime's GPU renderer draws through a device interface, OpenGL's or Metal's, with the same targets,
page tracking and texture caches (the runtime's docs/metal.md: the design, the options weighed, the numbers). Metal makes each
pixel's GS rules in its fragment shader on the target's own pixel, so none of OpenGL's copies of the target, extra passes or
batch breaks are needed, and the games' gsLooseFrameMasks and gsRoundedRegionBlends don't apply to it (it's exact either way).

**It's both discs' default now, at 4x** (`src/file1.cpp`, `src/file2.cpp`: `gsRenderer = "metal"`, `gsScale = 4`). OpenGL stays:
`renderer = hardware` in graphics.txt or `./run.sh file2 --gs hardware`; it draws by itself where there's no Apple GPU. A
graphics.txt from before (it said `renderer = hardware` and `scale = 3` whatever the player chose) takes the new defaults.

- The window is Metal's: a CAMetalLayer presenter draws the picture, the PC menus (F10), FXAA and the CRT filter; the render
  thread doesn't wait for the GPU to hand the picture over (the IOSurface hand-over waited about 5 ms a frame).
- Each draw's features get a specialised pipeline, made in the background: the zoo with zombies 4.8 ms of the GPU a vblank at
  4x where it took 8.2, every recording's pictures the same.
- Pictures: fifteen GS recordings at 1x against the software GS: 0-7% of the pixels differ, by 1 or 2 (OpenGL: 34-86%); File 1's
  cutscene and the network setup identical; Metal at 4x read at the GS's sample points as close.
- Speed and why 4x: docs/PERFORMANCE.md (the zoo with zombies 8-13 ms of the M4's GPU a frame at 4x, an estimated 14-22 on a
  base M1).
- Play at 4x: both discs from boot through the menus, selects, network screens to obsrv's login page (not logged in) and into
  their first scenarios at 30 frames a second, headless and in a window; Metal's API validation clean in those runs; the PC
  menus, FXAA, the CRT filter, v-sync and fullscreen checked in the window.
- Not done: the software GS's own stepping of colours and texture coordinates (single steps on scattered pixels at 1x, not
  cheap in a shader), WoC's levels and CTTR's races not in a recording (they keep OpenGL), a playthrough by eye in a window.

## The partners' AI (branch `ai`), 2026-10-21

Offline partners that fight what threatens the player, stay with them, look after themselves and obey the ad-lib commands,
without solving the scenarios for the player. A native director over the game's own AI (docs/adr/0002, docs/research/
partner-ai.md has every address): SINGLE.BIN's think, its perception and its item chooser are overridden (both games); the
game's AI does the work (routes and doors, attack routines, reloads, item use, helping the player up, Cindy's herbs), the
director (src/partner_ai_brain.cpp, pure, tested by `ctest`: tests/partner_ai_brain_test.cpp) decides what each partner
should be doing and puts it into the game AI's wants, plan, target and item check, and takes the pad itself to shoot its
target and to back away from enemies it can't fight. The Gameplay tab's Partner AI row (also on the Difficulty custom page) switches Original (the default) and
Improved (once "New"), with a switch for each ability (docs/adr/0002, "Abilities as switches"); and the item slots of the player and
each partner are rows too (docs/research/inventory-size.md). Only in single play: SINGLE.BIN's functions, which network play doesn't load or call; checked against the play
mode too. By default partners never pick up keys, event items or files (only weapons, ammunition and recovery items): the puzzles and
the scenario's progress are the player's; "Partner key items" can let them keep or hand them over.

Measured with `tools/ai_scenario.py SCENARIO New|Original --seeds N` (headless, the game's BH_AI_LOG telemetry summed by
tools/ai_report.py; docs/research/partner-ai.md has the tables):

- File 1, the bar, the player standing still while the zombies come (6 seeds, 240 s, means, Original / New): first partner
  attack after a threat 45 s / 0.8 s; the player's damage 3258 / 2135, below 30% 67 s / 7 s, downed 0.83 / 0.17; zombies
  killed 0.83 / 1.33; Mark never away from the player (the game's: 30% of the time), never downed; Cindy downed 0.17 / 0,
  her damage taken 1160 / 443 (she's sent to a safe node of the room by the game's own route code when a zombie comes; she
  shoves less: 59 / 13 damage, the one lower number, by design).
- File 2, the zoo, the player standing still 10 minutes: the game's partners wander off (85% and 75% of the time away) and
  the player is killed at 504 s; the new partners stay within 400, Mark kills the enemy that comes, the player untouched.
- Commands: with the new AI both partners are within 300 of the player 0.1-3 s after "This way!" or their name, in both
  games; the game's Mark ignored 7 of 10 calls in the bar, and in the zoo neither partner came.
- Partners never took an item that isn't a weapon, ammunition or a recovery item (the pick-up chooser is overridden).
- No fatal in any run since the sweep's function starts were merged (about 80 runs, 2-10 minutes, both games, both modes).

Left (next): Results vary a lot by seed: compare means over 6 or more. Not measured by a
scenario: following into another room (the game's follow plan routes to the player's room; the bar's back door walk ran
into a cutscene), healing the player when asked with "Help me!" (the game's own trade and heal plans run as they are), the
other File 2 scenarios. The director's own shots are less accurate than the game's attack routine (it can't see what's in
the line of fire), so it shoots only when an enemy is within 500 of the player.
## Community mods (branch `mods`, runtime `biohazard-mods`), 2026-10-21

Ports of Snippy's Outbreak ModernCam and RaccoonRecomp's REO-ModernCam, REO-FirstPerson, REO-Cheats and REO-GreatestHits-Cheats
(MIT, with permission; docs/CREDITS.md, docs/mods.md). File 1 only so far.

- **Done, File 1**: PC menus' Camera tab (View: Classic / Modern / First person, ModernCam's framing, look, aiming, crosshair and
  room settings) and Cheats tab (51 merged rows, each credited). Code patches are overrides (config/file1.toml), data cheats
  written each frame; cheats act only in single play (play mode 0x3065C2), every override runs the game's own in network play.
  Runtime: PS2_MOUSE_LOOK / ps2_take_mouse_motion, ps2_set_crosshair, setting headings and descriptions, --control window.
- **Checked in play** (headless, Metal 4x): Modern in J's Bar (mouse look, walking, aim with the gun following the pitch,
  crosshair, swap shoulder, walls, status screen, the zombie cutscene keeping the game's camera, 30 fps); First person (eyes,
  mouse look, walking, aiming along the 45 Auto's sights). Cheats: ammo (off 7->5, infinite, extra, max 99), one-hit kills
  (enemies' HP - 0x7FFF), enemies don't damage, both don't-become-a-zombie codes, infinite health for everyone, scenarios opened
  (all five, save word untouched), and the data cheats' values in memory (health, speed, giant, damage, gauge, files, results,
  points, unlocks).
- **File 2**: wired (src/file2.cpp, config/file2.toml; the single-play check 0x1AFB10, File 1's 0x1AF4D0's code, called from
  the death path at 0x6335B0). Seen in the zoo: Modern behind Kevin, the mouse turning it (50 degrees for 800 pixels), the
  wheel's zoom, First person from his eyes (turning and walking), infinite health (9999/9999 held), play mode 0. Not checked:
  aspect 0x2491FC, gauge maxima 0x738520, the object matrices 0x475300, aiming, the other cheats; the pale strip in the road of the zoo's
  first street (First person and Modern) was an authored gap in the room's model, filled by the port's data fixes (KNOWN BUGS.md). File 2's cut records start at the cut header's +0x30, not +0x34
  as in File 1 (fixed 2026-10-27: the cameras had read every cut's eye, target, field of view and mask 4 bytes off, and the
  artwork keeper wrote its masks over the next field). The collection's and scenario select's cheats aren't offered
  (File 2's save data is laid out otherwise).
- **Both games**: the wheel zooms the Modern camera in and out (0.35 to 1.8 times the framing's length; aiming keeps its own),
  and the boom stops short of floors and ceilings as well as walls (stairs took the eye through the floor above: the walls'
  collision leaves floors and ceilings out; tests/modern_camera_rig_test.cpp). The stairs fix isn't yet seen on real stairs.
- **Left**: cheats not yet seen in play: zombies don't move,
  escape time (no timer running in the runs), walk through walls, items, virus never up, L1+Select, zombie after death,
  collection opened, partners, Player 1 modifiers; item slot codes and Number Of Players not ported (ModernCam's reload is the
  game's own L1); J's Bar's restroom mirrors reflect the room in Modern and First person (docs/mods.md); the camera is not gated for network play (only the cheats are).
  The runtime build's VU1 translation step sometimes fails on a fresh build dir (its output folder made by another job): rerun.

## Widescreen, 2026-10-22

Both games are 16:9 by default (Display tab, graphics.txt `widescreen`). Hor+: the game's projection (SetPerspective, File 1
0x18F0E0, File 2 0x18F4C0; src/widescreen.cpp) gets its aspect times 4/3, so the view is wider and as high; the runtime shows the
picture 16:9 and the GS draws the 2D (GIF paths 2 and 3: HUD, menus, text, movies) into the middle 4:3 (hw/gs/gswide.cpp).
Seen in both games: title, Training Ground/zoo in play, the status screen, the pause menu; File 1's Modern and first-person
cameras; widescreen off is the old 4:3. Not seen: switching it live in the PC menus mid-game (ApplyWidescreen), the endings and
other Sofdec movies.

## Raccoon's features, 2026-10-22

Added to match RaccoonRecomp's Resident Evil Outbreak Recompiled:
- Display (runtime, both presenters): exclusive fullscreen, picture scaling (smooth, sharp, pixelated), brightness, gamma,
  colour filters (daltonization) and Reduce Flashing (a pixel brightens at most 0.1 a frame shown: gunfire's 187/255 jumps
  held to 26, measured on Metal and OpenGL). Exclusive fullscreen isn't seen (headless runs have no screen).
- Skip intro movies (src/intro.cpp): the main menu at 20 s in both games.
- Saves: the runtime backs the card up when a game starts (the newest 10); the launcher's Saves tab has profiles, portable
  saves and putting a backup back.
- F8: the Camera tab over the running game (the runtime's liveTab); Recenter (L3, C) and the Alt view (L3+R3, V).
- Character mods in the games (tools/bh_character_patch.py, a second --patch made at each start): the model over the
  costume's member of romdata.afs. Seen: Kevin as the Hello Kitty mod in File 2's zoo. A model bigger than the costume is left
  out: changing the AFS table's size crashes File 2's boot at 2 s (open).
- (Removed from this release, switch OO_LEON: `cmake -DOO_LEON=ON` builds him in again.) Leon S. Kennedy, File 1's ninth character (src/leon.h, tools/guest/re4_leon.py; his patch built from your RE4 disc into the
  RE4 pack's folder, or laid by a Studio build): his RE4 model with his jacket, his select figure (RE4's handgun stance) and
  portrait (RE4's Mercenaries art), his card and status name, his RE4 idle/walk/run/aim/shot motions, his RE4 voice for Kevin's
  ad-libs (lines picked by meaning: tools/guest/re4_leon_voice_map.py). He plays on Kevin's type (abilities, partners).
  Open: the ad-libs' subtitles still show Kevin's words (typed into 0x01FFFD20 from 0x1B331C's caller: its source not found
  yet); the release app doesn't build his patch (its builder doesn't carry the RE4 tools).
- Not done: ultrawide and HUD placement, the launcher's background video.

## The Mac apps

Two kinds, both from `tools/make_app.py` (each with SDL3 inside, the build's rpaths taken out, signed ad hoc):

- **For this Mac** (`python3 tools/make_app.py both`, on the Desktop): the disc's path and the English patch built at make
  time, the title logo as the icon. Make them again after a rebuild, a change to translations/, or a change of keys.
- **The release** (branch `release`, runtime `biohazard-release`, 2026-10-20; `make_app.py file1|file2 --release --disc
  ISO`, docs/RELEASING.md): Biohazard-Outbreak-File1-macOS.zip (32.8 MB) and -File2- (33.4 MB), with none of the disc's data.
  The first launch asks for the disc (the runtime's `--disc-check`: the file dialog, the disc checked, a wrong one said with
  why), then builds the English patch into the settings folder with the Python 3.13, Pillow and NumPy the app carries
  (docs/adr/0001), behind a window with a Quit button; it's built again when the app or disc changes or `bindings.txt` is
  newer. Checked from the zips as a new player (open -a, new settings folders): File 2 with File 1's disc (said: "it's
  another game's disc: it starts SLPM_654.28", forgotten), then its own disc (patch in 16-17 s, the English title menu); File 1
  with Quit pressed during the patch (no patch left, the disc kept), then the patch and the English title menu; a relaunch
  doesn't rebuild (5 s), a key rebound in bindings.txt does (a different patch); a run with /opt/homebrew,
  /Library/Frameworks, the repositories and the Desktop denied by sandbox-exec and only /usr/bin:/bin builds the same patch.
  Needs macOS 26: the program and Homebrew's SDL3 are built for it (an older target needs SDL3 built for it). With the disc
  in ~/Documents, macOS asks whether the app may access the Documents folder as the patch is built (seen, not answered: the
  checks above used a link to the disc outside it). Not tried: Gatekeeper's approval of a downloaded copy (Open Anyway), on
  another Mac. The repository's own copy of the runtime (`ps2-native-runtime/`) hasn't got `--disc-check` yet.

Both keep their settings, key bindings and saves where run.sh's runs do (~/Library/Application Support/PS2 Native
Runtime/SLPM_654.28 and SLPM_656.92). Options can be passed for a test run:
`open -a "Biohazard Outbreak" --args --run-seconds 60 --snapshots DIR --snapshot-at 50`.

## English patch (branch `translate`, runtime `biohazard-translate`)

`./run.sh file2 --english` builds `build/english-file2.patch` from your disc and `translations/file2/*.tsv` (my own English,
keyed by unit ids) and plays with it (runtime `--patch`). File 2's text is all in English: menus, dialogs, item names and
descriptions, FILE documents, place names, room messages, subtitles, all 15,871 speech lines, the epilogue, the network
screens and the browser's pages (22,027 of 22,206 units; the other 179 are kept Japanese on purpose: the handle-name word
filter, the name entry's kana tables, puzzle letter grids). Wording is device-neutral (save data, Confirm/Back).
`./run.sh file1 --english` does the same for File 1 (branch translate-file1): 12,621 of 13,299 units, the other 678 kept
Japanese on purpose (word filter, kana and keyboard tables); File 2's English is used for the lines both games share. The
pictures with Japanese or PS2 buttons are redrawn at build time in both games, those with buttons (and the fonts' button
glyphs) in two variants: key caps while the keyboard and mouse were used last, PS2 symbols with a gamepad (patch version 2).
Details, window widths and what was checked in play: docs/translation.md.
The save dialogs say nothing of the PS2's memory card (branch `slots`): no slot, port or "PlayStation 2 memory card (8MB)"
line in either game. Those lines are written `{drop}` and taken out of the dialogs' line tables at build time, the slot
number with them; the NET file screens' header reads "NET File". With the one save location the games never ask which slot
(seen in play: saving, loading, autosave, Network Play's NET file). docs/translation.md "Save dialogs".

## Separate volumes and the 120 frame note, 2026-12-25

The Sound tab has a row for each class: **Music level**, **Voice volume** and **Effects level** (0 to 10; 10 is the game's mix, and the
defaults leave the WAV sample for sample as it was), beside the finer buses' rows and the game's own Music and Effects volumes
(which are not clean classes: File 1's Effects volume also lowers the voices, File 2's Music volume also lowers the effects).
docs/sound-mix.md has what each bus carries, with the decompiled calls that show it; `tools/sound_mix_check.py` measures each row on
both games (headless, lockstep, `--audio-dump`); `ctest -R sound_mix`. Weapon and enemy sounds were not heard in either replay, so
those two buses are checked by the class table only. docs/research/sixty-fps-120.md says how the 60 mode works, why more halfway
pictures are not a small extension (a step has two blanks and pictures are shown at blanks), what assumes 30 steps, and the order to
do 120 in; File 2's 60 mode shows 0.97 pictures a blank, and its step-for-step sameness with 30 is not yet established.

## 60 fps animation (File 1, experimental), 2026-10-27

The PC menus' Display tab, "60 fps animation", off by default (HANDOFF_TODO item 8). The game keeps its 30 steps a second;
before each step's picture the game's own draw phase draws a halfway one, every skeleton's bones, the room's objects and the
camera put halfway between the last step and this one, then put back (`src/sixty_fps.h`; the design, the evidence and the
measurements in docs/research/sixty-fps.md).
- Verified: 60 pictures in 60 vblanks a second in the bar (`--fps`); a GS recording of play has 22 distinct pictures in 22
  vblanks (11 with it off) and the motion spread evenly over them; a second draw phase changes only drawing state (packets,
  the texture manager, vertex rings, DMA counters), compared byte for byte in the idle bar and with the zombies in; the status
  screen and pause menu as before; `ctest -R sixty_fps_blend`.
- Cost: the drawing doubles (the bar's VU1 thread 265 to 526 ms a second, the render thread 164-183 to 320); steps late for
  their halfway picture get none, so a loaded Mac falls back toward 30 pictures, not slower play.
- Known issues: particles, blood, muzzle flashes and the 2D still move 30 times a second; File 2 not done; scene cuts and a
  window not checked by eye.

## Any brain on any body: the Studio's RE4 enemies (File 1), 2026-10-27

The Studio's Library lists RE4's Ganados (29 distinct bodies of re4_enemies.json's 70 types, plus Dr Salvador) beside Outbreak's enemies, and any
zombie's inspector chooses its body (its own or an RE4 one) and its brain (Outbreak's or the Ganado's; on Outbreak's, how it dies). The build gives
each choice a free zombie class (`tools/bh_enemy_brains.py`: a class with a model slot of its own in the submain overlay's class table that no
scenario places), builds the body into its E01 model from your RE4 disc, points the placements at it and writes brains.txt and the em10 pack to the
RE4 pack folder, which the runtime now finds without $BH_RE4_PACK (`src/re4_pack.cpp`: the launcher's Packs/re4). Checked in the bar through the
Studio: an em10 villager (class 19, an RE4 body) and a bar zombie on the Ganado's brain (class 21) came in and grabbed and held Kevin. Not checked
in the game: Outbreak's brain on an RE4 body, the "dies as" choice, File 2 (not made for it).

## RE4's Ganado at doors and windows (File 1), 2026-10-27

The Ganado (packs/re4/re4_ganado.h) takes on the Studio's RE4 doors and windows as em10 does, from its walk: when the walls have held it
back (HoseiCnt, counted from the game's collision), a closed door in front (em10DoorOpenCk, its geometry `re4::DoorAhead`, shared with
Outbreak's zombies) is bashed with the player within 5 m (DoorAtk 0x3D: motion 0x79, rattled on the sequence's 0x20 keys, kicked open on
its hit key) or opened from its side; a window it would cross (em10WindowCk) is climbed through (ClimbOver 0x3C, motion 0x1F: 1866 mm),
or jumped down from when the floor 1000 mm beyond is more than 500 mm lower (JumpDown 0x43: 0x23, the fall, the landing 0x25 and its
sound). Seen in the bar (headless, scratch builds; pictures in the scratchpad's evidence/ganado_*.png): a bash and the door open with
Kevin 2 m behind it, the door opened without a bash with him 6.6 m off, the climb through a window, and the jump down from a window
on a 100 cm Studio floor box; Original game on, nothing of it runs. Fixed on the way: the RE4 pack's sequences were read with the PS2
key's bytes in the wrong order (every Ganado motion with a sequence stood near its first frame, its free bits were the frame's high
byte); the objects' walls pointer (0x23BD50) held another file once an RE4 enemy was loaded, so no door's or window's walls moved (now
the game's own collision state at 0x3938C0). Not yet: WindowAtk (every window placed is broken), racks in the way, ladders, a door
broken to pieces, the voices.

## RE4's enemies by module, and em25's Plaga (File 1), 2026-10-28

RE4's enemies are brains by module (re4::Enemy, packs/re4/re4_enemy.h; re4::Ganado is em10's), each module's pack its own folder in the
RE4 pack loaded on first use (src/re4_enemy_packs.h), brains.txt at the pack's top naming a class's module (an old em10/brains.txt
still read). The first new module is em25, the Plaga (packs/re4/re4_plaga.h): grown out of a carrier's neck when it's killed, by em10's
rules (the Studio's "Villager with a Plaga": em10ChgParasiteCk, half the time, two in a room at most), riding its host and biting from
its shoulders or spitting poison (ParasiteAtk), and when its host dies out onto the floor, crawling, leaping and biting the player's
face, dying by itself after 900 frames. It has no Outbreak record: the runtime moves it and draws it as RE4's own model
(Re4Effects::ShowPosed, em25/model.efm). Seen in the bar (headless; pictures in the scratchpad's evidence/plaga_*.png): its host's head
burst and the Plaga out of the neck, its bite from the shoulders and its spit each taking 800 of RE4's points (Kevin 2300 -> 767),
out onto the floor when its host died, a face bite in an earlier run (500 and the drain); Original game on, nothing of it runs. Fixed
on the way: RE4's effects keep each pack's texture and model ids (em25's sets drew em10's pictures), and big model draws go out in
packets the game holds (the Plaga's 2450 triangles overran them and drew garbage). Also: the flash (em10DmSetWep23: Dm_Flash, and it
kills a Ganado whose Plaga is out) and the incendiary's fire on a Ganado (Re4Enemies::InFire, em10DmCk's fire branch, Dm_Frame).
A Plaga on the floor takes its dead host's record as its body (docs/research/re4-enemy-roster.md, "The floor Plaga on its host's
record"): the record's place, facing, life and hit spheres are the Plaga's, the host drawn lying where it fell, the player's gun
tilted down at it; its hits are em25DmCk's (twice the weapon's life, a flash its death). Seen in the bar: Kevin's .45 hit it twice
(1000 -> 280 -> -530), it died and gave the record back. Its turning to and fro is fixed (a motion with no root keys took back
the turn of the one before: MotionPlayer::Set). Not yet: the flash on it seen in the bar (no flash grenade in Kevin's hands there),
its effects on its own parts and its tentacles, the player's own bite motion (he plays the strangle), the Ganado's own Plaga
(pCore).

## RE4's Ganado with the village's weapons, the dash and the running grab (File 1), 2026-10-27

The Ganado (packs/re4/re4_ganado.h) holds em10's village weapons as em10.cpp does (em10WeaponSet's grips; the Studio's "Villager with a ..."
looks, tools/guest/re4_costumes.py): the hatchet, sickle and bucket swing (AxeAtk), the pitchfork thrusts (SukiAtk), the torch sets the player on
fire (TorchFrame: 10 of his life a frame for 50), each with em10's attack checks, hit spheres (380, by rank) and the room's shared waits; the
hatchet, sickle and bucket are thrown (ThrowAxe) and the dynamite lit, thrown and going off (BombIgnition, ThrowBomb, a fuse burning in the hand),
flying as RE4's cEmWep (packs/re4/re4_thrown.h, drawn from the pack's em10/weapons.efm by Re4Effects::ShowModel; the hand's copy is on a
weapon node of every RE4 body's model, hidden once it's out of the hand); a weapon is let fall when the Ganado is knocked down or dies. The dash
(em10DashCk, Dash) and the running grab (DashCatch). Seen in the bar (headless; pictures in the scratchpad's evidence/ganado_*.png): the
pitchfork's thrust and the hatchet's swing (Kevin 2300 -> 1572 a hit), the sickle's (380), the torch's burn, a hatchet thrown into Kevin
(380), dynamite thrown at him (1200, left 1) and its blast killing a sickle Ganado, its sickle dropped, the dash and the running grab into the
strangle; Original game on, nothing of it runs. Not em10 village's, so not made: shields and the bowgun (the zealots' modules). Not yet: the kick
prompt (it needs the player's side: an action button and his kick), Bombhold, the spare weapon picked up, a weapon or the dynamite shot out of
the hand, the player's damage reactions, the blast on Outbreak's own zombies. Packs built before this have one node fewer: rebuild through the
Studio.

## RE4's crows, bats and snake (em23, em29, em24), 2026-10-28

Three small enemies on their own brains, each doing only what RE4's own code reaches (re4_crow.h, re4_bat.h, re4_snake.h):
- **Crows** peck about on the floor, take off when the player comes within 5 m, and circle 8 to 12 m over him for good. A hit
  shoots one down, dead or flapping back up. They never attack. Indoors they rise through the roof: Outbreak's rooms have no
  ceilings.
- **Bats** wait on the floor or the ceiling, fly about him and shy off within 60 cm. A handgun leaves one at 1, a second hit
  kills it. A dead bat comes back at its start while another lives, until ten have died in the room. They never attack: RE4's
  AtkDash and AtkRush are unreachable, in the decomp and in the PS2 module alike.
- **Snakes** spring out of an opened box and bite (100, never his last), or slither about free. Any hit kills one.
- **Unreachable in RE4, not ported:** the crows' corpse landing, the snakes' coiling and the bats' attacks. The evidence is in
  docs/research/re4-enemy-roster.md.
- **Seen in the bar** (headless; pictures in the scratchpad's evidence/crow_*.png, bat_*.png, snake_free.png): each did the
  above, the snake's bite took Kevin from 2300 to 2108, and each died by RE4's rules. With Original game on, none of it ran.
- **Framework added for them:**
  - the game's own off-the-floor flag (+0xBA5) for flyers;
  - the hit spheres kept to a brain's count by an override of 0x5AB840;
  - node sets for swapped models (the crow's wings);
  - the placement's set and flag (re4_set, re4_flag);
  - World::RoomCountOf, Kin and RoomSound;
  - Enemy::Hidden and Scale;
  - re4::Rnd, RE4's random byte.
- **Not yet:** their effects, the snake's dropped egg, RE4's breakable crates and barrels (which will open the snakes' boxes:
  Snake::Release).

## RE4's Regenerador (em36), 2026-10-28

RE4's Regenerador as an Outbreak enemy (packs/re4/re4_regenerador.h, em36.cpp's rules: the Studio's "Regenerador" body). It walks
and runs at the player, swings an arm (780 of RE4's points), grabs and bites him (20 a frame while he mashes; the death bite), or
stretches an arm to reel him in; a heavy hit, or one light hit in ten, tears off the limb it lands on and the stump grows back
(the head and the torso in 450 frames by themselves, the arms and legs by their routines); without a leg it crawls and bites from
the floor. It gains a point of life a frame. Its life is the sum of its Plagas (three to five of 1000), and a rifle shot through
the thermal scope that meets one kills it (the last one, the Regenerador). Its hits are resolved on its own parts: the shot's line
(the shooter's facing and gun elevation) met with em36's hit capsules. Its limbs are models of their own, each whole or as its
stump, built into its body as node sets (128 nodes, three meshes of 32 matrices or fewer) and shown by its brain.
Seen in the bar (headless; pictures in the scratchpad's evidence/regenerador_*.png): it walked at Kevin, grabbed and bit him ("hurts
the player 20" a frame, 2300 to 286 in 2 s), swung its arm (2300 -> 805), lost its torso to his .45 and grew it back 15 s later
(its model sets 0xaaaa -> 0xaaac -> 0xaaaa), lost its left arm and grew it back (RegeneArm), and died to his .45 with its life
not topped up (3 0, its death model shown). Original game on, nothing of it runs. The weak points are tested offline
(re4_ganado_test's RegeneradorWeakPoints): the weapons side has no Infrared Scope yet (BH_RE4_THERMAL_SCOPE=1 stands for it) and
the bar's scenario has no RE4 rifle.
The Iron Maiden (em36 types 2 and 3: the Studio's "Iron Maiden" body) is the same brain with RE4's type branches: it never
runs, stabs with its spines where the Regenerador grabs (SpineAtk: its 14 spine parts grown out three to eight times, 780 of RE4's
points), reels the player onto them from range (SpineCatchHit: 1100), crawls and stabs from the floor (D_Walk, D_SpineAtk), and its
spines jerk out as it flinches; its life is all five Plagas (5000). Seen in the bar: life 5000, its stretched grab, its spine stab
(2300 -> 805, then 805 -> 0), the arm swing, its torso lost, the spines out in a picture (evidence/iron_maiden_spines_out.png).
Both types share the Iron Maiden's skeleton (the Regenerador's 46 bones are its first) in one layout of 122 nodes: a model drawn
from more than 128 overran the PS2's 16 KB scratchpad (164 crashed the draw at 0x70004000).
Not yet: the jump from ledges and the climb over fences (no
such collision kinds in Outbreak's rooms), doors, the thermal view of its Plagas (not drawn), its tentacles and the effects on its
own parts, the Iron Maiden's spine grab seen in the bar (its stretched grab missed), the player's own em36 hold motions (he plays the Ganado's strangle), the death's sinking squash (it sinks, unsquashed).

## RE4's Novistador (em2d), 2026-10-28

On its own brain (packs/re4/re4_novistador.h), on the floor: it stalks unseen (RE4's camouflage, shown or hidden), slashes,
spits poison, leaps to knock the player down or onto his face (he mashes to tear it off), and bites his head off when he's
weak. Its 91-bone body is built as two meshes. Seen in the bar (headless; evidence/novistador_bar.jpg): each attack hurt
Kevin by RE4's numbers and it died by RE4's rules. With Original game on, none of it ran. The winged kind flies, dives onto
his face and is shot down in one hit (evidence/novistador_flyer.jpg). It walks walls and ceilings and drops onto him, on a ray
test against the room's collision and ceilings built from the room models (evidence/novistador_wall_ceiling.jpg). Not yet:
the kick off his face (no action button), JumpDown (ledge attributes), its effects. Details: docs/research/re4-enemy-roster.md.

## RE4's Armadura (em3c), 2026-10-28

The suit of armour with a Plaga in it, on its own brain (packs/re4/re4_armadura.h): it swings and kicks, its head bursts and the
Plaga grows in its place (RE4's cObj16 heads ported as re4_obj16, drawn as RE4's own models), and it falls apart when it dies.
Seen in the bar with pictures (evidence/armadura_*.jpg). Not yet: the ambush grab (no action button), doors, its effects.

## RE4's Colmillos (em22), 2026-10-28

The wolf-dogs run on their own brain, re4::Colmillo (packs/re4/re4_dog.h), with em22.cpp's routines.
- **Its routines:** the hunt, the leap and the bite on top of the player (his mash, a failed mash bitten harder, the kill at 1),
  the parasites' lash, its reactions by weapon, its death.
- **Its body:** built into a zombie's model (33 nodes; a mesh draws from 32 node matrices at most, so its back plates are
  weighted to their parents).
- **The Studio:** its body picker calls it "Colmillos", and the brain comes with the body.
- **Seen in the bar (headless; pictures in the scratchpad's evidence/colmillos_*.png):**
  - three dogs hunted Kevin;
  - one pinned and bit him (2300 -> 1179, then 200 of RE4's points for a failed mash), and another killed him at 1;
  - pistol hits made them flinch, and a kill blew one away and its corpse sank.
- **Original game on:** none of it runs.
- **Not yet:** the parasites drawn (the lash hits unseen).

docs/research/re4-enemy-roster.md has the details, and why it's hosted as a zombie (kind 1) and not as Outbreak's dog.

## Release 0.2.0: Mac, Windows and Linux (branch `release-0.2.0`), 2026-12-01

The project is now "Biohazard Outbreak PC". Branches merged: port-intel-mac, port-windows-runtime, port-windows-game,
port-linux, port-launcher and port-fonts. Four downloads, each the Qt launcher with both games (docs/RELEASING.md): a
universal Mac app, a Windows x64 folder, and Linux x86_64 and arm64 folders (`tools/make_linux.py`, new). Fixed on the
way: the RE4 pack is found on Windows and Linux (the runtime gives games its settings root, `ps2_settings_root`), the
network log no longer says "the Mac's network" everywhere, the Windows folder carries the new fonts' licences, and the
Mac app carries the Qt it was built with (qtbase 6.12.1 built universal from source).

Checked headless on an M4, every game run from the title into a scenario in play with sound (`--audio-dump` RMS in the
thousands, peaks at full scale). Keys: Escape at 20, 27, 34, 41 s; E at 52, 56, 61, 65, 69, 73 s; then File 1 Escape at
90 and 100 s and W at 118 s, File 2 W at 100 s, D at 110 s, W at 112 s. Evidence: the side-session notes'
evidence-release/.

| System | How | File 1 | File 2 |
|---|---|---|---|
| macOS arm64 | build, Metal at 4x | bar in play, 29.3 fps | Training Ground in play, 29.5 fps |
| macOS x86_64 | build and the release app's Intel half, Rosetta 2 | bar in play, 29.1 fps | Training Ground, 29.6 fps (app: 29.3) |
| Windows x64 | the release folder under Wine 8.17, OpenGL | bar in play, 27.9 fps | Training Ground, 28.6 fps |
| Linux arm64 / x86_64 | the release folders in the Lima VM, llvmpipe at 1x | bar in play, 22.3 / 20.2 fps | Training Ground in play, 22.5 / 22.7 fps |

The Linux frame rates are low because another agent's compilers kept the VM busy (load average above 20); the Linux
port's own runs on an idle VM gave 26-29. Key times were stretched (twice as late; File 2 a longer script with more E presses).

`launcher_test` passed for both games on each system: on the Mac in English inside the unzipped release app (its own
Python built a patch identical to the repository's), on Linux in English with the system's Python (the free fonts work),
under Wine in Japanese. ctest and the runtime's own tests pass on every build; `ps2_platform_test`'s thread-time check
fails when the Mac is overloaded (it passed when the load fell).

Not tested: a real Windows PC (and the English patch step on Windows: Wine 8.17 lacks `ucrtbase.crealf`), a real Intel
Mac and its GPU, real Linux hardware and GPUs, controllers, sound devices on Windows and Linux, online from Windows or
Linux. Linux builds need glibc 2.43 (Ubuntu 26.04).

## Linux (branch `port-linux`), 2026-12-01

Both games build for Linux on x86_64 and arm64 with clang (docs/building-linux.md; the runtime's side in
ps2-native-runtime/docs/linux.md). In a Lima VM on an M4 (Ubuntu 26.04, Mesa's llvmpipe drawing on the CPU, headless), each
game on each architecture reached a scenario in play with sound at 26-29 frames a second. Not tried: a real Linux PC or GPU,
a window, sound through a device, controllers, online. The English patch builds on Linux since the free fonts (0.2.0).

## Saving time: scenes and room changes (branch `oo-skip`), 2026-12-25

- Already there: START (Escape, Return, Space, E, Tab) skips movies and cutscenes; Gameplay > "Skip intro movies" (src/intro.cpp);
  Comfort > Saving time > "Hold any button to skip" (src/comfort_skip.cpp: hold any button or key for a second, a "Hold any button
  to skip" box with a bar drawn in the game's own style); "Door animation speed"; "Fast-forward key" (G, offline play).
- Checked: the hold-to-skip works in File 1's scenario opening (credits, then the scene) and File 2's opening scene: a scripted
  hold sends START, and the scene ends sooner (File 2: 9.8 s with two holds against 18.8 s; File 1: 16.7 s after the scene began
  with two holds, still running 158 s in without them).
- New: Comfort > Saving time > "Quicker room changes" (src/comfort_rooms.cpp). A door's fades (the decompilation's
  `GamePhase_ChangeRoom`: the fade out of `LevelFade_ToColour(0x20)` that step 1 waits for, and the fade in of
  `LevelFade_FromColour(0x78)` that runs on while the game plays) are made four times as fast, by raising the fade's step after
  the game has started it. File 1 and File 2: the door to play takes 12 frames instead of 24 (30 frames a second).
- Hold to skip is now off online (it was not checked before); both options act in single play only (`SinglePlay()`, the play mode
  byte), because online each player's game has to take the same time over each scene. The decisions are in src/saving_time.cpp,
  tested by tests/saving_time_test.cpp.
- Not done: the scenario end's 80 frame countdown (`ScenarioEnd_Countdown`), the 16 frame message fades and the title's 160 frame
  logo are left as they were (a game over wait, a cutscene's own fade and a START-driven screen: no loading screen in them).

## In progress

- Speed (2026-10-17): zoo 6 to 15 fps, Training Ground 24-26, loads 3 to 14+; fixes in the runtime (EFU in the VU1 translation, pixel-overlap batching); details in docs/TEST_REPORT.md. 30 in the 3D scenes still needs fewer destination copies (Metal renderer).

- Sound in play (SEs, BGM past the title and menus) unchecked by ear; the mix and reverb against a console aren't compared.

## Still to do

- Online after login (docs/network.md): the lobby works (the owner's run); the game server (8590), rooms, handle name and
  chat untried since its missing call was added. Network Play connects without the configuration list (skipped, as is the
  settings editor that froze the game).
- Sofdec movies: the opening plays; check the other 20 .sfd files (NETBIO01.DAT's adxsnd.afs: PS2demo01.sfd, the endings,
  PS2continue.sfd), and the title screen after the opening.
- PC texts (the game's button glyphs and its Japanese menu text said for a computer), the PC menus' game settings; mouse aiming
  if the game has a use for the right stick.
- The native renderer: Metal is the default (above); a playthrough by eye in a window, and the slower Macs measured.

## Notes

- `tools/xref.py`, `tools/callers.py`: where code builds an address; a library's entry points.
- `tools/pointer_functions.py`: functions reached only through tables of pointers (the game's state handlers): the
  recompiler starts functions at calls, so the run stops with "not a function start". It finds data words that point at a
  prologue and code after zero padding that follows a JR RA, and writes them into the config's `extra` lists (`--write`).
  Run it, rebuild, run again until no start is missing.
- A trace build (the runtime's PS2_TRACE_ENTER; `cmake -S . -B build-trace -DCMAKE_C_FLAGS=-DPS2_TRACE_ENTER
  -DCMAKE_CXX_FLAGS=-DPS2_TRACE_ENTER`): function entry counts to $PS2_TRACE_FILE at the end of a --run-seconds run,
  $PS2_TRACE_ARGS (entries with their argument registers), $PS2_TRACE_FIND=LOW-HIGH (entries with an argument in a range),
  $PS2_TRACE_WATCH=ADDR[:BYTES] (stores into a range, with the guest's call stack), $PS2_TRACE_POKE=S:ADDR=VALUE. It's how the
  movie's missing decoder thread was found.
- `work/` (ignored) holds files extracted from the discs for analysis.
- REOF2 (no licence) is read-only reference; reo (MIT) may be used with credit; libthanatos and OBTool are GPL (read-only).

## Intel Macs (x86_64), 2026-12-01 (branch `port-intel-mac`)

Both games build as x86_64 programs (`build-x86_64/`, docs/building-intel-mac.md) and, run under Rosetta 2 on an M4, reach
their title menus and play into a scenario (File 1 J's Bar, File 2 the zoo) at 30 frames a second with sound (the runs'
`--audio-dump`), on Metal and, for File 1, on OpenGL. `tools/make_app.py --arch x86_64|universal` makes Intel and universal
apps. Not done: a real Intel Mac (its AMD or Intel GPU gets the OpenGL renderer), a release for Intel (the bundled Python's
Pillow and NumPy are arm64 only), the launcher bundled universal. The recompiler now writes r0 read as 64 bits as a 64-bit
zero (a 64-bit shift of an `int` 0 was undefined C).

## Camera extras (branch `camera`), 2026-10-23

Three optional Camera tab rows, described in `docs/mods.md` ("Three optional camera rows"): Wall probes (on), Look-angle boom
(off), Crisp stops (off). Unit tests in `tests/modern_camera_rig_test.cpp`; checked headless in J's Bar (pitch, a 30-step turn
and a walk-stop-turn, each with the row on and off). Not judged in a real window: whether Look-angle boom and Crisp stops feel
better is a playtest question, and the wall-flash that Wall probes should prevent was not seen without them.

## RE4 weapons, 2026-10-27

RE4's 43 weapon items read from its disc (tools/guest/re4_weapons.py, .json); Outbreak File 1's weapon data found; the Red9 in
place of the Outbreak scenario's HANDGUN (tools/guest/re4_weapons_outbreak.py: model on the floor and in the hand, magazine 8,
240 a hit), seen in J's Bar. RE4's reload, fire gate and head rules are native (src/guest_weapons.cpp). Replaced: Red9, Shotgun,
Broken Butterfly, Matilda, TMP, Punisher, Killer7, Rifle, Rocket Launcher. New item kinds of their own
(tools/guest/re4_weapons_kinds.py): Blacktail, Striker, Riot Gun, semi-auto Rifle, Handcannon, Chicago Typewriter and the
Combat Knife (melee), each hitting in the game and all but the semi-auto Rifle seen in the hand. Each has an icon of its own; the Studio's Library puts them down. The Mine Thrower works as RE4's (darts that stick, beep and blow up after RE4's timer), with Mine-Darts. RE4's own ammunition (Handgun Ammo, Shotgun Shells, Rifle Ammo, TMP Ammo, Magnum Ammo, Handcannon Ammo, Chicago Typewriter Ammo) are pick-ups of their own kinds with RE4's models, icons, names, descriptions and box counts, reloading their guns beside Outbreak's rounds; the engine now reloads a gun from any of its kinds of rounds and loads model files past 0x180000 bytes. RE4's Hand, Incendiary and Flash Grenades are thrown, bounce and go off with RE4's rules, effects, sounds and reach (a native sweep for their blasts). RE4's herbs (green, red, yellow and their mixes) and First Aid Spray heal by RE4's amounts scaled to the character, mix by Combine, and raise the maximum as RE4's yellow mixes do; each scenario's model file gets only the RE4 kinds it can show, in a 28 MB models' heap in the runtime's extra main memory (every RE4 kind in one room fits). File 2: wired (docs/mods.md, "RE4 weapons and items: File 2"): in the zoo the Red9 is picked up, shown with RE4's name and model, fired and reloaded by its RE4 rules; the all-items build, the whole-magazine reload, grenades and the Mine Thrower, and the Studio's Library are not done there yet.
docs/research/re4-weapons.md has the evidence.
