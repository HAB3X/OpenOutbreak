// Starts the game: opens the disc, loads the boot program, and calls the game's own main as the PS2 does.
#include "port.h"
#include "way_out.h"

#include "../drawing/between_check.h"
#include "../drawing/lamps.h"
#include "../drawing/picture_settings.h"
#include "../drawing/picture_times.h"
#include "../drawing/picture_watch.h"
#include "../drawing/renderer.h"
#include "../network/match.h"
#include "../network/relay.h"
#include "../network/router.h"
#include "../network/secure_line.h"
#include "../network/server_place.h"
#include "../network/the_game.h"
#include "../pages/rooms.h"
#include "../pages/screenshot.h"
#include "become.h"
#include "card_folder.h"
#include "english.h"
#include "events_file.h"
#include "full_speed.h"
#include "microphone.h"
#include "mods.h"
#include "voice_chat.h"
#include "player.h"
#include "settings.h"
#include "sound_output.h"
#include "window.h"

#ifdef __APPLE__
#include <pthread.h>
#endif
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game_addresses.h"   // PS2 addresses of the names this folder uses, written by tools/port.py

static const char usage[] =
    "usage: outbreak --disc FILE.iso [option]...\n"
    "  --no-window             show nothing, and play nothing on the sound device\n"
    "  --every-side            in a wide picture, show also where a room's set ends; for tools\n"
    "  --watch FOLDER          look in every picture for shapes that are there for one to three steps; for tests\n"
    "  --every-part            draw also the parts of a room that the camera's list leaves out; for tests\n"
    "  --no-sound              play nothing on the sound device; --fast has none either\n"
    "  --graphics NAME         metal on a Mac, vulkan elsewhere; there is no other choice yet\n"
    "  --steps N               end after N game steps (30 a second); without it the game runs until it is stopped\n"
    "  --fast                  do not wait for the real time of each screen refresh\n"
    "  --fixed-clock           the console's clock starts at 1 January 2004 in every run\n"
    "  --save-memory WHEN FILE write the game's memory when WHEN comes: a step of port/steps.txt,\n"
    "                          or ADDRESS=VALUE of 4 bytes in the game's memory, in hexadecimal\n"
    "  --sound-file FILE       write what is played to a WAV file\n"
    "  --sound-log FILE        write what the game asks of its sounds, a line each: step, milliseconds of sound, request\n"
    "  --card FOLDER           the memory card; without it there is one that cannot be used\n"
    "  --controls FILE         the player's keys and buttons (docs/CONTROLS.md); made when it is not there\n"
    "  --settings FILE         the player's settings, a line each (docs/SETTINGS.md); made when it is not there\n"
    "  --setting NAME VALUE    one of them for this run: language, prompts, look, resolution, textures, edges, shadows, shape,\n"
    "                          frame_rate, vsync, lighting, dynamic_lights\n"
    "  --language NAME         short for --setting language: english or japanese\n"
    "  --prompts NAME          short for --setting prompts: brackets, keys or round\n"
    "  --mods LIST             the player's mods (platform/mods.h); not with --original\n"
    "  --original              the game as the disc has it: its own text and picture, and the mouse does not point at menus\n"
    "  --script FILE           play the game by a script: tests/scripts/README.md\n"
    "  --events FILE           play it by a list of keys, mouse and window events, without a window: docs/TESTING_INPUT.md\n"
    "  --match TEXT            what NETWORK PLAY joins, for tests: HOST:PORT,CODE,ME,PLAYERS,SCENARIO,FILE,DIFFICULTY,CHARACTER\n"
    "  --relay TEXT            keep the middle of a match on this computer, for tests: HOST:PORT,CODE,CODE and up to two more\n"
    "  --test-certificate FILE  for a test server on this computer: who vouches for it\n"
    "  --test-doors DNS,SERVER  the doors of such a server, in place of 53 and 443\n"
    "  --microphone-file FILE  a test: what stands in for the microphone, as platform/microphone.h says\n"
    "  --reach-others          with --script or --events: other computers too; without it such a run stays on this one\n"
    "  --keep-packets FILE     with --relay: write every packet that the players send\n"
    "  --size WIDTHxHEIGHT     without a window: draw pictures as large as a window of so many dots would have them\n"
    "  --time STEP             say at the end how long a picture takes, on average from this game step on\n"
    "  --pace STEP             say at the end how evenly pictures came, in real time, from this game step on\n"
    "  --screen HZ             a test, with --size: count on a screen that refreshes so often\n"
    "  --dark-flashes          a test, with dynamic_lights: flashes are there, but give no light\n"
    "  --check-between         a test: whether pictures between two steps begin and end where they should (docs/SMOOTH.md)\n"
    "  --pictures FOLDER       where the script's pictures go (PPM)\n";

enum { MOST_SETTINGS = 32 };
static jmp_buf run_end;
// On Windows a jump back also unwinds every function between, which ended the program in the game's code. With no frame given it only jumps.
#if defined(_WIN32) && defined(__x86_64__)
#define MARK_RUN_END() _setjmp(run_end, NULL)
#else
#define MARK_RUN_END() setjmp(run_end)
#endif

_Noreturn void end_run(void) { longjmp(run_end, 1); }

void call_game(uint32_t address, uint32_t a, uint32_t b, uint32_t c) {
    void(GAME_CALL * code)(uint32_t, uint32_t, uint32_t) = game_code_at(address);
    if (!code)
        stop_program("the game asked to have %08X called, where it has no function", address);
    code(a, b, c);
}


// The PS2 tells a program its own path, as it was started from the disc.
// A server of ours on this computer has a certificate that nobody else would vouch for. It counts for this computer only (network/secure_line.h).
static void trust_for_test(const char *path) {
    enum { MOST = 8192 };
    uint8_t bytes[MOST];
    FILE *file = fopen(path, "rb");
    if (!file)
        stop_program("the certificate cannot be read: %s", path);
    secure_trust_here(bytes, (int32_t)fread(bytes, 1, sizeof bytes, file));
    fclose(file);
}

static uint32_t make_arguments(void) {
    enum { ROOM_FOR_PATHS = 256 };
    uint32_t *block = game_pointer(ADDRESS__args);
    block[0] = 1;
    block[1] = ADDRESS__args + 17 * 4;   // room for the 16 paths the PS2 can pass comes first
    snprintf(game_pointer(block[1]), ROOM_FOR_PATHS, "cdrom0:\\%s;1", game_boot_file);
    return ADDRESS__args + 4;
}

static uint32_t number(const char *text) {
    char *end;
    unsigned long n = strtoul(text, &end, 10);
    return *text && !*end ? (uint32_t)n : 0;
}

// Each game has a program of its own, side by side. This one, given the other game's disc, becomes the other.
static void leave_to_other_program(char **arguments) {
    DiscFile file;
    if (disc_find(game_boot_file, &file) || !disc_find(other_boot_file, &file))
        return;
    const char *own = arguments[0], *end = own + strlen(own);
    while (end > own && end[-1] != '/' && end[-1] != '\\')
        end--;
    char *path = malloc((size_t)(end - own) + strlen(other_program) + 1);
    if (!path)
        stop_program("no memory for the other game's program");
    memcpy(path, own, (size_t)(end - own));
    strcpy(path + (end - own), other_program);
    arguments[0] = path;
    become_program(path, arguments);
    stop_program("this disc is the other game's, and its program %s could not be started", path);
}

int main(int count, char **arguments) {
    log_find_console();
    the_game_is(game_number);
    const char *disc = NULL, *system = NULL, *script = NULL, *events = NULL, *pictures = NULL, *settings_file = NULL, *mods = NULL;
    const char *set[MOST_SETTINGS][2];          // for this run, whatever the file says
    int set_count = 0;
    bool window = true;
    uint16_t dns_door, server_door;
    bool reach_others = false;
    int width = 0, height = 0;
    SoundSettings sound = {.play = true};
    MatchSettings match;
    RelaySettings meeting = {0};
    const char *keep_packets = NULL;
    tv_settings.real_time = true;
    keep_full_speed();
    for (int i = 1; i < count; i++) {
        const char *what = arguments[i];
        if (strcmp(what, "--fast") == 0) {
            tv_settings.real_time = false;
        } else if (strcmp(what, "--fixed-clock") == 0) {
            clock_settings.fixed = true;
        } else if (strcmp(what, "--no-window") == 0) {
            window = false;
        } else if (strcmp(what, "--every-side") == 0) {
            renderer_show_every_side();
        } else if (strcmp(what, "--watch") == 0 && i + 1 < count) {
            picture_watch_start(arguments[++i]);
        } else if (strcmp(what, "--every-part") == 0) {
            renderer_show_every_part();
        } else if (strcmp(what, "--no-sound") == 0) {
            sound.play = false;
        } else if (strcmp(what, "--sound-file") == 0 && i + 1 < count) {
            sound.file = arguments[++i];
        } else if (strcmp(what, "--sound-log") == 0 && i + 1 < count) {
            sound.log = arguments[++i];
        } else if (strcmp(what, "--graphics") == 0 && i + 1 < count) {
            system = arguments[++i];
        } else if (strcmp(what, "--disc") == 0 && i + 1 < count) {
            disc = arguments[++i];
        } else if (strcmp(what, "--steps") == 0 && i + 1 < count && number(arguments[i + 1])) {
            tv_settings.last_step = number(arguments[++i]);
        } else if (strcmp(what, "--save-memory") == 0 && i + 2 < count) {
            steps_save_memory(arguments[i + 1], arguments[i + 2]);
            i += 2;
        } else if (strcmp(what, "--card") == 0 && i + 1 < count) {
            card_open(arguments[++i]);
        } else if (strcmp(what, "--controls") == 0 && i + 1 < count) {
            player_settings.controls_file = arguments[++i];
        } else if (strcmp(what, "--settings") == 0 && i + 1 < count) {
            settings_file = arguments[++i];
        } else if (strcmp(what, "--mods") == 0 && i + 1 < count) {
            mods = arguments[++i];
        } else if (strcmp(what, "--setting") == 0 && i + 2 < count && set_count < MOST_SETTINGS) {
            set[set_count][0] = arguments[++i];
            set[set_count++][1] = arguments[++i];
        } else if ((strcmp(what, "--language") == 0 || strcmp(what, "--prompts") == 0) && i + 1 < count && set_count < MOST_SETTINGS) {
            set[set_count][0] = what + 2;
            set[set_count++][1] = arguments[++i];
        } else if (strcmp(what, "--original") == 0) {
            player_settings.original = true;
            picture_settings_original_mode(true);
        } else if (strcmp(what, "--script") == 0 && i + 1 < count) {
            script = arguments[++i];
        } else if (strcmp(what, "--events") == 0 && i + 1 < count) {
            events = arguments[++i];
            window = false;
        } else if (strcmp(what, "--match") == 0 && i + 1 < count && match_read(arguments[i + 1], &match)) {
            match_prepare(&match);
            i++;
        } else if (strcmp(what, "--relay") == 0 && i + 1 < count && relay_read(arguments[i + 1], &meeting)) {
            i++;
        } else if (strcmp(what, "--test-certificate") == 0 && i + 1 < count) {
            trust_for_test(arguments[++i]);
        } else if (strcmp(what, "--test-doors") == 0 && i + 1 < count && sscanf(arguments[i + 1], "%5hu,%5hu", &dns_door, &server_door) == 2) {
            server_place_doors_here(dns_door, server_door);
            i++;
        } else if (strcmp(what, "--microphone-file") == 0 && i + 1 < count) {
            microphone_pretend(arguments[++i]);
        } else if (strcmp(what, "--reach-others") == 0) {
            reach_others = true;
        } else if (strcmp(what, "--keep-packets") == 0 && i + 1 < count) {
            keep_packets = arguments[++i];
        } else if (strcmp(what, "--size") == 0 && i + 1 < count && sscanf(arguments[i + 1], "%dx%d", &width, &height) == 2 && width > 0 &&
                   height > 0) {
            window = false;
            i++;
        } else if (strcmp(what, "--time") == 0 && i + 1 < count && number(arguments[i + 1])) {
            picture_times_start(number(arguments[++i]));
        } else if (strcmp(what, "--pace") == 0 && i + 1 < count && number(arguments[i + 1])) {
            tv_settings.pace_from = number(arguments[++i]);
        } else if (strcmp(what, "--screen") == 0 && i + 1 < count && number(arguments[i + 1])) {
            window_pretend_rate(number(arguments[++i]));
        } else if (strcmp(what, "--dark-flashes") == 0) {
            flashes_keep_dark();
        } else if (strcmp(what, "--check-between") == 0) {
            between_check_start();
        } else if (strcmp(what, "--pictures") == 0 && i + 1 < count) {
            screenshots_go_to(pictures = arguments[++i]);
        } else {
            fputs(usage, stderr);
            return 2;
        }
    }
    if (settings_file)
        settings_read(settings_file);
    bool understood = disc != NULL;
    for (int i = 0; i < set_count; i++)
        understood &= settings_set(set[i][0], set[i][1]);
    if (settings.original && !script) {
        player_settings.original = true;
        picture_settings_original_mode(true);
    }
    if (!understood) {
        fputs(usage, stderr);
        return 2;
    }
    if ((script || events || pictures) && !picture_settings_were_chosen()) {
        fputs("a test must say which look it wants: --setting look original, --setting look clean, or --original\n", stderr);
        return 2;
    }
    if ((script || events) && !reach_others)
        network_stay_here();
#ifdef _WIN32
    setvbuf(stdout, NULL, _IONBF, 0);        // Windows has no buffer that is written out line by line
#else
    setvbuf(stdout, NULL, _IOLBF, 0);
#endif
    disc_open(disc);
    leave_to_other_program(arguments);
    if (!game_memory_start())
        return 1;
    catch_faults();
    registers_start();
    answers_start();
    player_start();
    if (!player_settings.original)
        english_start(settings.english);
    if (mods && !player_settings.original)
        mods_start(mods, !tv_settings.real_time);
    load_main_program();
    if (events) {
        window_open(WINDOW_UNSEEN);
        events_file_open(events, pictures);
    }
    if (width && !events) {
        window_open(WINDOW_UNSEEN);
        window_set_size(width, height);
    }
    if (window || pictures || width)
        renderer_start(system, window);
    sound.play &= window && tv_settings.real_time;
    sound_start(&sound);
    if (script)
        scripted_start(script, pictures);
    meeting.keep = keep_packets;
    Relay *relay = meeting.players ? relay_open(&meeting) : NULL;
    if (meeting.players && !relay)
        stop_program("the match cannot meet at port %d of this computer", meeting.at.port);
    if (relay)
        printf("the match can meet\n");
#ifdef __APPLE__
    pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);    // the system is told that somebody waits for each picture
#endif
    if (MARK_RUN_END() == 0) {
        game_float_mode(true);
        way_out_play(make_arguments());
    }
    game_float_mode(false);
    way_out_close();
    voice_chat_end();
    sound_end();
    Gate *gate = match_gate();
    if (gate)
        printf("the match: %u packets from the others were refused here\n", gate->refused);
    match_end();
    rooms_leave_all();
    router_finish();
    if (relay) {
        RelayCounts counts = relay_counts(relay);
        printf("the match: %u packets passed on, %u refused\n", counts.passed_on, counts.refused);
        relay_close(relay);
    }
    printf("ended after %u game steps and %u screen refreshes; %llu KB of the PS2's drawing lists went undrawn\n", game_step(), tv_refreshes(),
           (unsigned long long)copier_quadwords() / 64);
    renderer_print_times();
    tv_print_pace();
    bool between_is_good = between_check_print();
    if (player_wants_restart() && !events) {
        become_program(arguments[0], arguments);
        stop_program("the program could not start again");
    }
    bool all_reached = steps_print() || settings.skip_intro;         // without the logos, their steps never come
    bool unfinished = scripted_is_playing() || events_file_plays();
    if (unfinished)
        printf("THE SCRIPT DID NOT COME TO ITS END\n");
    return all_reached && !unfinished && between_is_good ? 0 : 3;
}
