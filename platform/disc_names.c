#include "disc_names.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "port.h"

// A map file begins with 8 numbers; the second is how many rooms it has, the third where their list is. A row has the Japanese name and then the
// English one, both with every bit turned round. A 0 or a 0xFF ends them.
enum { NUMBERS = 8, ROOM_ROW = 0x58, ROOM_NUMBER = 1, JAPANESE = 0x08, ENGLISH = 0x28 };

static struct { uint8_t scenario, room; char english[ROOM_ROW - ENGLISH + 1]; } kept[1024];
static int32_t kept_count;

const char *disc_room_name(int32_t scenario, int32_t room) {
    for (int32_t i = 0; i < kept_count; i++)
        if (kept[i].scenario == scenario && kept[i].room == room)
            return kept[i].english;
    return NULL;
}

static size_t read_name(char *to, const uint8_t *from, size_t room) {
    size_t length = 0;
    for (; length < room && from[length] && from[length] != 0xFF; length++)
        to[length] = (char)~from[length];
    to[length] = '\0';
    return length;
}

static void read_map(int scenario, const uint8_t *map, uint32_t size, void (*take)(const char *japanese, size_t length, const char *english)) {
    uint32_t numbers[NUMBERS];
    memcpy(numbers, map, sizeof numbers);
    for (uint32_t i = 0; i < numbers[1] && numbers[2] <= size && (i + 1) * ROOM_ROW <= size - numbers[2]; i++) {
        const uint8_t *row = map + numbers[2] + i * ROOM_ROW;
        char japanese[ENGLISH - JAPANESE + 1], english[ROOM_ROW - ENGLISH + 1];
        size_t length = read_name(japanese, row + JAPANESE, sizeof japanese - 1);
        if (!length || !read_name(english, row + ENGLISH, sizeof english - 1))
            continue;
        take(japanese, length, english);
        if (kept_count < (int32_t)COUNT(kept)) {
            kept[kept_count].scenario = (uint8_t)scenario;
            kept[kept_count].room = row[ROOM_NUMBER];
            memcpy(kept[kept_count++].english, english, sizeof english);
        }
    }
}

// File 2 keeps a scenario's map in a pack with other files. A pack begins with the letters MOMO and how many parts it has, then the place and the size of
// each part.
enum { PACK_MAP = 3, PACK_START = 2 };

static const uint8_t *find_map(const uint8_t *file, uint32_t *size) {
    if (memcmp(file, "MOMO", 4))
        return file;
    uint32_t part[2];
    memcpy(part, file + (PACK_START + 2 * PACK_MAP) * sizeof *part, sizeof part);
    if (part[0] > *size || part[1] > *size - part[0])
        return NULL;
    *size = part[1];
    return file + part[0];
}

void disc_names_read(void (*take)(const char *japanese, size_t length, const char *english)) {
    DiscFile all, scenario, file;
    if (!disc_find("NETBIO00.DAT", &all))
        return;
    for (uint32_t i = 0; i < game_scenario_count; i++) {
        char archive[16], map_name[16], pack_name[16];
        int number = game_scenarios[i];
        snprintf(archive, sizeof archive, "r%03d.afs", number);
        snprintf(map_name, sizeof map_name, "map%03d.dat", number);
        snprintf(pack_name, sizeof pack_name, "pit_s%03d.dat", number);
        if (!disc_find_member(all, archive, &scenario) ||
            (!disc_find_member(scenario, map_name, &file) && !disc_find_member(scenario, pack_name, &file)) || file.size < NUMBERS * 4) {
            log_line("no names of rooms for scenario %d on this disc", number);
            continue;
        }
        uint32_t sectors = (file.size + SECTOR - 1) / SECTOR, size = file.size;
        uint8_t *data = malloc((size_t)sectors * SECTOR);
        if (!data)
            stop_program("no memory for the names of the rooms");
        disc_read(file.sector, sectors, data);
        const uint8_t *map = find_map(data, &size);
        if (map && size >= NUMBERS * 4)
            read_map(number, map, size, take);
        free(data);
    }
}
