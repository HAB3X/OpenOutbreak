// Folders for tests, the same way on every system.
#pragma once

#include <dirent.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

// `place` ends with XXXXXX, which becomes something nobody has.
static inline bool folder_of_its_own(char *place) {
#ifdef _WIN32
    return _mktemp(place) && mkdir(place) == 0;
#else
    return mkdtemp(place) != NULL;
#endif
}

// Every folder that the path of a file leads through.
static inline void folders_make(const char *file) {
    char part[512];
    snprintf(part, sizeof part, "%s", file);
    for (char *c = part + 1; (c = strchr(c, '/')); *c++ = '/') {
        *c = '\0';
#ifdef _WIN32
        mkdir(part);
#else
        mkdir(part, 0755);
#endif
    }
}

// How many things are in it, and the path of the last one.
static inline int folder_holds(const char *path, char *last, size_t room) {
    DIR *folder = opendir(path);
    int count = 0;
    for (struct dirent *entry; folder && (entry = readdir(folder));)
        if (strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0) {
            snprintf(last, room, "%s/%s", path, entry->d_name);
            count++;
        }
    if (folder)
        closedir(folder);
    return count;
}

// With all it holds. Only for folders that folder_of_its_own made. False when something would not go.
static inline bool folder_delete(const char *path) {
    char inside[512];
    struct stat what;
    while (folder_holds(path, inside, sizeof inside) > 0)
        if (stat(inside, &what) == 0 && S_ISDIR(what.st_mode) ? !folder_delete(inside) : remove(inside) != 0)
            return false;
    return rmdir(path) == 0;
}
