// The game's own program files. Their data is used where the PS2 loads it; their PS2 code is loaded with it and never run.
#include "port.h"

#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum { MOST_PROGRAMS = 16 };
static bool loaded[MOST_PROGRAMS];       // for each of program_places

// What a program file starts with, and keeps in memory.
typedef struct ProgramHeader {
    uint32_t magic, number, start, code_size, data_size, cleared_size, end, constructors_end;
    char name[32];       // submain.bin
} ProgramHeader;

// The boot program's first part is laid out as on the disc; the memory after it starts at 0.
void load_main_program(void) {
    DiscFile file;
    if (!disc_find(game_boot_file, &file))
        stop_program("the disc has no %s and no %s: this port knows the Japanese File 1 and File 2 only", game_boot_file, other_boot_file);
    uint8_t *bytes = malloc(file.size + SECTOR);
    if (!bytes)
        stop_program("no memory for %s", game_boot_file);
    disc_read(file.sector, (file.size + SECTOR - 1) / SECTOR, bytes);
    uint32_t part[8];    // the first part's description: kind, offset, address, -, size in the file, size in memory
    memcpy(part, bytes + 0x34, sizeof part);
    if (memcmp(bytes, "\177ELF", 4) != 0 || part[0] != 1 || part[1] > file.size || part[4] > file.size - part[1] ||
        part[2] > GAME_RAM_SIZE || part[4] > GAME_RAM_SIZE - part[2])
        stop_program("%s is not the program file expected", game_boot_file);
    memcpy(game_pointer(part[2]), bytes + part[1], part[4]);
    free(bytes);
    game_place_program("main", 0, 0);
    for (uint32_t i = 0; i < native_function_count; i++)
        game_set_code(native_functions[i].address, native_functions[i].code);
}

bool program_is_loaded(const char *program) {
    if (strcmp(program, "main") == 0)
        return true;
    for (uint32_t i = 0; i < program_place_count; i++)
        if (loaded[i] && strcmp(program_places[i].name, program) == 0)
            return true;
    return false;
}

// The game has copied a program file into place, cleared the memory after it, and now asks for its C++ constructors to run.
// From here on its functions can be called, so ours take their places.
void GAME_CALL g___initialize_cpp_rts(uint32_t start, uint32_t end, int32_t unused0, int32_t unused1) {
    (void)unused0, (void)unused1;
    for (uint32_t i = 0; i < program_place_count; i++) {
        const ProgramPlace *place = &program_places[i];
        ProgramHeader header;
        memcpy(&header, game_pointer(place->start), sizeof header);
        if (header.start != place->start || header.end != start)
            continue;
        if (start != end)
            stop_program("%.32s has C++ constructors, which the port does not run", header.name);
        size_t length = strlen(place->name);
        if (strncasecmp(header.name, place->name, length) != 0 || header.name[length] != '.')
            continue;                    // another program that is loaded to the same place
        for (uint32_t k = 0; k < program_place_count; k++)
            if (program_places[k].start == place->start)
                loaded[k] = k == i;
        game_place_program(place->name, header.start, header.end);
        log_line("program %s loaded at %08X", place->name, header.start);
        return;
    }
    stop_program("constructors asked for at %08X, where no program file is that the port knows", start);
}
