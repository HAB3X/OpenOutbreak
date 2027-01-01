#include "enemy_lists.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "port.h"

// A list begins with where its first row is. A row of ENEMY_ROW bytes has these among others; a kind of 0xFF ends the list.
enum { KIND = 2, LOOK = 3, SCRIPTED = 5, FOLLOWS = 0x1D, HIDDEN = 0x20, HABITS = 0x27, HABIT_COUNT = 10, HEALTH = 0x33, POSTURE = 0x3A, DIFFICULTIES = 0x49, END = 0xFF, LOOKS = 256 };
enum { CANNOT_BE_KILLED = 8 };                           // this HEALTH and more

static uint8_t rows[ENEMY_KINDS][ENEMY_ROW];
static bool looks[ENEMY_KINDS][LOOKS];                 // which any scenario has
static int32_t worth[ENEMY_KINDS];                       // of the row kept; 0: none yet

// The plainest row of a kind is the one to copy: one that can be killed, moves by itself and has no habits that belong to its room
static int32_t worth_of(const uint8_t *row) {
    int32_t habits = 0;
    for (int32_t i = 0; i < HABIT_COUNT; i++)
        habits += row[HABITS + i] != 0;
    return 1 + (row[HEALTH] < CANNOT_BE_KILLED) * 64 + (row[SCRIPTED] == 0) * 32 + (row[HIDDEN] == 0) * 16 + (row[FOLLOWS] == 0) * 8 + (row[POSTURE] == 0) * 4 +
           (habits == 0) * 2 + (row[DIFFICULTIES] != 0);
}

static void read_list(const uint8_t *list, uint32_t size) {
    uint32_t at;
    memcpy(&at, list, sizeof at);
    for (; at < size && size - at >= ENEMY_ROW && list[at + KIND] != END; at += ENEMY_ROW) {
        int32_t kind = list[at + KIND], new_worth = worth_of(list + at);
        if (kind < ENEMY_KINDS)
            looks[kind][list[at + LOOK]] = true;
        if (kind < ENEMY_KINDS && new_worth > worth[kind]) {
            worth[kind] = new_worth;
            memcpy(rows[kind], list + at, ENEMY_ROW);
        }
    }
}

static void read_all(void) {
    DiscFile all, scenario, file;
    if (!disc_find("NETBIO00.DAT", &all))
        return;
    for (uint32_t i = 0; i < game_scenario_count; i++) {
        char archive[16], name[16];
        snprintf(archive, sizeof archive, "r%03d.afs", (int)game_scenarios[i]);
        snprintf(name, sizeof name, "sgl_e%03d.emd", (int)game_scenarios[i]);
        if (!disc_find_member(all, archive, &scenario) || !disc_find_member(scenario, name, &file) || file.size < sizeof(uint32_t))
            continue;
        uint32_t sectors = (file.size + SECTOR - 1) / SECTOR;
        uint8_t *list = malloc((size_t)sectors * SECTOR);
        if (!list)
            stop_program("no memory for the lists of enemies");
        disc_read(file.sector, sectors, list);
        read_list(list, file.size);
        free(list);
    }
}

// Monsters that are on the disc whole, but in no scenario's list. Those of a kind that some scenario has do what that kind does. The others have no behaviour
// in the game's program: its stand-in for those has them stand there with their first movement, and nothing can hurt them.
static const struct { uint8_t kind, look; } left_out[] = {
    {2, 0}, {3, 0}, {8, 0}, {16, 1}, {24, 0}, {25, 0}, {28, 0}, {31, 0}, {40, 0},
};
enum { HUNTER = 22 };                                    // every disc has it: the rest of a row is as his

static void add_left_out(void) {
    if (!worth[HUNTER])
        return;
    for (size_t i = 0; i < sizeof left_out / sizeof *left_out; i++) {
        int32_t kind = left_out[i].kind;
        if (!worth[kind]) {
            memcpy(rows[kind], rows[HUNTER], ENEMY_ROW);
            rows[kind][KIND] = (uint8_t)kind;
            rows[kind][LOOK] = left_out[i].look;
            rows[kind][HEALTH] = CANNOT_BE_KILLED;
            worth[kind] = 1;
        }
        looks[kind][left_out[i].look] = true;
    }
}

static void read_once(void) {
    static bool is_read;
    if (!is_read) {
        read_all();
        add_left_out();
    }
    is_read = true;
}

int32_t enemy_other_look(int32_t kind, int32_t turn) {
    const uint8_t *row = enemy_list_row(kind);
    for (int32_t i = 0; row && i < LOOKS; i++)
        if (looks[kind][i] && i != row[LOOK] && --turn == 0)
            return i;
    return -1;
}

const uint8_t *enemy_list_row(int32_t kind) {
    read_once();
    return kind >= 0 && kind < ENEMY_KINDS && worth[kind] ? rows[kind] : NULL;
}

int32_t GAME_CALL g_enemy_row_from_disc(int32_t kind, uint32_t to) {
    const uint8_t *row = enemy_list_row(kind);
    if (row && to)
        memcpy(game_pointer(to), row, ENEMY_ROW);
    return row != NULL;
}

// Files are read into the game's work memory. In play the pages and pictures that are up have their things there too, which the game never meets, as it reads files
// only while a room is loaded. So what is there is kept aside meanwhile.
static uint8_t *kept;
static uint32_t kept_from, kept_size;

void GAME_CALL g_work_memory_keep(uint32_t from, uint32_t size) {
    kept = malloc(size);
    if (!kept)
        stop_program("no memory for what the game has in its work memory");
    kept_from = from;
    kept_size = size;
    memcpy(kept, game_pointer(from), size);
}

void GAME_CALL g_work_memory_back(void) {
    memcpy(game_pointer(kept_from), kept, kept_size);
    free(kept);
}
