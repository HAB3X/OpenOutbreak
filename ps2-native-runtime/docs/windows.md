# The runtime on Windows

The runtime builds for Windows x64 with MinGW-w64 (cross-compiled from a Mac, or on Windows with MSYS2), as well as for macOS
on arm64 and x86_64. This page says how, how each host-dependent part is done on Windows and why, what has been tested under
Wine, and what still has to be checked on a real Windows PC.

## Building

From a Mac, with Homebrew's `mingw-w64` and SDL3 built for MinGW:

    cmake -S . -B build-win -G Ninja -DCMAKE_TOOLCHAIN_FILE=mingw-w64-toolchain.cmake -DCMAKE_PREFIX_PATH=<SDL3 for MinGW>

The toolchain file sets `CMAKE_SYSTEM_NAME Windows`, the `x86_64-w64-mingw32-` compilers, the MinGW sysroot as
`CMAKE_FIND_ROOT_PATH`, and `CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER`.

- **The recompiler runs on the build machine.** It is Python (`recomp/*.py`, `tools/disc.py`), run at build time by
  `find_package(Python3)`'s interpreter. With the find mode for programs set to NEVER that is the build machine's own Python,
  so nothing needs a separate host build.
- **SDL3** is found with `find_package(SDL3 CONFIG)` from `CMAKE_PREFIX_PATH` (or `SDL3_DIR`).
- **Metal** and Objective-C++ are built only on Apple. Elsewhere `hw/hw/nometal.cpp` and `runtime/src/presentnometal.cpp`
  return no Metal device and no Metal presenter, and `display.cpp` already falls back to OpenGL. The OpenGL code loads its
  functions with `SDL_GL_GetProcAddress`, which on Windows also finds OpenGL 1.1's functions in `opengl32.dll`, so no loader
  library is needed.
- **Flags only clang knows** (`-fno-strict-float-cast-overflow`, `-Wno-parentheses-equality`) are passed only to clang.
- **Libraries**: `ws2_32` (Winsock), `iphlpapi` (the network adapters), `avrt` (MMCSS). MinGW builds link `-static`, so
  libstdc++, libgcc and winpthread are inside the program and only `SDL3.dll` sits beside it.
- **`ps2_windows_program(target)`** gives a program what it needs on Windows (it does nothing elsewhere): the manifest
  `runtime/windows/program.manifest` and `SDL3.dll` copied beside it. The manifest makes UTF-8 the code page of the narrow
  functions (Windows 10 1903 and later), so `fopen` and the rest open the runtime's UTF-8 paths as they are; it also turns on
  long paths and per-monitor DPI. Every runtime program should call it; the runtime's tests do.

## Where the hosts differ

Two small interfaces hold everything that differs. Windows has one file for each; macOS and Linux share a POSIX file and add
a small one of their own (docs/linux.md). The rest of the runtime is the same code on all of them.

| interface | macOS | Linux | Windows |
|---|---|---|---|
| `runtime/src/platform.h` | `platform_posix.cpp` + `platform_mac.cpp` | `platform_posix.cpp` + `platform_linux.cpp` | `platform_win32.cpp` |
| `runtime/src/iop/hostnet.h` | `iop/hostnet_posix.cpp` + `iop/hostnet_mac.cpp` | `iop/hostnet_posix.cpp` + `iop/hostnet_linux.cpp` | `iop/hostnet_win32.cpp` |

### The EE's address space (`MapGuestSpace`)

A guest load is one host load: `ps2_mem + address`, where the 4 GB after `ps2_mem` hold main memory at its five mirrors, the
extra memory at the same mirrors, and the scratchpad, with nothing mapped anywhere else so that a stray address faults.

On Windows each block of memory is a pagefile-backed section (`CreateFileMapping`), and each of its places is a view of it.
There are two ways to put the views at fixed places in a 4 GB reservation:

1. **Placeholders (the way taken).** `VirtualAlloc2` reserves the 4 GB as one placeholder, `VirtualFree` with
   `MEM_PRESERVE_PLACEHOLDER` splits a piece off its front at each view's edges, and `MapViewOfFile3` with
   `MEM_REPLACE_PLACEHOLDER` maps each view in place of its piece. The address space is never free between the steps, so no
   other thread can take part of it. The unmapped pieces stay reserved placeholders, so touching them faults. This needs
   Windows 10 1803 or later. The two functions are looked up in `kernelbase.dll` at run time, so the program still starts
   where they are missing.
2. **The older way (the fallback).** Find 4 GB free with `VirtualAlloc`, release it, then map each view with
   `MapViewOfFileEx` at its address and reserve each gap with `VirtualAlloc(MEM_RESERVE)`. Another thread can allocate in
   the window between the release and the mapping, so the whole is retried up to 16 times. It is used only when the first
   way fails (logged as `memory: no placeholders (...)`), or when `PS2_WIN32_NO_PLACEHOLDERS` is set, which exists to test it.

Views start on Windows' 64 KB allocation granularity, so each block's size is rounded up to it. This changes one thing: the
scratchpad's 16 KB takes 64 KB, so guest addresses 0x70004000-0x7000FFFF read and write memory on Windows where they fault on
macOS. Nothing should touch them.

### Faults (`HandleFaults`)

macOS uses a `SIGSEGV`/`SIGBUS` handler. On Windows a vectored exception handler runs first, before any frame's handler:

- An access violation in the guest's 4 GB is reported with the guest address
  (`[ps2] access violation: the guest touched unmapped address 0x10000000`), the instruction's place as `module+offset`, and the
  host's call stack; then the program ends with the exception's code.
- A fatal exception while the thread runs on one of the guest's switched stacks (see below) is reported and ends the program
  the same way. Windows' own search for a handler cannot walk those frames, so without this the program would end with no
  report.
- Any other exception is left alone: a library may handle its own. If no one handles it, an unhandled-exception filter
  reports it.

The call stack is printed as `module+offset` lines for `x86_64-w64-mingw32-addr2line`. Windows has no symbol names at run
time, so `Backtrace()`'s "guest stack" line (the recompiled functions' names on macOS) is empty there.

### The guest's stacks, and its setjmp and longjmp (`cpu.cpp`, `recomp.h`)

A game's own threads switch stacks (`ps2_switch_stack`): the code runs on a 2 MB host stack of its own
(`AllocateStack`: `VirtualAlloc`, the lowest 16 KB `PAGE_NOACCESS` as a guard). `CallOnHostStack` follows each ABI: on
Windows x64 the argument goes in `rcx` and the callee gets its 32 bytes of shadow space; on System V the argument goes in `rdi`.

The game's `longjmp` goes back to the host's place its `setjmp` kept, often on another stack. MinGW's C library `longjmp`
unwinds the frames in between by their SEH unwind records (`RtlUnwindEx`), which checks the frames against the thread's stack
limits, and a switched stack is outside them. So the runtime keeps and goes back to its places with `PS2_HOST_SETJMP` and
`PS2_HOST_LONGJMP` (`recomp.h`): `_setjmp`/`_longjmp` on macOS, which only restore registers, and the compiler's own
`__builtin_setjmp`/`__builtin_longjmp` on Windows, which restore the frame and stack pointers and walk nothing. The function
that calls `__builtin_setjmp` saves every nonvolatile register its caller uses in its own frame, Windows x64's `xmm6`-`xmm15`
included, so the caller gets them back. `__builtin_longjmp` may not be in the same function as its `__builtin_setjmp`, so
`kernel.cpp`'s `LeaveThread` is never inlined. The recompiler writes `PS2_HOST_SETJMP` at a game's setjmp calls.

The thread's stack limits in its TEB are left as they are: nothing in the program reads them on a switched stack (MinGW's
`___chkstk_ms` only touches pages, and the stacks are committed whole).

### Threads and the log

- **CPU time** of each counted thread: `GetThreadTimes` through a duplicated handle that stays good after the thread ends
  (macOS: Mach's `thread_info`).
- **Frame-deadline threads** join MMCSS's "Games" task (`AvSetMmThreadCharacteristics`), Windows' scheduling for work due
  each frame (macOS: the time-constraint policy).
- **stderr's tee** to `logs/latest.log`: macOS replaces `stderr` with a `funopen` stream. MinGW has no such stream, so on
  Windows file descriptor 2 becomes a pipe's writing end and a thread copies what comes to where stderr went and to the log.
  The copy is asynchronous, so every immediate exit goes through `ExitNow` (`runtime.h`), which waits until the pipe is empty
  before `_exit`. A program with no console has no stderr to keep; only the log gets the lines.
- The log file is opened by its UTF-8 path with `_wopen`.

### The rest

- **Settings folder**: `%APPDATA%\` (macOS: `~/Library/Application Support/`).
- **The local time's UTC offset** (the PS2's time zone setting): `_mkgmtime` of the local time, less the time (macOS:
  `tm_gmtoff`). `localtime_r` and `gmtime_r` come from MinGW's `time.h` (`_POSIX_THREAD_SAFE_FUNCTIONS`).
- **`--control`**: macOS makes a FIFO at the path. Windows serves the named pipe `\\.\pipe\<the path's file name>`. A writer
  opens it, writes lines and closes it; the next writer connects after.
- **AVE-TCP** (`hostnet.h`): Winsock 2, started on first use. A connect under way is `WSAEWOULDBLOCK`; a failed connect is read
  from `SO_ERROR` even when the socket doesn't show as writable. The keep-alive timings are `TCP_KEEPIDLE`, `TCP_KEEPINTVL` and
  `TCP_KEEPCNT` (Windows 10 1709 and later). Windows can't say how much of a socket's send buffer is queued, so the room to send
  is the most the status can show while the socket takes writes, and none while it doesn't. The host's address, mask, router
  and DNS servers come from `GetAdaptersAddresses`: the first adapter that is up with an IPv4 gateway.

## What Wine proved

Wine 8.17 (x86_64, under Rosetta 2 on an Apple M4), a new prefix. The programs were built by the cross build above.

| test | result |
|---|---|
| `ps2_platform_test` | all passed: main and extra memory at their mirrors and the scratchpad; a switch to a guest stack, a second switch, a longjmp back to the first switched stack and one to the host's own, twice, with `xmm6` and `xmm15` kept across; an unmapped guest address reported and the program ended; a host fault on a switched stack reported and the program ended; a log in a folder with a non-ASCII name holding every line written before `ExitNow`; `fopen` of a non-ASCII UTF-8 path; the UTC offset; `%APPDATA%`; a line through the named pipe |
| the same with `PS2_WIN32_NO_PLACEHOLDERS=1` | all passed (the older mapping) |
| `ps2_avetcp_test` (Winsock) | all 31 checks passed |
| `ps2_ipu_movie` on File 1's `PS2option.sfd` | PASS; the 10 frames written are byte-identical to the arm64 Mac's |

Where Wine and Windows differ, as far as these tests show:

- Wine 8.17 has `VirtualAlloc2` and `MapViewOfFile3` with placeholders, so the placeholder way ran. Real Windows 10 1803 and
  later takes the same way.
- Wine on macOS gives a thread's CPU time only through `GetCurrentThread()`'s pseudo-handle and zeros through any other, so
  `--fps`'s per-thread CPU times read 0 under Wine. The test marks this as a Wine skip. Real Windows should count them.
- Wine honours the manifest's UTF-8 code page: without it `fopen` of a UTF-8 path failed (code page 1252); with it, it opened.
- Under Wine, MinGW's own `longjmp` across a switched stack happened to work in a small probe, so Wine can't show the failure
  `__builtin_longjmp` avoids. That choice rests on how Windows' `RtlUnwindEx` checks frames, not on a failure seen here.

## What remains for a real Windows PC

None of this has run on Windows itself. To check there:

1. `ps2_platform_test`, `ps2_avetcp_test` and `ps2_ipu_movie`, as above.
2. The OpenGL presenter and renderer drawing a game: Wine's tests here are headless.
3. A guest fault on a switched stack ending with the report (the vectored handler's foreign-stack case).
4. MMCSS's effect on frame pacing, and `--fps`'s thread times.
5. A stack overflow on a switched stack ends the program with no report: Windows can't deliver the exception on a stack with
   no room left. Overflowing the guest's 2 MB host stacks hasn't been seen on macOS.
