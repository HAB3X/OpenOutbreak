// Reads the player's disc image: a plain ISO 9660 file system, sectors of 2,048 bytes.
#include "port.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static FILE *image;
static DiscFile root;

static uint32_t read32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

void disc_read(uint32_t sector, uint32_t count, void *to) {
#ifdef _WIN32
    int moved = _fseeki64(image, (int64_t)sector * SECTOR, SEEK_SET);
#else
    int moved = fseeko(image, (off_t)sector * SECTOR, SEEK_SET);
#endif
    if (moved || fread(to, SECTOR, count, image) != count)
        stop_program("the disc image could not be read at sector %u (%u sectors)", sector, count);
}

void disc_open(const char *path) {
    uint8_t volume[SECTOR];
    image = fopen(path, "rb");
    if (!image)
        stop_program("the disc image %s cannot be opened", path);
    disc_read(16, 1, volume);   // ISO 9660 keeps the description of the disc there
    if (memcmp(volume + 1, "CD001", 5) != 0)
        stop_program("%s is not a disc image this program knows (ISO 9660)", path);
    root = (DiscFile){read32(volume + 156 + 2), read32(volume + 156 + 10)};
}

// One name in one folder. In the folder's list each entry starts with its own length; an entry never crosses a sector.
static bool find_in(DiscFile folder, const char *name, size_t length, DiscFile *found) {
    for (uint32_t s = 0; s * SECTOR < folder.size; s++) {
        uint8_t list[SECTOR];
        disc_read(folder.sector + s, 1, list);
        for (uint32_t at = 0; at + 33 < SECTOR && list[at] != 0; at += list[at]) {
            const char *entry = (const char *)list + at + 33;
            size_t entry_length = list[at + 32];
            const char *version = memchr(entry, ';', entry_length);
            if (version)
                entry_length = (size_t)(version - entry);
            if (entry_length == length && strncasecmp(entry, name, length) == 0) {
                *found = (DiscFile){read32(list + at + 2), read32(list + at + 10)};
                return true;
            }
        }
    }
    return false;
}

bool disc_find(const char *path, DiscFile *file) {
    DiscFile here = root;
    for (;;) {
        path += strspn(path, "\\/");
        size_t length = strcspn(path, "\\/;");
        if (length == 0 || !find_in(here, path, length, &here))
            return false;
        path += length;
        if (*path == '\0' || *path == ';') {
            *file = here;
            return true;
        }
    }
}

// An archive has its members' places and sizes first, then where the list of their names is: 48 bytes each, 32 of them the name. Some
// archives keep that last address just before the first member instead.
bool disc_find_member(DiscFile archive, const char *name, DiscFile *member) {
    enum { NAME_ROW = 48, NAME = 32 };
    uint8_t first[SECTOR];
    disc_read(archive.sector, 1, first);
    if (memcmp(first, "AFS", 4) != 0)
        return false;
    uint32_t count = read32(first + 4), sectors = (8 + (count + 1) * 8 + SECTOR - 1) / SECTOR;
    uint8_t *table = malloc((size_t)sectors * SECTOR);
    if (!table)
        stop_program("no memory for an archive's list");
    disc_read(archive.sector, sectors, table);
    uint32_t names = read32(table + 8 + count * 8);
    if (!names && count) {
        uint32_t place = read32(table + 8) - 8;
        disc_read(archive.sector + place / SECTOR, 1, first);
        names = read32(first + place % SECTOR);
    }
    bool found = false;
    uint8_t *list = malloc((size_t)(count * NAME_ROW / SECTOR + 2) * SECTOR);
    if (!list)
        stop_program("no memory for an archive's list");
    if (names)
        disc_read(archive.sector + names / SECTOR, (count * NAME_ROW + SECTOR - 1) / SECTOR, list);
    for (uint32_t i = 0; names && i < count && !found; i++)
        if (strncasecmp((const char *)list + i * NAME_ROW, name, NAME) == 0) {
            *member = (DiscFile){archive.sector + read32(table + 8 + i * 8) / SECTOR, read32(table + 12 + i * 8)};
            found = true;
        }
    free(list);
    free(table);
    return found;
}
