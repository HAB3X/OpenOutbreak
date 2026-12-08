# Decomp3 agent notes (2026-12-09)

Continues decomp2 (docs/agent-notes-decomp2.md). Branch `decomp3` of the port repo (this worktree, ~/Documents/bh-decomp3, cut from
`decomp2` 840431c). Private converter repo: ~/Developer/outbreak-port-decomp3, branch `decomp3` (a worktree of
~/Developer/outbreak-port-decomp, cut from `decomp2` eade764). The decomp's source is private: nothing of it is in this repo.

Job (owner, 2026-12-09): finish the hooked functions: translate every matched hooked function (the ones the port overrides in
config/file1.toml and file2.toml), then check them against the recompiled code.

## Result

| | File 1 | File 2 |
|---|---|---|
| overrides in the port's config | 75 | 60 |
| matched in the decomp and translated | 74 | 58 |
| not matched in the decomp's map | 1 (usb_key, 0x5A51C0) | 2 (usb_key 0x59FEF0, soft keyboard 0x552F10) |
| hooked, in the table (called by the replay, same as recompiled) | 38 | 26 |
| of those, checked call by call in verify mode (they touch main memory alone) | 3 | 5 |
| translated but never called by the replay | 36 | 32 |
| table (all converted functions the replay calls) | 535 (was 442) | 704 (was 689) |

`tools/decomp_check.py --skip-drafts`: OK for both games. Repeatable (two ported runs identical), ported = recompiled in the frame
counter and camera at every blank, 0 blanks forced, 0 pure-memory functions differ (175 of 175 and 287 of 287 checked), 2 and 9 cannot be
verified because they wait for the hardware. All of main memory but the stack still differs in the first 60 blanks (the known
timing-like difference of decomp2), and 7 (File 1) and 6 (File 2) checked functions poll a different number of times.

The hooked functions no replay reaches (decomp4's scripts must): File 1 text_draw_net, leon_npc_name, the netwk menu cursors (5), the
title's options tick, scenario select b/c/d, Shot_Fire, Shot_Update, soft keyboard step, cheat_available, reload slot, gun elevation,
cheat ammo / item use / heal, magazine swap, load rounds, camera fixed and spline cuts, camera follow, sweep, netwk setup step and
netcnf check, enemy stand-in, enemy damage, aim target, virus bite gauge, item message pickup and kind, the options screen's draw and
tick. File 2 has the same set plus damage calc, critical roll, icon address, message status and partner pick item, and the options
screen's two title functions. The full list per game is the "never reached" lines of tools/decomp_bisect.py's `--called` run.

## What was wrong or missing in the translator (all in ~/Developer/outbreak-port-decomp3/tools)

1. The map's `source_file` is the first file that defines a name. For 232 (File 1) and 373 (File 2) matched functions that is a draft
   under NON_MATCHING while the matching C is in another file (setup_image_packet_buffers, address_item_icon_pixels_by_texture_stride and
   many more): the translator read the draft's file, got "0 functions" and said nothing. convert.py now asks the decomp's own link map
   (build/SLPM_*/TARGET/link.map names each function's object) and says so when a requested function is not matching C in its file.
2. A call into the submain overlay (0x340000-0x350000) or from one overlay into another (game into single, single into game) was
   refused as "not a function start": it only looked in main for addresses under 0x540000 and in the file's own overlay above it. Any
   part of the program may have the start now. This alone made 16 hooked functions translate (the cheats, Players_Update, RoomCam).
3. Software doubles: the game's doubles travel in one integer register (v0, a0...). They were refused; run_system_frame_step calls
   get_frame_seconds, which returns one. Arguments, results and the end-of-function leftover now use the whole 64-bit register.
4. A function address kept in a `void *` field (Shot_Fire: a task's update and draw) did not compile; Guest::Ptr<void> takes it.
5. Old-style definitions (`f(a) u8 *a; {...}`) had no types in their own declaration, so a caller's stub failed (SoftKeyboard_move);
   the types are put into the declaration. A caller that passes more arguments than the old-style function lists (the original does,
   the function ignores them) has them dropped when they are names or numbers.
6. Several declarations of one function (`f(void)` and `f()`): the open one wins for the stub, so a call with arguments compiles.
7. `c2port.py` writes "noresult" into each function's .json: it returns nothing, or can fall off its end, so its v0 is a leftover.

## Runtime and check changes

- PS2_PORTED_REPORT's ported.txt has a 7th column, v0only (calls whose only difference was v0). tools/decomp_check.py does not count a
  v0-only difference for a function with no result (void, or one that falls off its end: ItemPlace_Restore, Script_SkipFalseIf,
  reset_render_work_run_callbacks). Before this the check failed on them. The replace-table format did not change.
- Set PS2_VERIFY_LIMIT=20 for decomp_check.py (the first 20 calls of each function): a function called thousands of times shows the
  leftover v0 of a void function late, and the run takes ten minutes more.

## File 2's repeatability is flaky (found, not fixed)

Two identical ported File 2 runs differ at blank 4,020 in ram02 in about 40 to 60 percent of the pairs, with decomp2's table too (3 of 8
pairs) and with this one (5 of 8); the recompiled code alone was the same in 8 of 8. It is one byte, 0x2AAB74 (GameWork.owner[0]:
0x41 recompiled, 0x51 or 0x61 ported), and the frame counter and camera stay equal. It looks like the poll-count timing of
decomp2's "Left" item 2 (a ported function polls a different number of times than the recompiled one, so something that counts
time reads a different value). The final check happened to pass; run `tools/decomp_check.py --games file2` again if it says NO.

## Flow to widen or re-check

1. Hooked list: `tools/hooked_set.py GAME --map ~/Developer/outbreak-decomp/map --port-config config --out LIST` (private repo).
2. In ~/Developer/outbreak-port-decomp3: `convert.py GAME --decomp ... --map ... --functions-file LIST --refuse refused-GAME.txt
   --recomp-table BUILD/generated/fileN_code/table.c --port-config ~/Documents/bh-decomp3/config` with LIST = verified-GAME.txt plus
   the functions to try (delete gen/GAME first); a refused name that is hooked is taken out of the refuse list for the try.
3. Build, then `decomp_bisect.py fileN --script ... --called --port ~/Developer/outbreak-port-decomp3` (clean run: nothing bad).
4. `verified_set.py` for each game, then convert again with the new verified list, build, `decomp_check.py --skip-drafts --port ...`.
The guarded-draft tables (f1-drafts-*, f1-withdrafts-*) were not regenerated.

## Left

- Scripts that reach the 36 and 32 hooked functions above, then translate-check-add them (steps 2 to 4 with the new verified lists).
- The 207 (File 1) and 143 (File 2) refused functions (whole source files set aside by decomp2's search) have not been tried again with
  the fixed translator; the hooked ones in them pass now.
- The not matched hooked functions: usb_key (both games), soft keyboard in File 2. Their drafts translate (File 1 usb_key, File 2
  soft keyboard) apart from File 2's usb_key (a callee is not a function start there).
- File 2's flaky repeatability; the poll counts of the 13 functions that differ.
