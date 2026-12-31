// Sony's own file calls (sceOpen and the rest), for the few files the game reads without CRI's library. Read only.
#include "port.h"

#include <string.h>

enum { OPEN_FILES = 16, NO_SUCH_FILE = -2, BAD_FILE = -9 };
static struct { bool used; DiscFile file; uint32_t at; } files[OPEN_FILES];

int32_t GAME_CALL g_sceOpen(uint32_t path, int32_t flags, uint32_t extra) {
    (void)flags, (void)extra;
    const char *name = game_text(path);
    static const char disc[] = "cdrom0:";
    DiscFile file;
    if (strncmp(name, disc, sizeof disc - 1) != 0)
        stop_program("the game opens %s: only the disc (cdrom0:) is there", name);
    if (!disc_find(name + sizeof disc - 1, &file)) {
        log_line("the disc has no %s", name);
        return NO_SUCH_FILE;
    }
    for (int32_t i = 0; i < OPEN_FILES; i++)
        if (!files[i].used) {
            files[i].used = true;
            files[i].file = file;
            files[i].at = 0;
            return i;
        }
    stop_program("the game has over %d files open", OPEN_FILES);
}

static bool is_open(int32_t i) { return i >= 0 && i < OPEN_FILES && files[i].used; }

int32_t GAME_CALL g_sceClose(int32_t i) {
    if (!is_open(i))
        return BAD_FILE;
    files[i].used = false;
    return 0;
}

int32_t GAME_CALL g_sceLseek(int32_t i, int32_t offset, int32_t from) {
    if (!is_open(i))
        return BAD_FILE;
    int64_t start = from == 0 ? 0 : from == 1 ? files[i].at : files[i].file.size;
    if (start + offset < 0 || start + offset > files[i].file.size)
        stop_program("a seek to %lld in a file of %u bytes", (long long)start + offset, files[i].file.size);
    files[i].at = (uint32_t)(start + offset);
    return (int32_t)files[i].at;
}

int32_t GAME_CALL g_sceRead(int32_t i, uint32_t to, int32_t size) {
    if (!is_open(i))
        return BAD_FILE;
    uint32_t left = files[i].file.size - files[i].at;
    uint32_t wanted = size < 0 ? 0 : (uint32_t)size < left ? (uint32_t)size : left;
    if (!game_memory_has(to, wanted))
        stop_program("a file of %u bytes is read to %08X, past the game's memory", wanted, to);
    uint8_t *out = game_pointer(to);
    for (uint32_t done = 0; done < wanted;) {
        uint8_t sector[SECTOR];
        uint32_t inside = files[i].at % SECTOR, part = SECTOR - inside;
        if (part > wanted - done)
            part = wanted - done;
        disc_read(files[i].file.sector + files[i].at / SECTOR, 1, sector);
        memcpy(out + done, sector + inside, part);
        files[i].at += part;
        done += part;
    }
    return (int32_t)wanted;
}
