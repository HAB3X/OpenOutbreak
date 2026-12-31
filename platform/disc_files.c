// How the game reads its disc: through CRI's file library (ADXF), in whole sectors, from single files and from AFS archives. An
// AFS archive is one big file with a table of its members at the start; the game's hold more archives inside. Here a read is
// done at once, and the game finds it finished the first time it asks.
#include "mods.h"
#include "port.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum {
    READ_FINISHED = 3, NOT_STARTED = 1,        // CRI's numbers for the state of a file
    ARCHIVES = 256, OPEN_FILES = 64,
    // Handles are places in shut memory: the game only hands them back, and would stop if it looked inside one.
    FIRST_HANDLE = 0x0F000000, HANDLE_STEP = 0x100,
};

static struct { uint32_t count; DiscFile *members; } archives[ARCHIVES];
static struct { bool used; int32_t state; DiscFile file; } files[OPEN_FILES];

static uint32_t open_file(DiscFile file) {
    const ModFile *mod = mod_file(file.sector);
    if (mod)
        file.size = mod->size;
    for (uint32_t i = 0; i < OPEN_FILES; i++)
        if (!files[i].used) {
            files[i].used = true;
            files[i].state = NOT_STARTED;
            files[i].file = file;
            return FIRST_HANDLE + i * HANDLE_STEP;
        }
    stop_program("the game has over %d disc files open", OPEN_FILES);
}

static uint32_t number_of(uint32_t handle) {
    uint32_t i = (handle - FIRST_HANDLE) / HANDLE_STEP;
    if (handle % HANDLE_STEP != 0 || i >= OPEN_FILES || !files[i].used)
        stop_program("%08X is not an open disc file", handle);
    return i;
}

static uint32_t sectors(DiscFile file) { return (file.size + SECTOR - 1) / SECTOR; }

static void load_archive(int32_t number, DiscFile file, const char *what) {
    uint32_t first[SECTOR / 4];
    disc_read(file.sector, 1, first);
    if (memcmp(first, "AFS", 4) != 0)
        stop_program("%s is not an AFS archive", what);
    uint32_t count = first[1], table_sectors = (8 + count * 8 + SECTOR - 1) / SECTOR;
    if (count > 0x10000 || number < 0 || number >= ARCHIVES)
        stop_program("archive %d (%s) has %u members", number, what, count);
    uint32_t *table = malloc((size_t)table_sectors * SECTOR);
    DiscFile *members = calloc(count + 1, sizeof *members);
    if (!table || !members)
        stop_program("no memory for the table of %s", what);
    disc_read(file.sector, table_sectors, table);
    for (uint32_t i = 0; i < count; i++)
        members[i] = (DiscFile){file.sector + table[2 + 2 * i] / SECTOR, table[3 + 2 * i]};
    free(table);
    free(archives[number].members);
    archives[number].count = count;
    archives[number].members = members;
    log_line("archive %d: %s, %u members", number, what, count);
}

DiscFile disc_archive_member(int32_t archive, int32_t number) {
    if (archive < 0 || archive >= ARCHIVES || !archives[archive].members)
        stop_program("the game reads from archive %d, which is not loaded", archive);
    if (number < 0 || (uint32_t)number >= archives[archive].count)
        stop_program("archive %d has no member %d", archive, number);
    return archives[archive].members[number];
}

// `folder` and `table` are for CRI's own use: where to look for the file, and room for its table of members.
int32_t GAME_CALL g_ADXF_LoadPartitionFmgLongNw(int32_t number, uint32_t path, uint32_t folder, uint32_t table) {
    (void)folder, (void)table;
    DiscFile file;
    if (!disc_find(game_text(path), &file))
        stop_program("the disc has no %s", game_text(path));
    load_archive(number, file, game_text(path));
    return 0;
}

// The same with a smaller table: File 2 opens a scenario's movies so.
int32_t GAME_CALL g_ADXF_LoadPartitionNw(int32_t number, uint32_t path, uint32_t folder, uint32_t table) {
    return g_ADXF_LoadPartitionFmgLongNw(number, path, folder, table);
}

int32_t GAME_CALL g_ADXF_LoadPartitionFromAfsFmgLongNw(int32_t number, int32_t from, int32_t member_number, uint32_t table) {
    (void)table;
    char what[64];
    snprintf(what, sizeof what, "member %d of archive %d", member_number, from);
    load_archive(number, disc_archive_member(from, member_number), what);
    return 0;
}

int32_t GAME_CALL g_ADXF_GetPtStat(int32_t number) {
    return number >= 0 && number < ARCHIVES && archives[number].members ? READ_FINISHED : NOT_STARTED;
}

uint32_t GAME_CALL g_ADXF_Open(uint32_t path, uint32_t attributes) {
    (void)attributes;
    DiscFile file;
    if (disc_find(game_text(path), &file))
        return open_file(file);
    // The game asks again and again for a file it must have, so a second refusal in a row is the end.
    static char refused[256];
    if (strncmp(refused, game_text(path), sizeof refused - 1) == 0)
        stop_program("the disc has no %s", game_text(path));
    snprintf(refused, sizeof refused, "%s", game_text(path));
    log_line("the disc has no %s", game_text(path));
    return 0;
}

uint32_t GAME_CALL g_ADXF_OpenAfs(int32_t archive, int32_t number) { return open_file(disc_archive_member(archive, number)); }

void GAME_CALL g_ADXF_Close(uint32_t handle) { files[number_of(handle)].used = false; }

int32_t GAME_CALL g_ADXF_GetFsizeSct(uint32_t handle) { return (int32_t)sectors(files[number_of(handle)].file); }

int32_t GAME_CALL g_ADXF_ReadNw(uint32_t handle, int32_t count, uint32_t to) {
    uint32_t i = number_of(handle);
    uint32_t most = sectors(files[i].file);
    if (count < 0 || (uint32_t)count > most)
        count = (int32_t)most;
    if (!game_memory_has(to, (uint64_t)count * SECTOR))
        stop_program("a file of %d sectors is read to %08X, past the game's memory", count, to);
    const ModFile *mod = mod_file(files[i].file.sector);
    if (mod) {
        uint32_t size = (uint32_t)count * SECTOR < mod->size ? (uint32_t)count * SECTOR : mod->size;
        memset(game_pointer(to), 0, (size_t)count * SECTOR);
        memcpy(game_pointer(to), mod->bytes, size);
    } else {
        disc_read(files[i].file.sector, (uint32_t)count, game_pointer(to));
    }
    files[i].state = READ_FINISHED;
    return count;
}

// A read is finished as soon as it is asked for, so there is never one to stop.
int32_t GAME_CALL g_ADXF_Stop(uint32_t handle) {
    files[number_of(handle)].state = NOT_STARTED;
    return 0;
}

int32_t GAME_CALL g_ADXF_GetStat(uint32_t handle) { return files[number_of(handle)].state; }
