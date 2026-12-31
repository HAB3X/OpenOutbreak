// The movie player's own rules (platform/movies.c), with a disc made here: one archive with one movie of three grey pictures, one after
// the other lighter. No game data is needed.
#include "../platform/movie_picture.h"
#include "../platform/port.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint32_t GAME_CALL g_mwPlyCreateSofdec(uint32_t settings);
void GAME_CALL g_mwPlyEntryAfs(uint32_t player, int32_t archive, int32_t file);
void GAME_CALL g_mwPlySetLpFlg(uint32_t player, int32_t on);
void GAME_CALL g_mwPlyStartSeamless(uint32_t player);
void GAME_CALL g_mwPlyReleaseSeamless(uint32_t player);
void GAME_CALL g_mwPlyStartAfs(uint32_t player, int32_t archive, int32_t file);
void GAME_CALL g_mwPlyStartAfsLp(uint32_t player, int32_t archive, int32_t file);
void GAME_CALL g_mwPlyGetCurFrm(uint32_t player, uint32_t to);
int32_t GAME_CALL g_ADXF_LoadPartitionFmgLongNw(int32_t number, uint32_t path, uint32_t folder, uint32_t table);
void GAME_CALL g_mwPlySwitchToIdle(void);

enum { SETTINGS = 0x20000, WORK = 0x21000, RECORD = 0x22000, PATH = 0x23000, ARCHIVE = 3 };
enum { STOP = 0x1C, GET_STATE = 0x20, PAUSE = 0x28 };                                // places in the player's table
enum { STOPPED = 0, GETTING_READY = 1, PLAYING = 2, FINISHED = 3, FAILED = 4 };
enum { FOLDER_SECTOR = 17, ARCHIVE_SECTOR = 18, MOVIE_SECTOR = 19, SECTORS = 21 };

// ---- The disc --------------------------------------------------------------------------------------------------------------------

typedef struct Writer {
    uint8_t *to;
    size_t bits;
} Writer;

static void put(Writer *w, unsigned count, uint32_t value) {
    while (count--) {
        w->to[w->bits / 8] |= (uint8_t)((value >> count & 1) << (7 - w->bits % 8));
        w->bits++;
    }
}

static void put_mark(Writer *w, uint32_t kind) {
    w->bits = (w->bits + 7) / 8 * 8;
    put(w, 32, 0x100 | kind);
}

// A picture of 16 by 16 dots that stands alone, all of one grey: `steps` above 128.
static void put_picture(Writer *w, uint32_t steps) {
    put_mark(w, 0x00);
    put(w, 10 + 3 + 16 + 3, 1 << 19);                   // kind: stands alone
    put_mark(w, 0xB5);
    put(w, 4, 8);
    put(w, 16, 0xFFFF);
    put(w, 13, 0x6B3);
    put(w, 7, 0);
    put_mark(w, 0x01);
    put(w, 5 + 1, 1 << 1);                              // the finest scale, no notes
    put(w, 1 + 1, 3);                                   // the next macroblock; it stands alone
    for (int block = 0; block < 6; block++) {
        if (block == 0)
            put(w, 3 + 3, 5 << 3 | steps);              // the average changes by a number of 3 bits
        else
            put(w, block < 4 ? 3 : 2, block < 4 ? 4 : 0);     // no change
        put(w, 4, 6);                                   // the block's end
    }
}

static size_t make_movie(uint8_t *to) {
    uint8_t video[1024] = {0};
    Writer v = {video, 0};
    put_mark(&v, 0xB3);
    put(&v, 12, 16);
    put(&v, 12, 16);
    put(&v, 8, 0x24);                                   // 4 by 3; 29.97 pictures a second
    put(&v, 18 + 1 + 10 + 1, 1 << 11);
    put(&v, 1, 1);
    for (int i = 0; i < 64; i++)
        put(&v, 8, 16);
    put(&v, 1, 0);
    put_mark(&v, 0xB5);
    put(&v, 4, 1);
    put(&v, 8, 0x48);
    put(&v, 1 + 2 + 4, 5 << 4);                         // whole pictures, colour at half size
    put(&v, 12 + 1 + 16, 1 << 16);
    for (uint32_t i = 0; i < 3; i++)
        put_picture(&v, 4 + i);
    size_t size = (v.bits + 7) / 8 + 1;                 // and the byte that says the video has no times
    const uint8_t head[] = {0, 0, 1, 0xBA, 0x21, 0, 1, 0, 1, 0x80, 0, 1, 0, 0, 1, 0xE0, (uint8_t)(size >> 8), (uint8_t)size, 0x0F};
    memcpy(to, head, sizeof head);
    memcpy(to + sizeof head, video, size - 1);
    memcpy(to + sizeof head + size - 1, (uint8_t[]){0, 0, 1, 0xB9}, 4);
    return sizeof head + size + 3;
}

static void put32(uint8_t *to, uint32_t value) { memcpy(to, &value, 4); }

static void put_entry(uint8_t *to, uint32_t sector, uint32_t size, const char *name) {
    put32(to + 2, sector);
    put32(to + 10, size);
    to[32] = (uint8_t)strlen(name);
    to[0] = (uint8_t)(34 + strlen(name));
    memcpy(to + 33, name, strlen(name));
}

static void make_disc(void) {
    static uint8_t disc[SECTORS * SECTOR];
    char path[] = "/tmp/movie-player-XXXXXX";
    memcpy(disc + 16 * SECTOR + 1, "CD001", 5);
    put_entry(disc + 16 * SECTOR + 156, FOLDER_SECTOR, SECTOR, "");
    put_entry(disc + FOLDER_SECTOR * SECTOR, ARCHIVE_SECTOR, 3 * SECTOR, "MOVIES.AFS");
    uint8_t *archive = disc + ARCHIVE_SECTOR * SECTOR;
    memcpy(archive, "AFS", 4);
    put32(archive + 4, 2);
    put32(archive + 8, SECTOR);
    put32(archive + 12, (uint32_t)make_movie(disc + MOVIE_SECTOR * SECTOR));
    put32(archive + 16, 2 * SECTOR);                    // the second member is no movie
    put32(archive + 20, SECTOR);
    int number = mkstemp(path);
    FILE *file = number < 0 ? NULL : fdopen(number, "wb");
    if (!file || fwrite(disc, 1, sizeof disc, file) != sizeof disc || fclose(file) != 0)
        stop_program("the test's disc could not be written to %s", path);
    disc_open(path);
    remove(path);                                       // it stays readable while it is open
    strcpy(game_pointer(PATH), "MOVIES.AFS");
    g_ADXF_LoadPartitionFmgLongNw(ARCHIVE, PATH, 0, 0);
}

// ---- The player ------------------------------------------------------------------------------------------------------------------

static uint32_t word(uint32_t address) {
    uint32_t value;
    memcpy(&value, game_pointer(address), 4);
    return value;
}

static int32_t call(uint32_t player, uint32_t place, int32_t value) {
    int32_t(GAME_CALL * code)(uint32_t, int32_t) = game_code_at(word(word(player) + place));
    return code(player, value);
}

// One step of the game: two screen refreshes, then its questions. Notes a digit for each picture by its grey, '-' when the last one
// stays, and a letter for each state without pictures.
static void play(uint32_t player, int steps, char *notes) {
    for (; steps; steps--, notes++) {
        MoviePicture picture;
        uint64_t number;
        g_mwPlySwitchToIdle();
        g_mwPlySwitchToIdle();
        int32_t state = call(player, GET_STATE, 0);
        *notes = "srpef"[state];
        if (state != PLAYING)
            continue;
        g_mwPlyGetCurFrm(player, RECORD);
        *notes = '-';
        if (word(RECORD) && movie_picture_get(&picture, &number))
            *notes = (char)('0' + picture.planes[0][0] - 128 - 4);
    }
    *notes = '\0';
}

void test_movie_player(void (*check)(bool right, const char *what)) {
    char notes[32];
    MoviePicture picture;
    uint64_t number;
    make_disc();
    memset(game_pointer(SETTINGS), 0, 64);
    memcpy(game_pointer(SETTINGS + 0x18), (uint32_t[]){WORK}, 4);
    uint32_t player = g_mwPlyCreateSofdec(SETTINGS);
    play(player, 2, notes);
    check(strcmp(notes, "ss") == 0, "a movie player starts out stopped");

    g_mwPlyStartAfs(player, ARCHIVE, 0);
    play(player, 6, notes);
    check(strcmp(notes, "r012ee") == 0, "a movie gets ready, shows each picture for a step and ends");
    check(!movie_picture_get(&picture, &number), "no picture is left after a movie's end");

    call(player, STOP, 0);
    g_mwPlyEntryAfs(player, ARCHIVE, 0);
    g_mwPlyEntryAfs(player, ARCHIVE, 0);
    g_mwPlySetLpFlg(player, 0);
    g_mwPlyStartSeamless(player);
    play(player, 6, notes);
    check(strcmp(notes, "r01201") == 0, "two movies in a row have no gap between them");
    check(word(RECORD + 0x20) == 4 && word(RECORD + 0x2C) == 1 && word(RECORD + 0x30) == 1, "a picture has its number in the row and in its movie");
    play(player, 3, notes);
    check(strcmp(notes, "2--") == 0, "a row that may get longer keeps its last picture");
    g_mwPlyEntryAfs(player, ARCHIVE, 0);
    g_mwPlyReleaseSeamless(player);
    play(player, 5, notes);
    check(strcmp(notes, "012ee") == 0, "a movie named later goes on, and then the row ends");

    g_mwPlyStartAfsLp(player, ARCHIVE, 0);
    play(player, 9, notes);
    check(strcmp(notes, "r01201201") == 0, "a repeating movie starts again without a gap");
    call(player, PAUSE, 1);
    play(player, 3, notes);
    check(strcmp(notes, "---") == 0, "a paused movie stands still");
    call(player, PAUSE, 0);
    play(player, 2, notes);
    check(strcmp(notes, "20") == 0, "it goes on where it was");
    for (int i = 0; i < 4; i++)
        g_mwPlySwitchToIdle();
    play(player, 1, notes);
    check(strcmp(notes, "0") == 0, "after a slow step the picture is the one whose time it is");
    call(player, STOP, 0);
    play(player, 1, notes);
    check(strcmp(notes, "s") == 0 && !movie_picture_get(&picture, &number), "a stopped movie leaves no picture");

    g_mwPlyStartAfs(player, ARCHIVE, 1);
    play(player, 3, notes);
    check(strcmp(notes, "rff") == 0, "a file that is no movie is an error the game hears of");
}
