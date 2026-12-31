// Programs for the PS2's second processor that the game starts from files: the hard disk's drivers and the network's.
#include "port.h"

#include <string.h>

// "Started, found nothing to drive, and left": what the hard disk's drivers say on a console without one.
enum { NOTHING_TO_DRIVE = 1, MODULE_NUMBER = 1 };

int32_t GAME_CALL g_sceSifLoadStartModule(uint32_t path, int32_t size, uint32_t arguments, uint32_t result) {
    (void)size, (void)arguments;
    int32_t answer = NOTHING_TO_DRIVE;
    memcpy(game_pointer(result), &answer, sizeof answer);
    log_line("stand-in: driver %s finds no device", game_text(path));
    return MODULE_NUMBER;
}

int32_t GAME_CALL g_sceSifLoadModule(uint32_t path, int32_t size, uint32_t arguments) {
    (void)size, (void)arguments;
    log_line("stand-in: driver %s is taken as loaded", game_text(path));
    return MODULE_NUMBER;
}
