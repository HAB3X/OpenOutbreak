#include "screenshot.h"

#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>
#ifdef _WIN32
#include <direct.h>
#endif

#include "../drawing/renderer.h"
#include "../platform/png_file.h"
#include "../platform/port.h"
#include "draw.h"

enum { SHOWS_FOR = 60, FADES_FOR = 10 };                 // steps
static const char *folder_of_tests;
static const char *word;
static uint32_t shown_until;

void screenshots_go_to(const char *folder) { folder_of_tests = folder; }

static void make_folder(const char *path) {              // one that is there stays
#ifdef _WIN32
    _mkdir(path);
#else
    mkdir(path, 0755);
#endif
}

static bool find_folder(char *to, size_t room) {
    if (folder_of_tests)
        return snprintf(to, room, "%s", folder_of_tests) < (int)room;
#ifdef _WIN32
    const char *home = getenv("USERPROFILE");
#else
    const char *home = getenv("HOME");
#endif
    if (!home || snprintf(to, room, "%s/Pictures/OpenOutbreak", home) >= (int)room)
        return false;
    char above[1024];
    snprintf(above, sizeof above, "%s/Pictures", home);
    make_folder(above);
    make_folder(to);
    return true;
}

static bool is_there(const char *path) {
    struct stat about;
    return stat(path, &about) == 0;
}

void screenshot_take(void) {
    char folder[1024], path[1200], when[32];
    int32_t width, height;
    uint8_t *dots = renderer_finished_dots(&width, &height);
    if (!dots)
        return;
    time_t now = time(NULL);
    strftime(when, sizeof when, "%Y-%m-%d %H-%M-%S", localtime(&now));
    bool good = find_folder(folder, sizeof folder);
    for (int i = 1; good && (i == 1 || is_there(path)); i++)          // two within one second
        snprintf(path, sizeof path, i == 1 ? "%s/Outbreak File %d %s.png" : "%s/Outbreak File %d %s (%d).png", folder, game_number, when, i);
    good = good && png_write(path, dots, width, height);
    free(dots);
    if (good)
        log_line("the picture is in %s", path);
    else
        log_line("the picture could not be kept");
    word = good ? "Screenshot Saved" : "Screenshot Failed";
    shown_until = game_step() + SHOWS_FOR;
}

void screenshot_draw(void) {
    if (!word || game_step() >= shown_until)
        return;
    float left = shown_until - game_step() < FADES_FOR ? (float)(shown_until - game_step()) / FADES_FOR : 1;
    draw_words(word, renderer_left_edge() + 24, 36, WORDS_LEFT, &PLAIN_WORDS, WHITE, left);
}
