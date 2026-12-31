// A file written beside the old one takes its place in one step, so that a computer that goes off in between has one of the two whole.
#pragma once

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

static inline bool replace_file(const char *fresh, const char *path) {      // rename() does not go over a file that is there
    if (MoveFileExA(fresh, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return true;
    DWORD why = GetLastError();
    errno = why == ERROR_DISK_FULL ? ENOSPC : why == ERROR_PATH_NOT_FOUND || why == ERROR_FILE_NOT_FOUND ? ENOENT : EACCES;
    return false;
}
#else
static inline bool replace_file(const char *fresh, const char *path) { return rename(fresh, path) == 0; }
#endif
