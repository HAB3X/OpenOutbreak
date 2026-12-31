// The player's mods, from a list that the launcher writes. A line each, the uppermost mod's first, with a tab between its parts:
//     texture  NAME  PATH      a picture for the texture of this name (drawing/texture_name.h)
//     character  FILE  PATH    a model for one of the disc's characters: P05_00.NBD. The launcher has checked every number in it (launcher/src/model_check.h).
#pragma once

#include <stdbool.h>
#include <stdint.h>

// Before the game starts. `wait`: mod_textures_start. Stops the program when the list cannot be read; a line that is none of these is told in the log.
void mods_start(const char *list, bool wait);

typedef struct ModFile {
    uint32_t sector;                       // where the disc has the file whose place it takes
    uint32_t size;
    uint8_t *bytes;
} ModFile;
// The one for the disc's file that starts here, or null.
const ModFile *mod_file(uint32_t sector);
