# How the game's 4-byte addresses live in a 64-bit program

Written 29 December 2026 at the end of stage 0 (the trial). A **pointer** is a stored memory address: 4 bytes on the PS2, 8 in a
modern program. The game's structs, tables and disc files all count on 4.

**Answer: yes, they can stay 4 bytes, without editing the game's source.** It runs on Apple chips, on Intel code for the Mac, and on
Linux for ARM and x86-64. For Windows it compiles and links; nothing here could run it.

## The rule

1. **In memory, and from one function to another, a pointer is a 4-byte game address.** It counts from `game_memory`, the start of a
   4 GB range that the program reserves anywhere it likes. The low 4 GB of a Mac are never needed.
2. **Inside a function it is a real pointer:** `game_memory` plus the game address.
3. **Named data keeps its PS2 address,** taken from the decompilation's symbol lists. So a name that points into the middle of
   another variable just works, and the player's own program files can be loaded straight into place.
4. **A function kept in data is its PS2 address.** `game_code_at` finds the PC code for it. With none, the call goes to
   `game_outside_call` with the address and the arguments, never to a random place.

## How it works

| Step | What does it | What happens |
|---|---|---|
| 1 | `tools/trial.py` | reads the C as it is; `long` becomes `long long` outside quoted text, because the original's `long` has 8 bytes |
| 2 | clang, set to a 64-bit MIPS with 4-byte pointers (`mips64el-linux-gnuabin32`) | makes LLVM code (clang's inner form). All sizes, offsets and tables of addresses are the PS2's |
| 3 | `tools/lower/lower.cpp`, 951 lines, ours | rewrites that code by the rule above |
| 4 | the same clang | makes machine code for the real system |

`runtime/game_memory.c` reserves the range, places the C's unnamed data (quoted text) and keeps the table of functions.

The tool also settles these on the way:

- **Local arrays** live on a second stack inside the game's memory. Their addresses need 4 bytes, and a wrong index can then only harm
  the game's memory, never the program's own.
- **Windows passes arguments differently** when whole and decimal numbers are mixed. Game code uses the Linux and Mac order there too.
  Our own C must mark every game function it calls or declares with `GAME_CALL`.
- **Dividing by 0, and turning too large a decimal into a whole number,** give the PS2's answers. Intel chips would stop the program at the
  first.
- **printf-like functions** find their extra arguments in game memory.

## Decimals of 8 bytes

The PS2 works with 4-byte decimals only. For 8-byte ones the original's compiler calls helpers. All of them **cut off** what does not
fit, where a PC takes the nearest:

| Original's routine | What shows it |
|---|---|
| `__pack_f` (001114B0), at the end of `dptofp` (001121B0): 8 bytes made 4 | it moves the digits right by 7 (`srl a1, a1, 7`) and adds nothing first |
| `__pack_d` (00111638), at the end of `dpadd`, `dpsub`, `dpmul` and `dpdiv` | the comparison below; a number 2^64 times smaller than the other is not noticed at all in a sum |
| the libraries' compiler itself, for a constant such as 0.7853981633974482 | the arc tangent's 19 constants on the disc |

`tools/lower/lower.cpp` writes a PC's sum and takes one step back when that went too far; `tools/gamecode.py` cuts the constants off.
`tools/trial.py test --set decimals` runs the original's own routines beside ours: each helper, the arc tangent and the rest of the C library's
maths, on halves, numbers just beside them, very small and very large ones, both signs, and the places of a stick all round the circle. All results are the same
to the last bit, but for the bits of "not a number" and the logarithm of 0 (`tests/known_differences.tsv`). From 2^128 up, where a PS2 still has numbers and a PC has infinity, ours is the largest number.

**The yardstick needed a rule as well.** An Apple chip can multiply and add in one step, without rounding the product in between, and clang uses that
wherever both stand in one line of C. A PS2 rounds the product first. So the translated original is compiled with `-ffp-contract=off` everywhere, as our game
code is: `tools/trial.py`, and since 29 December 2026 the program in `tests/original/` too. Before that, last digits of leg and head positions differed
though ours were right.

## What was compared

The judge is the original machine code, as the old port's translator turns it into C, without that port's hooks. For each input both
sides start from the same memory. The result, every byte of memory, and every call to a function outside the trial must be the same.
The 23 files are in `tests/trial_files.tsv`, each with the hard case it was chosen for.

| Test (default settings) | Apple chip | Intel Mac code (Rosetta) | Linux ARM | Linux x86-64 (qemu) |
|---|---|---|---|---|
| The disc's 537 room files: loaders, then collision and script functions | 33,802 inputs, 0 differ | 33,802, 0 differ | 33,802, 0 differ | 33,692, 0 differ |
| 533 functions on made-up memory, numbers a PS2 can hold | 88,771 inputs, 3 differ | 88,740, 3 differ | 17,832, 1 differs | 8,888, 1 differs |
| The same functions, any bits at all | 87,988, 486 differ | 87,960, 494 differ | 17,632, 73 differ | 8,762, 46 differ |

About one made-up input in six is left out because the original itself used an address the PS2 does not have, or never finished. The totals
print each time. Runs too slow for the time limit are left out too, so the
counts move a little from run to run. Seven to twelve functions never finished on made-up memory, so only the real files, if anything, test them.

**Tables:** 2,877 tables of starting values in 67 C files are byte for byte the disc's, addresses included. Only the 2,464 addresses of
quoted text move.

**Every difference on PS2 numbers has a known cause** (`tests/known_differences.tsv`): a matrix copy onto itself through a null pointer, and a
result the original never sets (`flFCVGetValue2`, for a channel kind it does not list).

**On any bits at all** the differences come from two choices made for speed. With both undone (`--variant exact`), 10 of 87,972 inputs
differ on the Apple chip:

| Choice | What differs | When it could matter |
|---|---|---|
| Addresses do not wrap at 4 GB | a wild index that wraps round to a valid address on the PS2 lands in the shut area and stops the program | only for an address of 2 GB or more; the PS2 has none in use there. Below that the sum is exact |
| Decimals read from memory are not checked | bits that are no number on a PC (infinity, "not a number") count as very large on the PS2 | whole numbers read as decimals |

Those 10 were not all traced one by one. The ones traced were bits that are no number, arrays overrun by impossible indexes, and
overlapping copies.

**Breaking the C on purpose** (a wrong wall limit; a floor list entry off by one) made the test fail both times. The wall limit was caught
by one input in 33,802, so touching several walls at once is thinly tested.

## Speed

The same C built the ordinary 64-bit way, against this way. Above 1 is slower. Best of 40 runs.

| Work | Apple chip | Intel Mac code (Rosetta) |
|---|---|---|
| Following pointers, all in the processor's cache | 1.83 | 1.48 |
| Following pointers through 6 MB | about 0.7 | about 0.8 |
| Wall grid lists | 0.91 | 1.03 |
| Unpacking bytes | 1.01 | 1.10 |
| Bone matrices, pointers only | 1.00 | 1.19 |
| Bone matrices, with decimals kept in the PS2's range | 2.95 | 2.57 |
| Bone matrices, every number checked as well (`full`) | 22 | 21 |

So the pointers cost little; imitating the PS2's decimals costs more. Never build with `full` except to track down a difference. These
are small loops, not the game.

## What the game's source must not do

- **Hold PS2 machine instructions (`asm`).** The tool stops and names the function. `port/replaced.tsv` lists the functions ours stand in
  for.
- **Call a function with the wrong number of arguments** where the file also shows its real form. clang refuses; correct the decompilation.
- **Count on what a local or register held before.** Locals start at 0 here.
- **Keep one of our own 8-byte pointers in game memory.** Use `game_address`, which stops the program if the pointer is not in the range.

Our build must keep to one clang (23.1.5) for all systems: clang 21 ignores the setting for tiny decimals in places, which gave
wrong answers in the test.

**How much of File 1 fits:** all 1,142 source files of main, SUBMAIN, DEMO, GAME and SINGLE run in the port. `tools/gamecode.py` changes some
things in the text before clang reads it: the 8-byte `long`, waits made of empty instructions, how printf-like functions find their arguments, the
end of interrupt routines, and the form of `sprintf` in files that do not give it. `port/corrections.tsv` lists six faults in five files that clang
refuses, such as a call that leaves out an argument, with the right text for each.

## The other way: 8-byte pointers, data converted at load

| | This way | Converting |
|---|---|---|
| Game source | unedited | every struct with a pointer, every raw offset (1,102 places in File 1) and 3,797 table addresses need work |
| Disc files | used as they are | a converter for each kind, with every field known |
| Debugger | shows pointers in memory as 4-byte numbers | shows everything |
| Memory checkers (AddressSanitizer) | cannot see inside the game's memory; clang's array-bounds traps do work | work |
| Compilers | clang only | any |

Converting would win if the game's types were all known, or if a system appeared that clang does not serve. It can still be done
later, one part at a time, for parts we rewrite.

## What was tried first

**clang's own 4-byte pointers (`__ptr32`):** it compiles on both Mac processors, but clang cuts the address to its low half and adds no
base, so the first use crashes; the Mac also refused to give memory below 4 GB. Every pointer in the source would need marking as well.

**A C++ pointer type or a source rewrite** was not tried: the second mechanism worked, and both would edit the source.

## Still unproven

- **Windows:** never run. **Real Intel and x86-64 machines:** only through translators.
- **The last bit of decimals.** The old translator rounds sums to the nearest number; a real PS2 cuts them off. Our results match the
  translator exactly, so both could differ from the console. The processor can be set to cut off at no cost, but only a
  recording from a real PS2 can judge it.
- **Threads:** `game_stack` is one for each thread; nothing has tested it. The game's jobs do not switch stacks (docs/START_UP.md).
- **The programs that share memory** (DEMO, NETWK and others): only main, SUBMAIN, GAME and SINGLE were loaded.
- **printf-like functions** were called, but their extra arguments were not compared.
- **A debugger session:** line numbers should survive the tool; not tried.
- **File 2.**
