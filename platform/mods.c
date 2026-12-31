#include "mods.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../drawing/mod_textures.h"
#include "port.h"

enum { MOST_FILES = 256, MOST_BYTES = 0x180000 };        // the game unpacks textures from there on in the memory it reads a character into (nbd_loading.c)

static ModFile files[MOST_FILES];
static uint32_t file_count;

const ModFile *mod_file(uint32_t sector) {
    for (uint32_t i = 0; i < file_count; i++)
        if (files[i].sector == sector)
            return &files[i];
    return NULL;
}

// ---- A character's file: a list of its sections (mark, place, size, count), then these. The fifth, SDW, is the body that throws the shadow; other people's files
// have none, and most mods are made from those. Without it a player's character has no shadow, so then the disc's own is lent: it was made for the same bones.

enum { SECTION = 16, SHADOW = 4, HEAD = 0x80, ALIGNED = 64, SHADOW_BYTES = 0x1324 };       // the game copies so many bytes, whatever the list says

static uint32_t word(const uint8_t *file, uint32_t at) {
    uint32_t value;
    memcpy(&value, file + at, sizeof value);
    return value;
}

static bool has_shadow(const uint8_t *file, uint32_t size) {
    uint32_t at = SHADOW * SECTION;
    return size > HEAD && word(file, 4) >= at + SECTION && memcmp(file + at, "SDW", 4) == 0 && word(file, at + 4) < size;
}

// Both with room for MOST_BYTES. Answers the new size, or the old one when the shadow does not fit
static uint32_t with_shadow_of(uint8_t *mod, uint32_t size, const uint8_t *own, uint32_t own_size) {
    if (has_shadow(mod, size) || !has_shadow(own, own_size))
        return size;
    uint32_t from = word(own, SHADOW * SECTION + 4), bytes = own_size - from < SHADOW_BYTES ? own_size - from : SHADOW_BYTES;
    uint32_t start = word(mod, 4), moved = start < HEAD ? HEAD : 0, at = (size + moved + ALIGNED - 1) / ALIGNED * ALIGNED;
    if (start > size || at + SHADOW_BYTES > MOST_BYTES)
        return size;
    if (moved) {                                          // a list so short has no place for a fifth: all behind it goes further down
        memmove(mod + start + moved, mod + start, size - start);
        memset(mod + start, 0, moved);
        for (uint32_t i = 0; i < start / SECTION && i < SHADOW; i++) {
            uint32_t place = word(mod, i * SECTION + 4);
            if (place >= start) {
                place += moved;
                memcpy(mod + i * SECTION + 4, &place, sizeof place);
            }
        }
    }
    const uint32_t row[SECTION / 4] = {0, at, bytes, 0};
    memset(mod + size + moved, 0, at + SHADOW_BYTES - size - moved);
    memcpy(mod + SHADOW * SECTION, row, sizeof row);
    memcpy(mod + SHADOW * SECTION, "SDW", 4);
    memcpy(mod + at, own + from, bytes);
    return at + SHADOW_BYTES;
}

static bool add_character(const char *name, const char *path) {
    DiscFile archive, characters, character;
    if (file_count == MOST_FILES || !disc_find("NETBIO00.DAT", &archive) || !disc_find_member(archive, "romdata.afs", &characters) ||
        !disc_find_member(characters, name, &character))
        return false;
    if (mod_file(character.sector))
        return true;                                      // the upper mod's counts
    FILE *file = fopen(path, "rb");
    uint8_t *bytes = malloc(MOST_BYTES + 1);
    size_t size = file && bytes ? fread(bytes, 1, MOST_BYTES + 1, file) : 0;
    if (file)
        fclose(file);
    if (size == 0 || size > MOST_BYTES) {
        free(bytes);
        log_line("mods: %s cannot be used; the disc's own stands in", path);
        return true;
    }
    uint32_t sectors = (character.size + SECTOR - 1) / SECTOR;
    uint8_t *own = malloc((size_t)sectors * SECTOR);
    if (own) {
        disc_read(character.sector, sectors, own);
        size = with_shadow_of(bytes, (uint32_t)size, own, character.size);
    }
    free(own);
    files[file_count++] = (ModFile){character.sector, (uint32_t)size, bytes};
    log_line("mods: %s is %s", name, path);
    return true;
}

void mods_start(const char *list, bool wait) {
    char line[4096];
    FILE *file = fopen(list, "r");
    if (!file)
        stop_program("the list of mods %s cannot be read", list);
    while (fgets(line, sizeof line, file)) {
        line[strcspn(line, "\r\n")] = 0;
        char *name = strchr(line, '\t'), *path = name ? strchr(name + 1, '\t') : NULL;
        if (path)
            *name++ = *path++ = 0;
        if (!path || !((strcmp(line, "texture") == 0 && mod_textures_add(name, path)) || (strcmp(line, "character") == 0 && add_character(name, path))))
            log_line("mods: a line of the list is not understood: %s", line);
    }
    fclose(file);
    mod_textures_start(wait);
}
