// Memory cards. The one slot the game looks at holds a card kept as a folder of the PC (card_folder.h). Without a folder it is a card
// that was never formatted and cannot be: the original starts without a word then, while with no card at all it stops and asks.
//
// The library works in two halves: one call starts a job, sceMc2CheckAsync later tells how it ended. Here a job is done at once.
#include "port.h"

#include <stdio.h>
#include <string.h>

#include "card_folder.h"
#include "player.h"

enum { NOTHING_ASKED = -1, FINISHED = 1 };
typedef enum { NO_JOB = 0, GET_INFO = 2, FORMAT, UNFORMAT, READ, WRITE, MAKE_FILE, REMOVE, LIST = 10, MAKE_FOLDER, CHANGE_MARKS = 13,
               LOOK } Job;                          // the library's numbers
enum { PS2_CARD = 2, CARD_KILOBYTES = 8000 };
enum { FOLDER_MARKS = 0x8427, FILE_MARKS = 0x8497 };  // may be read, written and copied; what kind it is; made for the PS2
static const uint32_t NOT_FORMATTED = 0x8101002F, NOT_FOUND = 0x81010002, EXISTS = 0x81010011, BROKEN = 0x81010005;

typedef struct GameEntry {
    uint8_t made[8], changed[8];           // 0, seconds, minutes, hours, day, month, year
    uint32_t size;
    uint16_t marks, unknown;
    char name[32];
} GameEntry;

static int32_t running = NO_JOB;
static uint32_t outcome;

static int32_t done(Job job, uint32_t result) {
    running = job;
    outcome = result;
    return 0;
}

static int32_t done_with(Job job, CardResult result) {
    static const uint32_t numbers[] = {[CARD_DONE] = 0, [CARD_NOT_FOUND] = NOT_FOUND, [CARD_EXISTS] = EXISTS, [CARD_FAILED] = BROKEN};
    return done(job, numbers[result]);
}

static void to_game(const CardEntry *entry, uint32_t address) {
    GameEntry out = {.size = (uint32_t)entry->size, .marks = entry->is_folder ? FOLDER_MARKS : FILE_MARKS};
    const struct tm *t = localtime(&entry->changed);
    if (t) {
        int year = t->tm_year + 1900;
        const uint8_t time[8] = {0, (uint8_t)t->tm_sec, (uint8_t)t->tm_min, (uint8_t)t->tm_hour, (uint8_t)t->tm_mday,
                                 (uint8_t)(t->tm_mon + 1), (uint8_t)year, (uint8_t)(year >> 8)};
        memcpy(out.made, time, sizeof time);
        memcpy(out.changed, time, sizeof time);
    }
    memcpy(out.name, entry->name, sizeof out.name);
    memcpy(game_pointer(address), &out, sizeof out);
}

static void *game_bytes(uint32_t address, int32_t size) {
    if (size < 0 || !game_memory_has(address, (uint64_t)size))
        stop_program("a memory card job of %d bytes at %08X, outside the game's memory", size, address);
    return game_pointer(address);
}

int32_t GAME_CALL g_sceMc2Init(int32_t mode) {
    (void)mode;
    return 1;
}

int32_t GAME_CALL g_sceMc2CreateSocket(uint32_t settings, uint32_t buffer) {
    (void)settings, (void)buffer;
    return 0;
}

int32_t GAME_CALL g_sceMc2CheckAsync(uint32_t job, uint32_t result) {
    if (running == NO_JOB)
        return NOTHING_ASKED;
    memcpy(game_pointer(job), &running, 4);
    memcpy(game_pointer(result), &outcome, 4);
    running = NO_JOB;
    return FINISHED;
}

int32_t GAME_CALL g_sceMc2GetInfoAsync(int32_t socket, uint32_t info) {
    (void)socket;
    if (!player_settings.original && !card_is_formatted())
        card_format();                     // a folder of the PC needs none, so the game never has to ask for it
    int32_t card[3] = {PS2_CARD, card_is_formatted(), 0};
    if (card[1]) {
        int32_t left = CARD_KILOBYTES - card_used_kilobytes();
        card[2] = left > 0 ? left : 0;
    }
    memcpy(game_pointer(info), card, sizeof card);
    return done(GET_INFO, card[1] ? 0 : NOT_FORMATTED);
}

int32_t GAME_CALL g_sceMc2FormatAsync(int32_t socket) {
    (void)socket;
    return done_with(FORMAT, card_format());
}

// Would lose every save. Nothing in the game's menus asks for it.
int32_t GAME_CALL g_sceMc2UnformatAsync(int32_t socket) {
    (void)socket;
    return done(UNFORMAT, BROKEN);
}

int32_t GAME_CALL g_sceMc2SearchFileAsync(int32_t socket, uint32_t name, uint32_t entry) {
    (void)socket;
    CardEntry found;
    CardResult result = card_look(game_text(name), &found);
    if (result == CARD_DONE)
        to_game(&found, entry);
    return done_with(LOOK, result);
}

// `name` ends in "/*" for all that is in a folder.
int32_t GAME_CALL g_sceMc2GetDirAsync(int32_t socket, uint32_t name, int32_t from, int32_t most, uint32_t entries, uint32_t count) {
    (void)socket;
    static CardEntry found[256];
    char folder[128];
    snprintf(folder, sizeof folder, "%s", game_text(name));
    folder[strcspn(folder, "*")] = '\0';
    size_t length = strlen(folder);
    if (length && folder[length - 1] == '/')
        folder[length - 1] = '\0';
    int32_t all = card_list(folder, found, COUNT(found)), given = 0;
    for (int32_t i = from; i < all && given < most; i++, given++)
        to_game(&found[i], entries + (uint32_t)given * sizeof(GameEntry));
    memcpy(game_pointer(count), &given, 4);
    return done(LIST, (uint32_t)given);
}

int32_t GAME_CALL g_sceMc2ReadFileAsync(int32_t socket, uint32_t name, uint32_t to, int32_t from, int32_t size) {
    (void)socket;
    int32_t got = card_read(game_text(name), game_bytes(to, size), from, size);
    log_line("memory card: %d bytes of %s read", got, game_text(name));
    return done(READ, got < 0 ? BROKEN : (uint32_t)got);
}

int32_t GAME_CALL g_sceMc2WriteFileAsync(int32_t socket, uint32_t name, uint32_t bytes, int32_t from, int32_t size) {
    (void)socket;
    if (from != 0)
        stop_program("the game writes %s from byte %d on: only whole files are known to be written", game_text(name), from);
    CardResult result = card_write(game_text(name), game_bytes(bytes, size), size);
    log_line("memory card: %d bytes of %s %s", size, game_text(name), result == CARD_DONE ? "written" : "COULD NOT BE WRITTEN");
    return result == CARD_DONE ? done(WRITE, (uint32_t)size) : done_with(WRITE, result);
}

int32_t GAME_CALL g_sceMc2CreateFileAsync(int32_t socket, uint32_t name) {
    (void)socket;
    return done_with(MAKE_FILE, card_make_file(game_text(name)));
}

int32_t GAME_CALL g_sceMc2MkdirAsync(int32_t socket, uint32_t name) {
    (void)socket;
    return done_with(MAKE_FOLDER, card_make_folder(game_text(name)));
}

int32_t GAME_CALL g_sceMc2DeleteAsync(int32_t socket, uint32_t name) {
    (void)socket;
    return done_with(REMOVE, card_remove(game_text(name)));
}

// Whether a save may be copied and the like: a PC's file has no such marks.
int32_t GAME_CALL g_sceMc2ChmodAsync(int32_t socket, uint32_t name, int32_t marks) {
    (void)socket, (void)name, (void)marks;
    return done(CHANGE_MARKS, 0);
}

// DATA CONVERT of File 2, before it writes into File 1's save (port/menus/data_convert_f2.c).
int32_t GAME_CALL g_other_saves_are_copied(void) {
    bool copied = card_back_up_other();
    log_line("the other game's saves %s", copied ? "are copied into its backups" : "COULD NOT BE COPIED, so nothing is written");
    return copied;
}
