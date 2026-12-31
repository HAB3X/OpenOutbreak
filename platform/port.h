// What the parts of the PC side share. A function named g_X here is what the game's C calls as X, in place of the library or
// PS2 function of that name; tools/port.py finds them by that prefix. Its addresses and pointers are game addresses.
#pragma once

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>

#include "../runtime/game_memory.h"
#include "script.h"

#define COUNT(array) (sizeof(array) / sizeof *(array))

// ---- log.c -------------------------------------------------------------------------------------------------------------------

// One line on stdout, after the game step it belongs to.
void log_line(const char *format, ...) __attribute__((format(printf, 1, 2)));
// Ends the program with a message and exit status 1: something was asked for that the port cannot answer truthfully.
void log_find_console(void);      // Windows: what is printed is seen when the program is started by hand from a console
_Noreturn void stop_program(const char *format, ...) __attribute__((format(printf, 1, 2)));
// Whether somebody or something gets those lines and stderr's: a console, a file or the launcher.
bool log_is_read(void);
// Ends the program too, for what a player can mend: one plain sentence on stderr, and nothing of our own.
_Noreturn void stop_for_player(const char *format, ...) __attribute__((format(printf, 1, 2)));
void catch_faults(void);          // from then on a use of memory that is not there is reported by stop_program

// ---- names.c, with the list tools/port.py writes -------------------------------------------------------------------------------

typedef struct GameName {
    uint32_t address;
    const char *program, *name;
} GameName;
extern const GameName game_names[];       // every function of the game's programs, by address
extern const uint32_t game_name_count;

typedef struct NativeFunction {
    const char *name;
    uint32_t address;
    void *code;
} NativeFunction;
extern const NativeFunction native_functions[];   // every g_X of ours the game's lists know
extern const uint32_t native_function_count;

// What differs between the two games, from tools/games.py
typedef struct ProgramPlace {
    const char *name;        // submain
    uint32_t start;          // where the PS2 loads it; some lie over each other
} ProgramPlace;
extern const int game_number;              // 1 or 2
extern const char *const game_boot_file, *const other_boot_file, *const other_program;    // the other game's: its boot file and our program for it
extern const char *const game_drivers_file;                // with the programs for the PS2's second processor
extern const char *const game_letters_file;                // the picture of all letters among the menus' pictures
extern const int game_scenarios[];                         // the numbers of the game's archives of rooms: 1 is r001.afs
extern const uint32_t game_scenario_count;
extern const ProgramPlace program_places[];
extern const uint32_t program_place_count;
// Which picture of a file of this disc is the one that File 1's has by another number (port/pictures.tsv)
typedef struct PicturePlace {
    const char *file;        // demo_com.tex
    int32_t file1, here;
} PicturePlace;
extern const PicturePlace picture_places[];
extern const uint32_t picture_place_count;

const char *function_name(uint32_t address);      // "?" when no list has it
uint32_t function_address(const char *name);      // stops the program when no list has it

// ---- disc.c: the player's disc image -----------------------------------------------------------------------------------------

enum { SECTOR = 2048 };
typedef struct DiscFile {
    uint32_t sector, size;   // size in bytes
} DiscFile;
void disc_open(const char *image);
// Case and a version ending (";1") do not matter; either slash parts folders.
bool disc_find(const char *path, DiscFile *file);
void disc_read(uint32_t sector, uint32_t count, void *to);
// A file inside an archive (AFS) by its name.
bool disc_find_member(DiscFile archive, const char *name, DiscFile *member);

// disc_files.c: one member of an archive the game has loaded
DiscFile disc_archive_member(int32_t archive, int32_t number);

// ---- programs.c: the game's own program files --------------------------------------------------------------------------------

void load_main_program(void);
bool program_is_loaded(const char *program);

// ---- answers.c ----------------------------------------------------------------------------------------------------------------

void answers_start(void);

// ---- tv.c: the screen refresh, 60 times a second --------------------------------------------------------------------------------

typedef struct TvSettings {
    bool real_time;          // wait for the real time of each refresh
    uint32_t last_step;      // end the program after this many game steps; 0: never
    uint32_t pace_from;      // from this step on, count how evenly pictures come; 0: never
} TvSettings;
extern TvSettings tv_settings;
uint32_t tv_refreshes(void);
void tv_print_pace(void);                // for --pace
// For tests: from now on writes every picture that a screen of `rate` refreshes a second, a multiple of 60, would show: one PPM after another. Without
// a path the film ends.
void tv_film(const char *path, int rate);

// ---- scripted.c: the game played by a script, for tests ------------------------------------------------------------------------

void scripted_start(const char *file, const char *pictures);     // `pictures`: the folder for them, or null
bool scripted_is_open(void);              // a script was started
ScriptPad scripted_at_pad_read(void);     // what it holds down in this step
bool scripted_is_playing(void);           // not at its end yet

// ---- clock.c --------------------------------------------------------------------------------------------------------------------

typedef struct ClockSettings {
    bool fixed;              // the same date and time in every run, for tests
} ClockSettings;
extern ClockSettings clock_settings;

// ---- registers.c, copier.c ------------------------------------------------------------------------------------------------------

void registers_start(void);
uint64_t copier_quadwords(void);          // copied so far, for the summary

// ---- steps.c: where the start-up order has got to -----------------------------------------------------------------------------

uint32_t game_step(void);                 // frames of the game's own loop so far
// Each step's first time, for the summary; answers whether all were reached.
bool steps_print(void);
extern const char *const step_functions[];   // port/steps.txt, in the order the game takes them
extern const uint32_t step_count;
// Writes the game's memory to a file, once: when the step named `when` starts, or at the first screen refresh when the
// condition in it holds ("2F85D8=701", numbers in hexadecimal; several with commas).
void steps_save_memory(const char *when, const char *file);
void steps_at_refresh(void);
void save_memory(const char *file);       // now

// ---- main.c ---------------------------------------------------------------------------------------------------------------------

_Noreturn void end_run(void);             // the run asked for is over: back to main, which reports

// The text at a game address.
static inline const char *game_text(uint32_t address) { return game_pointer(address); }
// Runs one of the game's functions by its address, with up to three whole arguments.
void call_game(uint32_t address, uint32_t a, uint32_t b, uint32_t c);
