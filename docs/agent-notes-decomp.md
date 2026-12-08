# Decomp agent notes (2026-12-08)

Branches: port repo `decomp` (this worktree, bh-decomp) and ~/Developer/outbreak-port-decomp branch `decomp`. Work stopped at the owner's word; the last
two runtime changes (the Tsnd wait fix) compiled but were not run.

## What made two replays differ, and what was done

Measured on the first runs: the replay's time was the host's clock, so every event (vertical blank, sound tick, disc answer) met the game at a
different point of its run. Fixed in the runtime, for headless replays only (`ReplayLockstep()`; a replay with a window and normal play are unchanged):
- Time is the game's own: `g_lockstepCycles` in kernel.cpp moves on only while every guest thread waits, to the next blank, alarm or EE timer event.
- A game that waits without sleeping is let go on by counting: 400 reads of hardware registers, or 1,000,000 poll points (backward branches), without time
  moving. Only after 2 s of host time is a blank forced, and that is counted and reported ("forced"): a run with any is not guaranteed repeatable.
- The sound has no thread: each blank makes its samples (`SoundReplayStep`), so the driver's timer ticks at the same points. A server that waits for a
  tick (Tsnd's DelayTick, DelaySample, the DMA wait) makes the samples itself (`SoundLockstepAdvance`). Before this a File 1 run deadlocked in
  Tsnd's wait around blank 4500 (the guest held the SIF lock while the vertical blank, which makes the sound, needed it). The fix compiles; no run after it.
- The render thread is caught up at each hand-over (`RenderFlush` syncs), so GS events (FINISH, SIGNAL) come at the same point.
- The cdvd clock (`CdClock`, `ReadClock`) is a fixed date moved on by the blanks (`ReplayTime`): the clock seconds were why the CD command buffers differed at blank ~41.

Result: File 1, 1200 blanks, two runs identical (3086 hashes, 0 forced). File 2, 9500 blanks, two runs identical (24070 hashes, 0 forced). File 1 for
the full 9500 blanks: first run deadlocked in Tsnd before the fix above; not re-run.
File 2 runs the File 1 script, so it stays in menus (its camera never changes); a File 2 script is still to make.

## Tools
- tools/replay_run.py: lockstep runs, `--mode`, `--vs-mode` (ported against recompiled), `--ported-report`, reports forced blanks. Games run under `slot.py -k game -n 3`.
- tools/decomp_check.py: the one-command regression (repeatable, ported = recompiled, coverage, verify of the drafts). Written, never run end to end.
- Runtime: `PS2_PORTED_REPORT=FILE` writes calls, checks and differences for each converted function (cpu.cpp, used with PS2_PORTED_MODE=recompiled or verify).

## Coverage, verify
Not measured: no replay ran with the report on. Converted so far (port repo): 27 matched functions in File 1 and 13 in File 2 (hooked ones first), and the
guarded drafts: 219 in File 1, 183 in File 2. Pure-memory lists: f1-verify.txt (4), f1-drafts-verify.txt (23), and the File 2 ones. No function is known to differ,
because none was run in verify mode yet. A build with the drafts is at build-drafts (deleted with the scratch builds).

## Translator
Fixed: the "hardware register" refusal fired on any constant from 0x10000000 up (flags, GIF tags). It now fires only for a pointer to a register address, and
`*(volatile T *)REG` becomes `Guest::Io<T>` (guest.h). Regenerating the two hooked sets with it converts flFlip, reset_render_work_and_invoke_callback_list and
copy_mapped_input_to_actor in File 1; not committed (gen/ left as it was): it needs the regression first.
A trial of `convert.py f1 --all` converted 8,226 of 11,793 matched functions (3,567 left out; top reasons: 700 file errors reading the C, 592 files that do not
compile, 242 "expected unqualified-id", 213 calls with no matching prototype). Not built or checked.

## Left
1. Rebuild with the Tsnd fix and run decomp_check.py for both games (File 1 script for File 1, a new one for File 2).
2. Regenerate the hooked set, check, commit gen/. Then widen with convert.py --all in batches, each batch checked by ported = recompiled and verify.
3. The remaining translator groups in the report (prototype mismatches, inline asm, variadics).
