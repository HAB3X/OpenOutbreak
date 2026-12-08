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

## Results (hooked set: the matched functions the port overrides)

Filled in below as the batches finish.
