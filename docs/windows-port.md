# Windows: what a port would take (assessed 2026-10-23)

Method: every source file of the runtime (`ps2-native-runtime/runtime/src`, `hw`) and of this repository's `src/` was syntax-checked with
`x86_64-w64-mingw32-g++ -std=c++20 -fsyntax-only` against Homebrew's SDL3 headers (nothing was linked or run: there is no Windows machine here).

## Already portable
- The game layer (`src/*.cpp`: the menus, controls, partner AI, mods, widescreen ...), `packs/re4` and `tests/` compile with
  MinGW-w64 (since 2026-12-01: `lobbytrace.cpp` no longer needs BSD sockets, `re4_enemies.cpp` includes `<algorithm>`). Both
  games cross-build and link from the Mac; how to, and what was run under Wine: [building-windows.md](building-windows.md).
- The recompiled game code is plain C (`build/generated`), and the runtime has both a Metal and an OpenGL presenter/device
  (`presentgl.cpp`, `gldevice.cpp`), so the graphics don't have to be written again. `cpu.cpp` already switches host stacks on x86-64 as well as arm64.

## What failed, the fix, and where it stands (updated 2026-12-01)
The runtime's rows are done on branch port-windows-runtime; how each is done is in `ps2-native-runtime/docs/windows.md`.
"Wine" means tested under Wine 8.17 on this Mac; nothing has run on a real Windows PC yet.

| file | problem | fix | status |
|---|---|---|---|
| `memory.cpp` | the EE's 4 GB address space is an `mmap` reservation with a SIGSEGV handler that names the guest address; `execinfo.h` | sections mapped into `VirtualAlloc2` placeholders with `MapViewOfFile3` (an older release-and-map way as the fallback), a vectored exception handler; the call stack as `module+offset` | done, Wine (both ways) |
| `cpu.cpp` | `mmap`/`mprotect` host stacks; `CallOnHostStack`'s x86-64 asm uses the System V registers (rdi); `_longjmp` across a switched stack | `VirtualAlloc` stacks with a guard; rcx and 32 bytes of shadow space; `__builtin_setjmp`/`__builtin_longjmp` (`PS2_HOST_SETJMP`), which walk no frames | done, Wine (nonvolatile xmm kept) |
| `log.cpp` | mach thread time (`mach_thread_self`, `mach_timebase_info`) for the per-thread CPU counters; `funopen` for the log's tee | `GetThreadTimes`; MMCSS for the frame-deadline threads; stderr through a pipe and a thread, drained by `ExitNow` | done, Wine (thread times read 0 under Wine on macOS) |
| `control.cpp` | `mkfifo` for `--control` (a test tool, not needed to play) | the named pipe `\\.\pipe\<name>` | done, Wine |
| `iop/avetcp*.cpp` | BSD sockets (`arpa/inet.h`), sysctl and resolv for the host's network | `iop/hostnet.h`: Winsock 2, `GetAdaptersAddresses` | done, Wine (`ps2_avetcp_test`) |
| `src/lobbytrace.cpp` | BSD sockets (only `ntohs`) | the port's two bytes read in order; no socket header | done, Wine (both games run) |
| `kernel.cpp`, `iop/mc2.cpp`, `iop/mcserv.cpp`, `iop/servers.cpp` | `localtime_r`, `gmtime_r`, `tm_gmtoff` | MinGW's own (`_POSIX_THREAD_SAFE_FUNCTIONS`); the offset from `_mkgmtime` | done, Wine |
| `ipu/mpeg.cpp` | `M_PI` | `std::numbers::pi` | done, Wine (movie frames identical to the Mac's) |
| `hw/ee/vu1translate.cpp` | `slots = {}` on an aggregate with gcc | `slots = Slots{}` | done |
| `ui/overlay.cpp` | the fonts embedded in a Mach-O section | PE's `.rdata` on Windows | done (builds; not drawn under Wine) |
| file paths | UTF-8 paths through the narrow C functions | a manifest with the UTF-8 code page (`ps2_windows_program`) | done, Wine |
| CMake | `project(... OBJCXX)`, `-framework Metal`, `metaldevice.mm`, `presentmetal.mm`; clang-only flags | Apple-only; SDL3 from a prefix; clang-only flags only for clang; `-static` MinGW libraries | done |
| the apps | `make_app.py` and the launcher are macOS-only (`.app`, `ditto`, ad hoc signing) | `tools/make_windows.py`: a plain folder and zip per game, started by `Play.cmd`; a launcher is a proposal ([windows-launcher-proposal.md](windows-launcher-proposal.md)) | folders made; `Play.cmd` not run on Windows ([building-windows.md](building-windows.md)) |

`overlay.cpp` also showed an error in the check, only because the `PS2_FONTS_DIR` definition comes from CMake.

## Verdict
Not hard to *compile* (about a dozen files), but the two hard parts are `memory.cpp` (the 4 GB address trick and its fault handler: the whole speed of the
runtime rests on a guest load being one host load) and `cpu.cpp` (stack switching and `longjmp` under the Windows x64 ABI). Each is a day or two of careful work, and none of it
can be tested without a Windows machine. The recompiled game code needs no change. A Windows build would also need the OpenGL device checked against the games' draw
paths (Metal is the one that has been used), and a Windows signing/packaging story.

If the aim is only "play it on Windows", the existing Windows recompilation of the same games by another author may be the shorter road; what this repository adds on top is the English patch, the PC controls, the
partner AI and the editor tools, which are portable (the Python tools and the game layer).
