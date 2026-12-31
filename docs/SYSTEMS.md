# Mac, Linux and Windows

Both games are built on a Mac for five systems. This page says how each was tried, and what nobody has tried yet.

| System | Made with | Tried where |
|---|---|---|
| Mac with Apple's chip | clang | on such a Mac |
| Mac with an Intel chip | clang | on the same Mac, translated by Rosetta |
| Linux, Intel and ARM | the Mac's clang; headers, libraries and linking from Ubuntu 22.04 in the Lima machine `bh-linux` | in that machine. Intel programs are translated there by Rosetta, and the processor draws, not a graphics card (Mesa's llvmpipe) |
| Windows, 64 bit | the Mac's clang, and MinGW-w64 to link | in Wine 10 in the same machine, with the same translation and drawing |

**Nobody has run them on a real Intel Mac, Linux computer or Windows computer yet.** Real graphics cards and their drivers, controllers and the speed are therefore open there.

## The same digits everywhere

A whole scenario is played by its script and the game's state held against the original's kept answers. Hellfire (File 1, 7,917 lines) has the same digits on all five
systems. Flashback (File 2, 12,872 lines) has them on Apple's chip, on Intel Linux and on Windows.

## What differs by system

- **Small answers.** Many files of the game read 4 bytes of an answer that has 1 or 2. On the PS2, and on Apple's systems, the rest is filled; elsewhere an Intel chip leaves in it what
  was there. So each function fills its answer itself (`loweredType` in `tools/lower/lower.cpp`). Without that a spoken part of Hellfire was missing on Windows and Linux.
- **Linux asks for glibc 2.35 at most** (Ubuntu 22.04 and what came after it). `tools/linux_vm.py` stops when a program asks for more. SDL3 is looked for in `lib/` beside the program first.
- **Windows needs `SDL3.dll` beside the program,** and Windows 10 from May 2019 on, which knows UTF-8 file names (`platform/windows.manifest`).
- **The Windows program opens no console.** What it prints goes to whoever started it, or into a file; started by hand from a console it writes there.
- **Windows cannot exchange a running program for another.** When a disc is the other game's, or the player restarts, the first program stays without a window until the second ends, and
  ends as that one did (`platform/become.c`).
- **Without Vulkan or SDL3** the program says so in one sentence on stderr and ends with status 1. Without Vulkan a box says it too, unless a console, a file or the launcher gets the sentence.
- **With two graphics cards** the better one that can draw the game is taken: one of its own before one inside the processor, then the newer Vulkan, then the larger memory. When it does not
  open, the next one is tried. The log names the one taken and why another was not.
- **Secure logins to servers** work on the Mac only (`network/secure_line_other.c`).

## When it crashes on Windows

The report names the game's functions, and gives places in our own as "the program + 1234". This says which line that is:

```
x86_64-w64-mingw32-addr2line -f -e build/port/windows-x86_64/outbreak.exe 0x140001234
```

Rosetta cannot hand a crash to Wine ("invalid gdt selector"); qemu can.

## By hand in Wine

```
limactl shell bh-linux wine build/port/windows-x86_64/outbreak.exe --disc /path/to/disc.iso --fast --no-window --steps 1500
```

`python3 -I tools/port.py test windows-x86_64` runs the tests of our own parts there. One of the network tests counts faults by the second and can fail when the machine is very slow.
