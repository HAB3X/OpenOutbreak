# oo-crash: File 2 "scenario 1" stopped ten seconds into play (24 Dec 2026)

## What happened

`playtest.py run file2 1` ended as CRASH: "the guest touched unmapped address 0x07f4cce5" in `game_006d72b0`.

The game was not at fault. Scenario 1 is File 1's Outbreak. File 2's scenarios are 20, 40, 10, 26, 15 and 6
(`config/file3.toml`). The test tool reaches any File 2 scenario by picking Wild Things in the select and then storing the wanted
number in the select's own byte (0x308073). It stored 1 without checking, so File 2 started a scenario its disc has no scripts for.

What the game then did, from the decomp (`src/game/scripts/scripts_room_script_load.c` and `scripts_room_script_online.c`):

- The script loader takes thread 0's start from the first word of the scenario's script buffer. With no script for scenario 1 that
  word was 0x000ebebe, which is not a script (it points below the program).
- `game_006d72b0` (`interpret_context_filtered_room_script`, the routine that runs a script thread one instruction at a time) read the
  word there: 0x10f00000. Its low 24 bits are the instruction number: 0xF00000.
- It looked that number up in its table of handlers at 0x74CCE0, eight bytes a row: 0xF00000 x 8 = 0x07800000 (the a0 in the report),
  and 0x74CCE0 + 0x07800000 + 5 = 0x07f4cce5, far past the PS2's 32 MB.

Measured with a temporary dump in the fault report (not committed): s2 = 0x4911a0 (thread 0's slot), the pointer there 0x000ebebe,
the word read 0x10f00000.

## Is it new

No. The same command gives the same stop on release-0.3.0-test1 (7981c75), on f5cd47c (the first merge), on the tip (49f9a76) and with
`--classic` (the Original gate on). The later merge points were not built: the stop is there before the first of them, and the cause is
in the test tool, which is the same file at each.

## The fix

`tools/playtest.py`: `not_its_scenario(game, scenario)` says why a game cannot start a scenario number. `run` refuses with it before a
game starts (status 2), `all` skips such a line and lists it under "Skipped", and `menu_keys` raises, so the store into the select's
byte can never be made for a number the disc has no scenario for. Two checks in `tests/test_playtest.py` (38 now).

## Runs (tip plus the fix, 90 seconds of play each)

| Run | Verdict |
| --- | --- |
| File 2, 20 Training Ground | PASS |
| File 2, 40 Wild Things | PASS |
| File 2, 10 Underbelly | PASS |
| File 1, 1 Outbreak | PASS |

Sheets: `~/Documents/OpenOutbreak-review/playtest/oo-crash/fixed/<run>/sheet.png`. The runs that reproduce the stop are beside them
(`bisect-release-0.3.0-test1`, `bisect-f5cd47c`, `tip-classic`); they have no pictures because the game stopped before the first.

## Left

- The player (the port's File 2 select) cannot choose scenario 1, so nothing in the game needs a guard. File 3 will start File 1's
  scenarios on File 2's program: it must bring their scripts with them, and this stop is what a missing one looks like.
