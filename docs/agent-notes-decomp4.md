# Decomp4 agent notes (2026-12-09)

Scope: get every hooked function (the matched functions the port's overrides replace, config/file1.toml and file2.toml: 74 in File 1,
58 in File 2 by the map of today) into the converted table, identical to the recompiled code, by writing replay scripts that call them.
Branch `decomp4` of the port repo (this worktree) and of the private converter repo (~/Developer/outbreak-port-decomp4).
Built on decomp3's working tree of that day (translator, runtime's 7-column report): the translator files in the private worktree
(tools/c2port.py, convert.py, include/guest.h) and the runtime's cpu.cpp are decomp3's, not committed here.

## Result (tools/decomp_check.py --skip-drafts, both games, all scripts: OK)

| | File 1 | File 2 |
|---|---|---|
| hooked functions with ported source in the table, called by a script, identical | 56 of 74 | 43 of 58 |
| at the start (file1_bar, file2_zoo alone, every hooked function translated) | 38 | 26 |
| converted functions in the table, all called by some script | 551 | 719 |
| scripts, each repeatable and ported = recompiled at every blank | 4 | 5 |
| pure functions verified (first 20 calls each), differing | 0 | 0 |

Scripts (tests/replay/, each starts from boot, the first lines say what it does; `# env:` lines set testing switches, `# blanks:` its length):
- file1_bar.txt, file2_zoo.txt: the old ones.
- file1_menus.txt, file2_menus.txt: Collection (tabs, "Get it?"), Character Log pages (single and network data), the title Options in the game's own
  screens (BH_NATIVE_SETTINGS_OFF=1: controller, sound, brightness, screen adjust, save and load with a format).
- file1_combat.txt: J's Bar: take the handgun, equip it from the status screen, fire, reload menu, the long opening scene, fight on with the game's pause screen.
- file2_combat.txt (Wild Things), file2_underbelly.txt: selects, skip the opening, status screen and a hand-over, pause, ready, fire, walk.
- file1_network.txt, file2_network.txt: Network Play as far as the memory card format, the NET file and the terms. File 1 goes on into the DNAS wait and
  is repeatable; File 2's DNAS wait is not (a difference at blank 9060), so it stops before it.

## Not reached, and why
- File 1: RoomCam_SetFixed, RoomCam_SetPath, camera follow (5a9080): the bar has no camera cut; File 2: follow (5aa6c0) (SetPath is reached in Underbelly).
- Item use and healing (File 1 581b30, 581ce0; File 2 5867a0, 586940): no consumable item found in the scenarios played. File 1 swap/transfer
  (5833d0, 583450): need an ammo stack to combine. File 1 601ed0 (enemy model set-up): no enemy of that kind met. File 2 633950 (virus gauge by a bite).
- Message kind (6ace70, 6bc850) and File 2 pickup message (6bc4b0): not triggered by a pickup or hand-over in the scripts.
- File 1 get_alternate_character_name: needs an unlocked costume.
- Network lobby (File 1 cursor_nav x5, SoftKeyboard_move, setup_step, net_endpoint; File 2 cursor x5, setup_step, net_endpoint): behind the DNAS login,
  which waits for a server; File 2's Options "Edit network configuration" loads the network overlay and hangs the lockstep run (364 s for 14,000 blanks).
- Refused because they differ from the recompiled code (to fix in the translator): File 2 Shot_Fire 0x551b60 (blank 27,827 of file2_combat), File 2
  0x55cb80 (title options draw), and not hooked: File 1 0x6b60e0, File 2 0x1bf010 and 0x5cb220.

## Tools added (tools/)
replay_look.py (pictures at chosen blanks + a contact sheet, and the run's call counts), hooked_report.py (which hooked functions have ported source and which
runs call them), replay_queue.py (one hold of the game slot for a series of jobs), decomp_check.py (several scripts, `# blanks:`, the hooked summary, verify
limited to 20 calls), replay_run.py (`# env:` lines; every run starts with an empty settings and memory card folder: a card left by an earlier run changed the
menus' path), decomp_bisect.py (searches again after each function set aside; it stopped with an index error before). Private repo: regen.sh (candidates =
verified + hooked lists; final = verified only), verified_add.py, hooked_list.py, hooked-GAME.txt.
After merging with decomp3: `tools/regen.sh f1 final; tools/regen.sh f2 final` in the private repo, rebuild, `tools/decomp_check.py --skip-drafts`.
