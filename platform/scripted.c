// The scripted player inside the port: gives script.c the game's memory and takes the pictures it asks for.
#include "port.h"
#include "game_addresses.h"

#include <stdio.h>
#include <string.h>
#ifndef _WIN32
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#endif

#include "../drawing/renderer.h"
#include "../network/match.h"
#include "script.h"
#include "settings.h"

static const char *folder;
static bool is_open, playing;
static bool ending;
static bool is_copy;             // made by branch
static const ScriptHost host;

static uint32_t read_game(uint32_t address) {
    if (!game_memory_has(address, 4))
        stop_program("the script asks for %08X, where the game has no memory", address);
    uint32_t value;
    memcpy(&value, game_pointer(address), 4);
    return value;
}

static void write_game(uint32_t address, uint32_t value) {
    read_game(address);              // stops when there is no such memory
    memcpy(game_pointer(address), &value, 4);
}

static void take_picture(const char *name) {
    if (is_copy) {
        log_line("no picture of %s: this is a copy of the program", name);
        return;
    }
    char path[1024];
    if (!folder)
        stop_program("the script takes pictures: --pictures says where to");
    if (snprintf(path, sizeof path, "%s/%s.ppm", folder, name) >= (int)sizeof path)
        stop_program("the path for the picture %s is too long", name);
    renderer_save_finished(path);
}

static void write_memory(const char *name) {
    char path[1024];
    if (!folder || snprintf(path, sizeof path, "%s/%s.bin", folder, name) >= (int)sizeof path)
        stop_program("the script writes the game's memory: --pictures says where to");
    save_memory(path);
}

#ifndef _WIN32
// For finding the way through a long scenario: this program stays at the place it has come to. A copy of it plays the other script from here,
// and whenever that file changes a new copy plays it from here again. A copy has no connection to the graphics card, so it takes no
// pictures, and the program must not have one either: --pictures must not be given.
static void branch(const char *script) {
    static char path[1024], beside[1024];
    if (folder)
        stop_program("branch works without pictures only: leave --pictures out");
    snprintf(path, sizeof path, "%s", script);
    snprintf(beside, sizeof beside, "%s", script);
    char *end = strrchr(beside, '/');
    if (!end)
        stop_program("branch needs the script's whole path");
    *end = '\0';
    for (time_t played = 0;;) {
        struct stat file;
        while (stat(path, &file) != 0 || file.st_mtime == played)
            nanosleep(&(struct timespec){0, 100000000}, NULL);
        played = file.st_mtime;
        fflush(NULL);
        pid_t copy = fork();
        if (copy < 0)
            stop_program("no copy of the program could be made");
        if (copy == 0)
            break;
        waitpid(copy, NULL, 0);
        log_line("branch: that copy has ended");
    }
    folder = beside;             // for the memory files
    is_copy = true;
    script_open(path, &host);
}
#else
#define branch NULL
#endif

// The copies of one match play side by side, each with its own folder for pictures: 0, 1 and so on beside each other. A file in it says "I am here".
static bool meet(const char *name) {
    const MatchSettings *match = match_settings();
    char path[1024];
    if (!folder || !match->players)
        stop_program("to meet there must be others: tools/two_players.py starts them");
    snprintf(path, sizeof path, "%s/%s.here", folder, name);
    FILE *file = fopen(path, "a");
    if (!file)
        stop_program("%s cannot be written", path);
    fclose(file);
    for (int i = 0; i < match->players; i++) {
        snprintf(path, sizeof path, "%s/../%d/%s.here", folder, i, name);
        file = fopen(path, "r");
        if (!file)
            return false;
        fclose(file);
    }
    return true;
}

static void say(const char *text) { log_line("%s", text); }
static void wrong(const char *text) { stop_program("%s", text); }

static void finished(void) {
    playing = false;
    ending = true;
    log_line("script: finished");
}

void GAME_CALL g_port_turn_view(int32_t right, int32_t down);           // port/play/view.c
static void look(float right, float down) { g_port_turn_view((int32_t)(right * 65536 / 360), (int32_t)(down * 65536 / 360)); }

static void film(const char *name, uint32_t rate) {
    char path[1024];
    if (name && (!folder || snprintf(path, sizeof path, "%s/%s.ppms", folder, name) >= (int)sizeof path))
        stop_program("the script films: --pictures says where to");
    if (!is_copy)
        tv_film(name ? path : NULL, (int)rate);
}

// Calls a small function of the game's for ever: what a step of the game that never ends is like.
static void stall(void) {
    for (;;)
        call_game(ADDRESS_get_callback_scheduler_gate, 0, 0, 0);
}

static void stray(void) { call_game(ADDRESS_flvecCalcDistance, 0xF0000000, 0xF0000010, 0); }

static const ScriptHost host = {read_game, write_game, take_picture, write_memory, branch, say, wrong, finished, settings_set, look, film, meet, stall, stray};

void scripted_start(const char *file, const char *pictures) {
    folder = pictures;
    is_open = playing = true;
    script_open(file, &host);
}

ScriptPad scripted_at_pad_read(void) {
    if (ending)              // a step later, so that the last picture is made
        end_run();
    ScriptPad pad = script_at_pad_read();
    if (script_hides_movie())
        renderer_hide_movies();
    return pad;
}

bool scripted_is_open(void) { return is_open; }
bool scripted_is_playing(void) { return playing; }
