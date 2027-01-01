#include "port.h"

#include <stdio.h>
#include <stdlib.h>
#if defined(__APPLE__) || defined(__linux__)
#include <execinfo.h>
#elif defined(_WIN32)
#include "callers_windows.h"
#endif
#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#endif

static void write_line(FILE *to, const char *format, va_list values) {
    fprintf(to, "[%5u] ", game_step());
    vfprintf(to, format, values);
    fputc('\n', to);
#ifdef _WIN32
    fflush(to);   // Windows keeps whole blocks back, and a crash would take the last lines with it
#endif
}

void log_line(const char *format, ...) {
    va_list values;
    va_start(values, format);
    write_line(stdout, format, values);
    va_end(values);
}

bool log_is_read(void) {
#ifdef _WIN32
    return _fileno(stderr) >= 0;             // log_find_console has looked for a console
#else
    struct stat to;
    return isatty(STDERR_FILENO) || (fstat(STDERR_FILENO, &to) == 0 && (S_ISFIFO(to.st_mode) || S_ISREG(to.st_mode)));
#endif
}

void stop_for_player(const char *format, ...) {
    va_list values;
    fflush(stdout);
    va_start(values, format);
    vfprintf(stderr, format, values);
    va_end(values);
    fputc('\n', stderr);
    exit(1);
}

// A program with a window of its own gets no console from Windows, which would show one behind the game. When its lines go into a file or to another
// program, as to the launcher, they need none. That is so when stdout has a number.
void log_find_console(void) {
#ifdef _WIN32
    if (_fileno(stdout) < 0 && AttachConsole(ATTACH_PARENT_PROCESS) && (!freopen("CONOUT$", "w", stdout) || !freopen("CONOUT$", "w", stderr)))
        FreeConsole();
#endif
}

void stop_program(const char *format, ...) {
    va_list values;
    fflush(stdout);
    va_start(values, format);
    write_line(stderr, format, values);
    va_end(values);
#if defined(__APPLE__) || defined(__linux__)
    void *calls[40];   // who asked: the game's functions show as g_ and their name
    backtrace_symbols_fd(calls, backtrace(calls, COUNT(calls)), 2);
#elif defined(_WIN32)
    callers_print(__builtin_frame_address(0));
#endif
    exit(1);
}
