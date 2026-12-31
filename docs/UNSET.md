# Values that are read before they are set

The game's C has places that use a variable or an entry of a list before anything was put there. On the PS2 such a place still finds
something: what the processor's register or the stack held from earlier. It is the same every time, so the game depends on it without anybody
having planned it. In the port something else stands there (0), and the game then plays differently.

Two such places changed the play before they were found:

- `Coll_ResolveHits` reads its list of touched walls too far. In the original it finds the bytes of a vector of the function before it, and
  they decide which way a character slides round a corner.
- `run_reference_offset_follow_goal` hands on a mask that is not set. The original has 16 there, the number of jobs in the frame's loop.

clang's warnings do not see entries of a list, and they name many places that never happen. So the port looks while it plays:

    python3 -I tools/port.py unset [SCRIPT ...]

This builds the game's C unoptimised, so that every local has a place in memory. `tools/lower` (`--watch-unset`) fills the place of all locals
of a function with a mark when it starts, and asks `runtime/unset_watch.c` at every read whether the mark is still there. A value that is only
copied is asked about where it is used next. A function that ends without an answer is found too. Each script is played twice with different
marks, and only what both find counts; when that names a new place, a third time. It needs no picture, no window and no run of the original.

## When it names a place

1. Read the machine code: which register or which place on the stack is it, and what was put there last? Follow it up through the callers.
2. Put the value in `port/corrections.tsv`, with the address that proves it.
3. Does it do no harm? Then write into `tests/unset_known.tsv` why. A line that starts with `open: ` is a place not decided yet; the test
   passes, and names it each time.
4. Compare with the original (`tools/port.py scenario`).

To see what stands in the original at a moment, let both write their memory (`memory NAME` in a script) and compare that. Do not rely on lines printed
from the original's translated code: they showed for some functions and never for others that had run, for a reason not found. No line is no answer.

Every new stretch of a scenario goes through this before its comparison counts. A stretch that has not been played has not been looked at: the
list is only as complete as the scripts.

Not covered: registers that the game's hand-written assembly leaves behind, and our own files in `port/`.
