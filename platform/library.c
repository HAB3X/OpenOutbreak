#include "library.h"

#include <stddef.h>

#ifdef _WIN32
#include <windows.h>

void *library_open(const char *const *files) {
    void *found = NULL;
    for (; !found && *files; files++)
        found = (void *)LoadLibraryA(*files);
    return found;
}

void *library_find(void *library, const char *name) { return (void *)GetProcAddress((HMODULE)library, name); }
#else
#include <dlfcn.h>

void *library_open(const char *const *files) {
    void *found = NULL;
    for (; !found && *files; files++)
        found = dlopen(*files, RTLD_NOW | RTLD_LOCAL);
    return found;
}

void *library_find(void *library, const char *name) { return dlsym(library, name); }
#endif
