# Decomp2 agent notes (2026-12-08)

Continues the `decomp` agent (docs/agent-notes-decomp.md). Branch `decomp2` of the port repo (this worktree, ~/Documents/bh-decomp2, cut
from `decomp`; commit 2c76b19, the mouse work, was not taken). Private converter repo: ~/Developer/outbreak-port-decomp2, branch `decomp2`
(a git worktree of ~/Developer/outbreak-port-decomp, cut from `decomp` cd5e717). The decomp source is private: nothing of it is in the port repo.

## 1. The sound-task deadlock fix: tested

File 1, the full 9,500 blanks of tests/replay/file1_bar.txt, in lockstep: no deadlock near blank 4,500 any more. The recompiled-code run and every
ported run finish all 9,500 blanks, 0 blanks forced. Two runs are identical.

## 2. decomp_check.py ran end to end on both games

File 2 now has its own script, tests/replay/file2_zoo.txt: the title menu from about blank 1,800, single play, new game, a scenario, the first
character and partners, into play at about blank 4,400 (a picture of the bar at blank 8,000 confirms it), then walking and a button press, to
blank 9,500. File 1 uses file1_bar.txt as before.
`tools/decomp_check.py` (one command, both games) checks: repeatable (two ported runs identical), ported = recompiled (the frame counter and
the camera block at every blank; all of main memory but the stack's megabyte every 60 blanks), coverage (the converted functions the replay
called), verify of the pure-memory functions, matched and guarded drafts.

## What was wrong, found with the new tools

Tools added: PS2_PORTED_MODE=select (PS2_PORTED_ONLY / PS2_PORTED_SKIP: the ported source for the listed functions, the recompiled body for
the rest); tools/decomp_bisect.py (finds the converted functions that crash a run or make it differ); PS2_REPLAY_PEEK (words of memory logged
every N blanks) and PS2_REPLAY_DUMP (main memory at a blank, compared by tools/ram_diff.py); PS2_VERIFY_LIMIT (compare a function's first N calls).
Bugs, all in the translator or the build, each found by a run that differed:
1. Loops did not poll. The recompiled code polls at each backward branch (thread switches, interrupts, and the lockstep replay's count of
   work as time); converted loops now call Guest::Poll() at the top of each pass. Without it a converted wait loop could hang and a long
   loop (lz_decompress_halfwords) moved the game's lockstep time differently from the recompiled code.
2. A struct local with an array member (`v.v` passed on) was a host local, so its address became a garbage guest address (the SIGBUS at
   0x6b35eb38 changing from run to run). Struct and union locals now live on the game's stack.
3. The ported source was compiled with the compiler's default fused multiply-add, the PS2 rounds each product and sum apart (a camera float
   one unit in the last place off: RoomCam_SetRail). The ported sources are built with -ffp-contract=off.
4. A converted function called another converted function of the same file directly, past the port's own override at that address (the
   partner AI's 0x822520). Functions the port overrides (read from config/file*.toml) are now called through the game's function table.
5. The same name is at different addresses in different parts of the program (shared C built into game and netwk): a call went to the
   netwk copy (0x545a50, "not a function start"). Symbols and the map are now read per part of the program.
6. The shared C names File 2 things by File 1's addresses (func_00541270 is File 1's address). The translator used the address in the
   name; in File 2 that is another function. Now only a name File 1 does not have may be read as an address.
7. Helpers and shared functions defined in several files clashed at link time: converted functions are file-local (static).
8. Verify mode ran the function three times with interrupt handlers firing at different points (false differences in lz_decompress_halfwords):
   no handler or thread switch runs during a check now.

## Results

All runs: headless, muted, lockstep, 9,500 blanks, the games' own scripts (tests/replay/file1_bar.txt, file2_zoo.txt, both into play).

**Hooked set** (the matched functions the port overrides, read from config/file*.toml: 68 in File 1, 51 in File 2): translated 65 and 38
(the rest do not translate yet: run_system_frame_step, Shot_Fire, SoftKeyboard_move; in File 2 eight use data that has no File 2
address in the symbol files). 25 (File 1) and 20 (File 2) of them are in the final table: the replay calls them and finds them the same.
The others are not called by either replay (no evidence either way), or were set aside with a bad source file.

**Batch 1, the game part (gameplay: collision, characters, items, rooms)**: converted 3,377 (File 1) and 3,407 (File 2) matched
functions. The replays call 735 and 406 of them. Searching for what makes a replay differ (decomp_bisect.py, by source file) set aside
collision.c, pools.c, charmove.c, npcs.c and others (File 1: 198 functions in the called set; File 2: 19). Final: 442 (File 1) functions
in the table. Verify mode then found 16 (File 1) and 11 (File 2) pure functions whose result register differed (a C function
that ends without a return: its value is whatever v0 held; since fixed to return v0): refused.

**Batch 2, the engine part of main (not the libraries)**: converted 1,382 (File 1) and 1,365 (File 2) including batch 1. File 2 went
through: 806 called, 700 clean, 106 set aside (hardware: DMA, GS registers, the sound), then 10 more refused by verify; File 2's table has
689 functions. File 1 did not finish: its search kept finding a function at a time (a poll count that differs shifts the replay's time from
blank 6,280 on; the verify run names six such functions in File 1 and five in File 2). File 1's table stays at batch 1. The libraries
(src/shared/main/lib: Sony, CRI, SN) were tried once (3,405 converted, 1,800 called) and crash on hardware at once in many places;
they are left out (`convert.py --skip-path /lib/`).

**Final decomp_check.py (both games, no drafts)**: OK.
| | File 1 | File 2 |
|---|---|---|
| converted functions in the table | 441 | 689 |
| the replay calls them | 441 of 441 | 689 of 689 |
| two ported runs identical (9,500 blanks) | yes, 0 blanks forced | yes, 0 blanks forced |
| ported = recompiled, frame counter and camera, every blank | yes | yes |
| ported = recompiled, all main memory but the stack, every 60 blanks | no (first at blank 120, ram01) | no (first at blank 60, ram00) |
| pure-memory functions verified in the replay (first 20 calls each) | 172 of 172, 0 differ | 286 of 286 checked, 0 differ; 9 wait while checked |
| checked functions that poll a different number of times | 6 | 5 |

The memory difference is small and timing-like: strict bisect named flFlip (a callback slot's place), ADXT_StartAfs and boot_sequence_step
(a saved stack pointer). The game's counters at the next blank agree.
**Drafts**: the guarded NON_MATCHING drafts (296 in File 1, 270 in File 2 convert; not in the table): the earlier run's pure-memory
checks found one that differs in File 1 (0x1ba180) and two in File 2 (0x1a73d0, 0x6b8130). Not re-run after the last translator changes.

All of the library and the rest of main/game/netwk/...: `convert.py --all` now converts 8,385 of 11,959 (File 1) and 8,793 of 11,911
(File 2); the top reasons left are in build/convert logs (C the parser cannot read, 700; file does not compile, 590; 'expected unqualified-id', 240).
Only the verified set above is in the table: the rest is converted but nothing has checked it.

## Left
1. File 1's engine batch: refuse the functions whose poll count differs (verify lists them), then the search finishes quickly.
2. Make a converted loop poll exactly as often as the recompiled one (the 11 functions that differ: find the loop shape that counts differently).
3. More replay scripts (other scenarios, menus, the options screens) so more of the converted functions are exercised, then widen again.
4. The libraries: they touch the hardware through their own address constants; each needs the I/O route or stays recompiled.
5. Float rounding: the ported C uses the host's float; the recompiled code clamps infinities and denormals like the console. No difference was
   seen in the replays, but a Guest float type would make it exact.
