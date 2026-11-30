# The runtime on Linux

The runtime builds for Linux on x86_64 and arm64 with clang, as well as for macOS and Windows. gcc is untested: Ubuntu's gcc
turns on `_FORTIFY_SOURCE`, which makes glibc's `_longjmp` its checking version, and that one refuses a jump to a frame on
another stack, which is what the runtime's host stacks do (build with `-U_FORTIFY_SOURCE` if you try gcc). This page says how each host-dependent part is done on Linux and why. How to build and run the games is in the
game repository's docs/building-linux.md.

## Building

    cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=<SDL3's install prefix>

- **SDL3** is found with `find_package(SDL3 CONFIG)`, as on the other hosts. A distribution's SDL3 package works if it is
  3.4 or later; otherwise build SDL3 from source.
- **OpenGL** is loaded through SDL (`SDL_GL_GetProcAddress`), so nothing links libGL or libEGL: SDL opens whichever the
  desktop uses (GLX on X11, EGL on Wayland and with the offscreen driver).
- **Libraries**: pthread, `resolv` (the DNS servers) and `dl`. Programs link with `-rdynamic` so that a crash's call stack
  (`backtrace_symbols`) names the recompiled functions, whose names are their guest addresses.
- **Metal** is Apple's: `hw/hw/nometal.cpp` and `runtime/src/presentnometal.cpp` stand in for it, and a game's `metal`
  renderer setting falls back to OpenGL with a log line, as on Windows.
- **Building for x86_64 on an arm64 machine** (or the other way): the game repository's `tools/linux-x86_64-clang.cmake`
  aims clang and lld at `x86_64-linux-gnu` with Debian/Ubuntu multiarch libraries.

## Where Linux differs

macOS and Linux share `platform_posix.cpp` and `iop/hostnet_posix.cpp`. Each adds a small file of its own:

| piece | shared (POSIX) | Linux's own | macOS's own |
|---|---|---|---|
| the EE's address space | a 4 GB `PROT_NONE` reservation; each block a `shm_open` object (unlinked at once) mapped `MAP_SHARED | MAP_FIXED` at each of its places | | |
| faults | `sigaction` for SIGSEGV and SIGBUS on the alternate stack; `execinfo` call stacks (glibc has them) | | |
| host stacks | `mmap` with a `PROT_NONE` guard | | |
| `setjmp`/`longjmp` | `_setjmp`/`_longjmp` (`PS2_HOST_SETJMP`): glibc's restore registers only and walk no frames, like macOS's | | |
| the log's stderr tee | a `FILE` whose writes go to the old stderr and the log | `fopencookie` | `funopen` |
| `--control` | a FIFO at the path | | |
| frame-deadline threads | | ordinary scheduling (below) | the time constraint policy |
| thread CPU times | | `pthread_getcpuclockid`'s clock | `thread_info` |
| settings folder | | `$XDG_DATA_HOME`, else `~/.local/share` | `~/Library/Application Support` |
| AVE-TCP's sockets | BSD sockets; the interface's address from `getifaddrs`; DNS servers from `res_ninit` | `MSG_NOSIGNAL` on sends, `SIOCOUTQ` for the queued bytes, `TCP_KEEPIDLE` | `SO_NOSIGPIPE`, `SO_NWRITE`, `TCP_KEEPALIVE` |
| the default route | | `/proc/net/route` (the up gateway route to 0.0.0.0/0 with the lowest metric) | the routing table through `sysctl` |
| the PC menus' fonts | embedded with `.incbin` | ELF's `.rodata` | Mach-O's `__DATA,__const` |

Notes on the choices:

- **Shared memory.** `memfd_create` would avoid the name, but `shm_open` works on both hosts and the name is unlinked as soon
  as it is open, so the shared code stays one path.
- **Thread CPU times.** The clock id is taken while the thread runs. After it ends the kernel refuses the clock (`EINVAL`) and
  the log keeps the last time it read, which is what macOS's handle gives too.
- **No deadline scheduling.** `SCHED_DEADLINE` and the real-time policies need privileges an ordinary desktop user lacks, and
  a real-time thread that spins would hold a core from the desktop. The runtime logs once that the frame threads keep the
  ordinary policy. If a busy machine drops frames, this is the first place to look (rtkit's `MakeThreadRealtime` over D-Bus
  is the polite way to ask).
- **Guest memory seen at two mirrors.** The compiler treats two different addresses as different memory. A test that writes at
  one mirror and reads at another must use volatile accesses (`runtime/tests/platform`): clang 21 at -O2 on arm64 moved the
  read above the write.

- **The end of a run.** `DisplayClose` leaves SDL loaded (no `SDL_Quit`): the program ends straight after, and the render
  thread still holds its OpenGL context. With Mesa's llvmpipe, unloading the library under it crashed the driver's own
  threads (SIGSEGV at a code address inside libgallium) before the program ended.
- **The default route's DNS.** On a systemd-resolved system `res_ninit` gives its stub, 127.0.0.53. The game is handed that
  address; AVE-TCP's stand-in sends through the host's own sockets, so the loopback address works.

## Tested

On Ubuntu 26.04 in a Lima VM on an Apple M4 (arm64 natively, x86_64 under Rosetta 2):

- `ps2_platform_test` and `ps2_avetcp_test` pass on both. `ReadHost` gave the address, mask, router and DNS server that
  `ip route` and `/etc/resolv.conf` show.
- Both games ran headless through SDL's `offscreen` video driver and Mesa's llvmpipe (OpenGL 3.3 on the CPU), to a
  scenario in play with sound, on both architectures (the game repository's docs/building-linux.md).

Not tested: a GPU driver, a window on X11 or Wayland, sound through a device, controllers, gcc.
