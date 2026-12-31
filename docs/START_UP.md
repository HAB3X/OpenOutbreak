# How the program starts, and what is still a stand-in

`python3 -I tools/port.py run` builds the port and starts File 1 in a window with the player's disc image. The logos, the splash and the title
are drawn (docs/DRAWING.md); nothing is heard yet. A log says how far the game has come. A **stand-in** is an answer to a library call that has no PC version yet.

## The order

| Step | What happens | Where |
|---|---|---|
| 1 | 4 GB of addresses are reserved; the PS2's 32 MB, its small fast memory and the registers the game uses are opened. All else stays shut, so a wrong address stops the program with a message | `runtime/`, `platform/registers.c` |
| 2 | The boot program is read from the disc image and its data put where the PS2 has it. Its PS2 code is never run | `platform/programs.c` |
| 3 | The game's own `main` runs, and from there on the game's own C: memory, sound set-up, the three archives, the start-up job | `platform/main.c` |
| 4 | When the game loads SUBMAIN or DEMO, their data lands at the PS2's addresses, and our code for them takes its place | `platform/programs.c` |
| 5 | The game waits for the screen refresh twice a step. Each wait is one refresh of 1/60 second, in which the window shows the newest picture; `--fast` does not wait for real time | `platform/tv.c` |

The functions in `port/steps.txt` report when they first start. PRESS START comes at step 595, about 20 seconds in.

**The game's jobs do not switch stacks.** `task.c` calls each job once a frame, and a job keeps its place in numbers. In the original's
code only the console's own start and its interrupt routine set the stack anew. The game makes one thread, for a power button.

## What is real and what is not

| Part | State |
|---|---|
| Files, archives, program loading, `printf`, clock, memory, semaphores | real |
| C library maths, `malloc` | the original's own C, so addresses and last digits are the same (`port/library_files.tsv`) |
| Vector maths, copy loops | our plain C, compared with the original (`port/replaced.tsv`, `port/maths/`) |
| Flat pictures, rectangles, fades | real: docs/DRAWING.md |
| Text | real: docs/DRAWING.md |
| Models | the game sends each mesh; the drawing of them is in the making (docs/ROOMS.md) |
| Sound driver, music and speech | real (docs/SOUND.md); a request that the game's own C never makes stops the program |
| Movies | decoded and in time (docs/MOVIES.md), and drawn |
| Controls | real: keyboard, mouse and up to eight controllers (docs/CONTROLS.md). The controller used last shakes when the game says so |
| Keyboard for typing | real, but nothing in the offline menus asks for a text |
| Memory card | real: a folder of the PC (`--card`), each save a folder in it |
| Hard disk, network drivers | "no device" |

`platform/answers.c` lists each plain answer with its reason; the program logs each the first time it gives it.

**What is left out:** `port/not_answered.tsv` has every function that the game's five offline programs can call and that is in none of these.
Calling one stops the program and names it. Most belong to playing a scenario, going online, saving, or the hard disk. The C of Sony's,
CRI's and the other libraries is not compiled, apart from `port/library_files.tsv`, because our side answers in its place.

## What was checked

`python3 -I tools/port.py test all` runs every test and prints how many passed.

- **The start-up order,** 3,100 steps, on Apple chips, Intel code under Rosetta, Linux for ARM and for x86-64 (qemu). On Apple chips
  also with checks for bad memory use and undefined behaviour in our own side. They cannot see inside the game's memory.
- **The game's memory against the original's,** at the first logo, the splash screen and the title. The original's own code runs the
  same start-up without a window (`tools/original.py`). 28 MB are compared word by word; at the splash screen about 4.6 MB of it is in
  use, the rest is 0 in both. `tests/memory_differences.tsv` lists every place that may differ, with the reason; one more fails the test.
- **The vector maths and the jobs** against the original's code, input by input.
- **Our own side alone:** `tests/platform_test.c`.
- **Faults put in on purpose:** a wrong sign in the matrix product failed the maths test, and a clearing routine one byte short failed the
  memory test. The memory test did not see the wrong sign: at the title the matrices are mostly 0 and 1.

The movie behind the title changes about 4.7 MB there, so at the title the lists that draw it are not compared.

## Not proven

- **Windows:** it links; nothing here can run it. **Real Intel and x86-64 machines:** only translators.
- **The yardstick is the original's code on the old port's runtime,** not a console.
- **The last bit of decimals** against a real PS2 (docs/POINTERS.md).
- **A window on a real screen:** no test opens one.
