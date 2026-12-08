# Agent B: replay determinism and decomp conversion
Goal: stop relying only on the recompiled code; prove converted decomp functions behave like the original. Work in
~/Developer/outbreak-port-decomp (private repo, no remote, commit on a branch) and in a worktree of the port repo for runtime changes.
Facts found 2026-12-08 (tools/replay_run.py, tests/replay/file1_bar.txt): two identical scripted File 1 runs differ. (1) the SDK's CD
command buffers (_sceCd_cd_ncmd 0x1EB050, _sceCd_scmdrdata 0x1EB080) differ from blank ~41 (I/O state, noise); (2) game logic
(frame counter 0x23BA98, camera block) first diverges at blank ~4516 (movies or loading starting the scenario); the runtime's game clock
already counts vertical blanks in a replay (kernel.cpp BusCycles) and that did not move the first divergence. Find what is host-timing
dependent (movie decode, disc stream completion, thread scheduling, other clocks), make a replay deterministic, get two runs identical
for both games, then: report coverage of the converted functions, run verify mode (PS2_PORTED_MODE=verify) on the drafts, list any pure-memory
draft that differs (NON_EQUIVALENT), and make a one-command regression script. Then work through the translator's blocked groups
(hardware registers, function pointers, string literals, inline asm: see the reports in the repo) and convert more functions, hooked ones
first, then the ones the port reads, then menus. HANDOFF_TODO items 96, 129.
