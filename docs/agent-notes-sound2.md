# Agent notes: sound2 (branch sound2, worktree ~/Documents/bh-sound2)

Items: the jukebox (music per room from the disc's tracks) and 192 (paused music never continuing under movies and cutscenes).
The audio cues (64), the buses and device (107) and the mix check (22) were done by the agent "sound"; not redone here.
Branch base: 7c3710b (the lead's base code: Hud, settings, rules).

## Jukebox (src/jukebox.cpp, src/jukebox.h)
- Music is stream 0 of the game's ADX player. `request_stream_or_prior_transition(stream, track, partition)` (File 1 0x1b87f0, File 2
  0x1b9800) starts it; track = a file number of partition 0, which is bgm.afs inside NETBIO01.DAT (File 1: 80 files, the 76 byte ones are
  stand-ins; File 2: 96 files, with names such as stg_00a, aseri_01).
- The script op 0x70 (Scr_PlayMusic: File 1 0x65d5f0, File 2 0x66eb00) is the only caller the jukebox changes: it sets a flag, and the request
  override swaps the track while the flag is set. Menus, results and the online lobby keep the game's music.
- The room is the options record's +0x1A (scenario) and +0x1C (room): File 1 0x306590, File 2 0x3137a0.
- Rows (Sound tab, "Jukebox"): "Music in this room" (kept per room in jukebox.txt in the settings folder, by track name),
  "Music in every room" (saved in options.txt like any row), "Room music choices" (Forget all).
- The track list and lengths are read from the disc at start (AFS tables, ADX headers) so it works with one disc.

## What was found while checking (2026-12-08)
- The track list is read from the disc on the game's first frame, not at start-up: the runtime reads the settings before it opens the disc
  (boot.cpp: extraPatch, then MenusInit, then DiscProblem opens the disc). Both rows are kept by the jukebox itself in jukebox.txt in the
  settings folder (the runtime's own saved choices are matched to the choices at the first vblank, too early for a list read from the disc).
  jukebox.txt lines: `scenario room trackname` ("0 0 name" is the every-room choice, name `-` is silence).
- Verified in a real run (File 1, J's Bar): the room's script asks for track 39 (op 0x70) and, when the zombies come in, 42; with "Music in
  this room" set to m0007 the stream's track word (File 1 0x48BFB4) read 7 after the second request, and stayed 7 through the door into the
  next room (the game keeps a stream going until a script asks for another). File 2: the zoo's first room (scenario 40, room 3) asks for 66.
- The tools' menu walk needs one more key since the lead's Difficulty screen: S (START) after the character (File 2: after the partners).
  tools/jukebox_check.py and tools/hold_run.py do it for runs that must be started on a loaded machine; hold_run.py keeps one game
  open for keys to be sent to its FIFO (one game slot for a whole session).
- Machine load: with 20 game runs waiting for three slots, the first scenario load took over five minutes. ai_scenario's waits (240 s) gave
  up; jukebox_check.py waits up to 25 minutes.

## 192: paused music under movies and cutscenes
- How the game pauses music: ADXT_Pause on stream 0 (pause_ADXT_channel(0), `active` set) and the module's command 2 with 0 stops the stream's
  output (cri_adx.cpp RnaReceive, PsmStop: the converter stops, the mixer takes what is already converted and then writes zeros: the module's
  own behaviour, as read). A resume is command 2 with 1.
- The jukebox never starts music under a cutscene, movie or the status screen: a track chosen in the settings is started only when the
  play task runs with no cutscene or status task in the task list (src/jukebox.cpp InPlay), and kept until then.

## Checked in real runs (both games, headless and muted; tools/jukebox_check.py)
- File 1, J's Bar: the room's own music plays track 39; "Music in this room" set to m0007 in the pause's Audio tab: when the pause closes
  the stream plays track 7 (log "jukebox: room 1/1 now plays 7"); the choice is kept in jukebox.txt ("1 1 m0007").
- File 2, the zoo's first room: the room's own music is 66; set to stg_01a the stream plays 16; kept ("40 3 stg_01a").
- When the zombies come in (script asks for 42) the chosen track stays (the request is swapped), as seen before the Apply was moved.
- Found while testing, not changed (it is the pause's own code): after the pause has been closed once through our screen, the next Escape
  was ignored in two of three runs (4 tries, 5 s apart), so the check's "Original again" step could not be made; the earlier manual
  runs opened it again after several presses. The jukebox's track start does not depend on it.
- The first version drew its start from the Hud's drawing functions, which are skipped while NativeSettings::Open() is true; the pause
  closing did not clear that for a long time, so nothing started. It now runs from mods.cpp FrameEnd (one line) and checks the task list.
- Not done: Silence and Forget all were not run in the game (the code paths are the same map; unit-simple but unseen), no pictures of
  the main menu's Audio tab (the same rows; the pause's pictures are in the review folder).
- 192 (paused music): no engine fault found by reading the module's pause path and the stream commands (File 2 run with --log iop: each
  stop of stream 0 is followed by a start only when the game asks); not measured by bus (sound's PS2_AUDIO_LEVELS is in its branch and was
  not available here), so "music never continues under a cutscene" is only argued from the command log, not measured.

## Hotkeys
None: the jukebox has no key of its own; everything is a row in the Audio tab. (grep for getenv and function keys in src/jukebox.*: none.)
Rows added: 3 (of the 192 the runtime allows).
