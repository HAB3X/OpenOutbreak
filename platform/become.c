#include "become.h"

#ifndef _WIN32
#include <unistd.h>

void become_program(const char *path, char **arguments) { execv(path, arguments); }
#else
#include <process.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "sdl.h"

// Windows hands a program one line, which that program takes apart at the spaces. This is how each argument has to stand there to come out whole.
static char *quoted(const char *argument) {
    char *line = malloc(2 * strlen(argument) + 3), *to = line;
    if (!line)
        return NULL;
    *to++ = '"';
    for (const char *from = argument;; from++) {
        size_t slashes = strspn(from, "\\");
        from += slashes;
        for (size_t i = 0; i < (*from == '"' || !*from ? 2 * slashes : slashes); i++)
            *to++ = '\\';
        if (!*from)
            break;
        if (*from == '"')
            *to++ = '\\';
        *to++ = *from;
    }
    strcpy(to, "\"");
    return line;
}

// The other program ends with this one, also when somebody ends this one from outside.
static void end_together(void) {
    static HANDLE job;
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits = {.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE};
    if (job || !(job = CreateJobObjectA(NULL, NULL)))
        return;
    SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof limits);
    AssignProcessToJobObject(job, GetCurrentProcess());
}

// Windows cannot exchange a running program. This one stays, without a window, until the other has ended, and ends as that one did.
void become_program(const char *path, char **arguments) {
    int count = 0;
    while (arguments[count])
        count++;
    char **line = calloc((size_t)count + 1, sizeof *line);
    for (int i = 0; line && i < count; i++)
        if (!(line[i] = quoted(arguments[i])))
            return;
    if (!line)
        return;
    fflush(NULL);
    if (sdl.SDL_Quit)
        sdl.SDL_Quit();
    end_together();
    intptr_t status = _spawnv(_P_WAIT, path, (const char *const *)line);
    if (status != -1)
        exit((int)status);
}
#endif
