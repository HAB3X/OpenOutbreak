# Building for x86_64 Linux on an arm64 Linux machine (docs/building-linux.md): clang and lld aimed at x86_64, finding the
# x86_64 libraries and headers Debian/Ubuntu's multiarch installs (packages named NAME:amd64) under the same root
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(CMAKE_C_COMPILER clang)
set(CMAKE_CXX_COMPILER clang++)
set(CMAKE_C_COMPILER_TARGET x86_64-linux-gnu)
set(CMAKE_CXX_COMPILER_TARGET x86_64-linux-gnu)
set(CMAKE_LINKER_TYPE LLD)
set(CMAKE_LIBRARY_ARCHITECTURE x86_64-linux-gnu)
# pkg-config's x86_64 files only (SDL3's build asks it for Wayland, PipeWire and the rest)
set(ENV{PKG_CONFIG_LIBDIR} /usr/lib/x86_64-linux-gnu/pkgconfig:/usr/share/pkgconfig)
