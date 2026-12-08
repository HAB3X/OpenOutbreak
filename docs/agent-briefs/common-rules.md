# Rules for every agent (owner's, 2026-12-08)
Project: OpenOutbreak, a native PC port of Resident Evil Outbreak File 1 and File 2. Repo ~/Documents/biohazard-outbreak-mac, branch
openoutbreak-launcher; each agent works in its own git worktree cut from it (symlink or copy the untracked work/ folder and local.json,
configure and build into your own build folder). The full to-do list is ~/Documents/biohazard-outbreak-mac/docs/HANDOFF_TODO.md.
- No AI, Claude or Co-Authored-By mention anywhere; commits are authored by the repo's configured HAB3X user, messages in plain words.
- Run any game muted (--mute) and headless unless a picture of a window is needed; close it afterwards; never run a game window while the
  owner uses the Mac.
- Heavy commands (builds, game runs) go through python3 ~/Developer/outbreak-decomp/scratch-search/slot.py -- CMD.
- Never kill processes by name pattern (only your own explicit PIDs). Never commit game data or discs. No pushing. Do not start agents.
- Keep 30 GB free; delete your own scratch runs and build folders when you finish.
- Do not edit ~/Developer/outbreak-decomp/repos/Outbreak-decomp (the lead's decomp). Report the branch name and what is left.
- **Only one disc:** the player may own only File 1 or only File 2. Nothing may need the other disc. A feature that uses data present in
  one game only is offered in that game and hidden in the other; test each game on its own (the runtime takes one disc).
- Reference code under ~/Developer/outbreak-decomp/repos/reo-ninjacornix-gpl and other GPL repos is READ-ONLY reference: write our own
  code from the decomp's structures, never copy it.
- Make your worktree: git -C ~/Documents/biohazard-outbreak-mac worktree add ~/Documents/bh-AGENT -b AGENT openoutbreak-launcher
  (AGENT = your agent name), then ln -s ~/Documents/biohazard-outbreak-mac/work work, cp ../biohazard-outbreak-mac/local.json .,
  cmake -S . -B build -G Ninja -DDECOMP_PORT_DIR=$HOME/Developer/outbreak-port-decomp, build with cmake --build build --target
  biohazard-file1 biohazard-file2 (through slot.py). To reach screens headless see tools/ai_scenario.py (Run, to_title_menu,
  through_menus) and the runtime's --snapshots, --click, --key. Game runs wait for the one shared game slot: be patient, batch your checks.
- **UI rule (owner, 2026-12-08), for everything you make that the player sees:** it is built with the game's own in-game UI (its boxes,
  font and sprites, in the style of src/native_settings.cpp), never an overlay or a separate window; it looks native, as if it always belonged
  there; and it can be used with the keyboard, the mouse (hover, click, wheel, drag, right-click back) and the controller. Every
  screen you make gets pictures (headless snapshots at 4x: --scale 4) saved under /private/tmp/claude-501/<your-agent-name>/pictures, and
  your final report lists the file paths, so the owner can see them before anything is called done.
- **Everything optional (owner, 2026-12-08):** every addition is a choice the player can switch off (or leave at the original), with the original
  game's behaviour kept as the default unless the owner has said otherwise. It lives in the game's native UI and looks as if it belongs there.
- **Review pictures (owner, 2026-12-08):** for everything you add, take pictures (headless, --scale 4, both games) and put them in
  ~/Documents/OpenOutbreak-review/<feature-name>/ with a note.md (what it is, what to look at, status WAITING FOR REVIEW). This replaces the
  /private/tmp/claude-501/<agent>/pictures path above. The lead sends them to the owner; the owner may ask for changes, so do not call a
  feature finished until it has been reviewed. List the folder in your report.
