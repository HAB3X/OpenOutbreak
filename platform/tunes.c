#include "tunes.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "../sound/adx.h"
#include "port.h"
#include "streams.h"

enum { MUSIC_ARCHIVE = 0, MOST_OF_A_KIND = 16, MOST_TUNES = 64 };

// Which files of the disc's archive of music (bgm.afs) belong together. The scenarios' are as the game's own COLLECTION sells them, in its order; the rest go by
// the names that the files have there: select_01, option, lobbytop, result_01. "Extra" is what COLLECTION leaves out. Files that are the same as another, or
// silence of three seconds, are not here.
typedef struct Kind {
    const char *name;
    int8_t files[MOST_OF_A_KIND];            // -1 ends them
} Kind;
static const Kind file1[] = {
    {"Outbreak", {2, 73, 62, -1}}, {"Below Freezing Point", {6, 7, 72, 63, -1}}, {"The Hive", {20, 70, 65, -1}}, {"Hellfire", {18, 3, 64, -1}},
    {"Decisions, Decisions", {4, 32, 33, 74, 66, -1}}, {"Battle", {39, 42, 38, 41, 40, 36, 37, 43, 44, 45, 46, 47, -1}},
    {"Character Select", {69, -1}}, {"Options", {60, -1}}, {"Save", {67, -1}}, {"Lobby", {61, -1}}, {"Results", {58, 59, -1}},
    {"Extra", {8, 10, 12, 14, 16, 24, 34, 48, -1}}, {0},
}, file2[] = {
    {"Wild Things", {16, 17, 59, 32, -1}}, {"Underbelly", {57, 40, 54, -1}}, {"Flashback", {26, 28, 30, 60, 53, -1}}, {"Desperate Times", {24, 36, 37, -1}},
    {"End of the Road", {18, 20, 33, 34, 47, 35, -1}}, {"Other", {15, 55, 38, -1}},
    {"Character Select", {0, -1}}, {"Options", {1, -1}}, {"Lobby", {3, -1}}, {"Results", {9, 10, -1}},
    {"Extra", {11, 22, 39, 42, 43, 44, 45, 46, 48, 49, 50, 51, 52, 58, -1}}, {0},
};

static Tune tunes[MOST_TUNES];
static int8_t files[MOST_TUNES];
static int32_t count, now = -1;
static bool changed;                         // the game's own music gave way
static int32_t archive_before, file_before;

static int32_t length_of(int32_t file) {
    uint8_t start[SECTOR];
    AdxHeader header;
    DiscFile on_disc = disc_archive_member(MUSIC_ARCHIVE, file);
    disc_read(on_disc.sector, 1, start);
    return adx_read_header(start, on_disc.size, &header) ? 0 : (int32_t)((header.samples + header.rate / 2) / header.rate);
}

int32_t tunes_count(void) {
    if (count)
        return count;
    for (const Kind *k = game_number == 1 ? file1 : file2; k->name; k++)
        for (int i = 0; k->files[i] >= 0 && count < MOST_TUNES; i++) {
            Tune *t = &tunes[count];
            if (k->files[1] < 0)
                snprintf(t->name, sizeof t->name, "%s", k->name);
            else
                snprintf(t->name, sizeof t->name, "%s %d", k->name, i + 1);
            t->seconds = length_of(k->files[i]);
            files[count++] = k->files[i];
        }
    return count;
}

const Tune *tune_at(int32_t tune) { return &tunes[tune]; }

void tune_play(int32_t tune) {
    if (!changed && !stream_what_plays(&archive_before, &file_before))
        file_before = -1;
    changed = true;
    stream_play(MUSIC_ARCHIVE, files[tune]);
    now = tune;
}

int32_t tune_playing(void) {
    int32_t archive, file;
    if (now >= 0 && !stream_what_plays(&archive, &file))
        now = -1;                            // it does not repeat, and is over
    return now;
}

void tune_stop(void) {
    stream_play(MUSIC_ARCHIVE, -1);
    now = -1;
}

void tunes_leave(void) {
    if (changed)
        stream_play(archive_before, file_before);
    changed = false;
    now = -1;
}
