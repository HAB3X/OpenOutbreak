#include "port.h"

#include <string.h>

const char *function_name(uint32_t address) {
    const char *found = "?";
    for (uint32_t i = 0; i < game_name_count; i++) {
        if (game_names[i].address != address)
            continue;
        // Several programs share memory: the one in place now is meant.
        if (program_is_loaded(game_names[i].program))
            return game_names[i].name;
        found = game_names[i].name;
    }
    return found;
}

uint32_t function_address(const char *name) {
    for (uint32_t i = 0; i < game_name_count; i++)
        if (strcmp(game_names[i].name, name) == 0)
            return game_names[i].address;
    stop_program("no list of the game's functions has %s", name);
}
