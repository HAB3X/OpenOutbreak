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
