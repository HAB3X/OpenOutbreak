#include "sdl.h"

#include "library.h"
#include "port.h"

SdlCalls sdl;

static const char *const files[] = {
#if defined(__APPLE__)
    "@executable_path/../Frameworks/libSDL3.0.dylib", "@executable_path/libSDL3.dylib", "libSDL3.dylib", "/opt/homebrew/lib/libSDL3.dylib", "/usr/local/lib/libSDL3.dylib",
#elif defined(_WIN32)
    "SDL3.dll",
#else
    "libSDL3.so.0",
#endif
    NULL,
};

void sdl_load(void) {
    void *library = library_open(files);
    if (!library)
        stop_for_player("OpenOutbreak needs %s, and it is not beside the program or on this computer.", files[0]);
#define X(name)                                                                                                                  \
    sdl.name = (__typeof__(name) *)library_find(library, #name);                                                                 \
    if (!sdl.name)                                                                                                               \
        stop_for_player("This computer's SDL3 is too old: it has no %s.", #name);
    SDL_CALLS(X)
#undef X
    sdl.SDL_SetMainReady();
}
