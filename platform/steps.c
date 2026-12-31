// Follows the start-up order: the functions in port/steps.txt tell this file when they start.
#include "port.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MOST_STEPS = 64, MOST_SAVES = 16 };
static struct { bool reached; uint32_t step, refresh; } reached[MOST_STEPS];
static struct { const char *when, *file; bool done; } saves[MOST_SAVES];
static unsigned save_count;
static uint32_t steps;

uint32_t game_step(void) { return steps; }

void steps_save_memory(const char *when, const char *file) {
    if (save_count == MOST_SAVES)
        stop_program("over %d memory files asked for", MOST_SAVES);
    saves[save_count].when = when;
    saves[save_count++].file = file;
}

void save_memory(const char *path) {
    FILE *file = fopen(path, "wb");
    if (!file || fwrite(game_memory, 1, GAME_RAM_SIZE, file) != GAME_RAM_SIZE || fclose(file) != 0)
        stop_program("the game's memory could not be written to %s", path);
    log_line("the game's memory is in %s", path);
}

// "2F85D8=701,306590=0": whether the 4 bytes at each address have the value given.
static bool holds(const char *condition) {
    for (;;) {
        char *end;
        uint32_t address = (uint32_t)strtoul(condition, &end, 16), found;
        if (*end != '=' || !game_memory_has(address, 4))
            return false;
        memcpy(&found, game_pointer(address), 4);
        if (found != (uint32_t)strtoul(end + 1, &end, 16))
            return false;
        if (*end != ',')
            return true;
        condition = end + 1;
    }
}

void steps_at_refresh(void) {
    for (unsigned i = 0; i < save_count; i++)
        if (!saves[i].done && strchr(saves[i].when, '=') && holds(saves[i].when)) {
            saves[i].done = true;
            save_memory(saves[i].file);
        }
}

void game_function_started(const char *name) {
    // The game's endless loop calls this one once for each game step.
    if (strcmp(name, "run_system_frame_step") == 0)
        steps++;
    for (uint32_t i = 0; i < step_count; i++) {
        if (reached[i].reached || strcmp(step_functions[i], name) != 0)
            continue;
        reached[i].reached = true;
        reached[i].step = steps;
        reached[i].refresh = tv_refreshes();
        log_line("reached %s", name);
        for (unsigned k = 0; k < save_count; k++)
            if (strcmp(saves[k].when, name) == 0)
                save_memory(saves[k].file);
    }
}

bool steps_print(void) {
    bool all = true;
    for (uint32_t i = 0; i < step_count; i++) {
        if (reached[i].reached)
            printf("  %-32s game step %5u, screen refresh %5u\n", step_functions[i], reached[i].step, reached[i].refresh);
        else
            printf("  %-32s NOT REACHED\n", step_functions[i]);
        all &= reached[i].reached;
    }
    return all;
}
