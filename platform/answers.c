// Library calls that have no PC version yet. Each has the answer the original gives in the same place, and is logged the first
// time. A call that is in neither this list nor one of the other files stops the program.
#include "port.h"

#include "../network/match.h"

#include <stdlib.h>
#include <string.h>

typedef struct Answer {
    const char *function;
    int32_t value;
    const char *why;
} Answer;

static const Answer answers[] = {
    // The second processor (IOP), its memory and its programs: a PC has none of them
    {"sceSifInitRpc", 0, "ready"},
    {"sceSifInitIopHeap", 0, "ready"},
    {"sceSifRebootIop", 1, "restarted"},
    {"sceSifSyncIop", 1, "running again"},
    {"sceSifLoadFileReset", 0, "ready"},
    {"sceFsReset", 0, "ready"},
    {"sceSifAllocIopHeap", 0x00100000, "an address in the IOP's own memory"},
    {"sceSifFreeIopHeap", 0, "given back"},
    {"sceSifSetDma", 1, "the number of a copy to the IOP"},
    {"sceSifDmaStat", -1, "that copy is finished"},
    {"sceSifLoadStartModuleBuffer", 1, "the number of a started IOP program"},
    {"sceSifSearchModuleByName", -1, "no such program is running"},
    // The disc drive's own functions; files are read in disc_files.c and system_files.c
    {"sceCdInit", 1, "ready"},
    {"sceCdMmode", 1, "accepts CDs and DVDs"},
    // The graphics chip: lists are followed (copier.c), but no picture is sent or shown
    {"sceGsSetDefDBuff", 0, "only the start-up picture uses it"},
    {"sceGsSetDefLoadImage", 6, "the size of the record, in 16 bytes; only sending a picture uses it"},
    {"sceGsExecLoadImage", 0, "the picture is sent"},
    {"sceGsSwapDBuff", 0, "the other picture is shown"},
    {"sceGsSyncPath", 0, "the graphics chip has finished"},
    {"sceDmaSync", 0, "the copier has finished"},
    // Interrupts the port never raises: a picture read back from graphics memory
    {"AddIntcHandler", 1, "the number of a handler"},
    {"iFlushCache", 0, "a PC keeps its memory in step by itself"},
    // CRI's library: files are read in disc_files.c
    {"ADXPS2_SetupVoice", 0, "taken"},
    {"ADXPS2_SetupDvdFs", 0, "ready"},
    {"ADXPS2_LoadFileListDvd", 0, "not needed: files are found in the disc's own list"},
    {"ADXM_SetupThrd", 0, "ready; a read needs no job of its own here"},
    {"ADXM_SetCbErr", 0, "no error is reported this way"},
    {"ADXM_Lock", 0, "one thread, so nothing to keep out"},
    {"ADXM_Unlock", 0, "one thread, so nothing to keep out"},
    {"ADXM_ExecVint", 0, "nothing waits for the refresh"},
    {"ADXM_ExecMain", 0, "nothing waits for its turn"},
    {"ADXT_Init", 0, "ready"},
    {"set_htci_and_dvci_debug_level", 0, "taken"},
    {"ADXT_SetAutoRcvr", 0, "taken"},
    {"ADXT_SetReloadSct", 0, "taken"},
    {"ADXT_SetSvrFreq", 0, "taken"},
    {"mwPlyInitSfdFx", 0, "ready"},
    // The USB keyboard; the rest of it is in controllers.c
    {"sceUsbKbSetRepeat", 0, "taken"},
    {"sceUsbKbSetCodeType", 0, "taken"},
    {"sceUsbKbSetArrangement", 0, "taken"},
    {"sceUsbKbSetReadMode", 0, "taken"},
    {"sceUsbKbSetLEDMode", 0, "taken"},
    // A print for the game's makers, emptied in the game as it was sold
    {"cScriptBase_sm_printf", 0, "prints nothing"},
    // Resets of chips a PC has not
    {"sceDevVif0Reset", 0, "nothing to reset"},
    {"sceDevVif1Reset", 0, "nothing to reset"},
    {"sceDevVu0Reset", 0, "nothing to reset"},
    {"sceDevVu1Reset", 0, "nothing to reset"},
    {"sceVpu0Reset", 0, "nothing to reset"},
    {"sceGsResetPath", 0, "nothing to reset"},
    {"sceDmaReset", 0, "nothing to reset"},
    {"FlushCache", 0, "a PC keeps its memory in step by itself"},
};

static const Answer **answer_at;     // by address / 4
static bool *told;

// The log of a match has only so many lines about it: nobody can fill the disk from outside.
static bool may_be_told(void) {
    enum { MOST = 20 };
    static int told_of_match;
    return told_of_match < MOST && ++told_of_match;
}

// The game reads a function's address outside of the table that the number was meant for. In a match the number came from another player, and nothing is
// called. Alone it is left as the PS2 has it, and written down once: the game was never seen to do it (docs/ONLINE.md).
static uint32_t outside_of_table(uint32_t address, uint32_t place, uint32_t table) {
    static uint32_t last, last_in_match;
    bool in_match = match_gate() != NULL;
    uint32_t *told_of = in_match ? &last_in_match : &last;
    if (*told_of != table && (!in_match || may_be_told()))
        log_line("%sa number leads past the end of the table %s (%08X), to %08X%s", in_match ? "the match: " : "", function_name(table), table, place,
                 in_match ? "; nothing is called" : "");
    *told_of = table;
    return in_match ? 0 : address;
}

void answers_start(void) {
    game_guard_tables(outside_of_table);
    answer_at = calloc(GAME_RAM_SIZE / 4, sizeof *answer_at);
    told = calloc(COUNT(answers), sizeof *told);
    if (!answer_at || !told)
        stop_program("no memory for the list of answers");
    for (unsigned i = 0; i < COUNT(answers); i++)
        answer_at[function_address(answers[i].function) / 4] = &answers[i];
}

// In a match a number that another player sent can choose what the game calls next, from one of its tables: the step of a zombie. A place where no
// list knows a function can only come from there. Nothing is called then, and the zombie waits for the next word about it. Everywhere else the
// program stops, and so it does in a match for a function that the port should have had.
static bool may_come_from_another_player(uint32_t address) {
    if (!match_gate() || strcmp(function_name(address), "?") != 0)
        return false;
    if (may_be_told())
        log_line("the match: a number leads to %08X, where there is no function; nothing is called", address);
    return true;
}

void game_outside_call(uint32_t address, const char *kinds, const void *arguments, void *result) {
    const Answer *a = address < GAME_RAM_SIZE ? answer_at[address / 4] : NULL;
    if (!a && may_come_from_another_player(address)) {
        memset(result, 0, 8);
        return;
    }
    if (!a) {
        uint32_t first[3] = {0};
        for (unsigned i = 0; i < 3 && kinds[1 + i]; i++)
            memcpy(&first[i], (const uint8_t *)arguments + 16 * i, 4);
        stop_program("the game called %s (%08X) with %X, %X, %X: the port has no answer for it", function_name(address), address,
                     first[0], first[1], first[2]);
    }
    if (!told[a - answers]) {
        told[a - answers] = true;
        log_line("stand-in: %s answers %d (%s)", a->function, a->value, a->why);
    }
    int64_t whole = a->value;
    float decimal = (float)a->value;
    if (kinds[0] == 'f')
        memcpy(result, &decimal, sizeof decimal);
    else
        memcpy(result, &whole, sizeof whole);
}
