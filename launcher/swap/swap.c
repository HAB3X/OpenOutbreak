// Exchanges the program with its new version while the launcher is closed, and starts it. When the new version does not come up, the old one comes back. launcher/src/installed.h
// has the folder that this works in; it is the present one. The file `plan` there says what to do, a line each:
//
//   wait NUMBER       the launcher's process, which has to end first
//   place PATH        the program's place
//   program PATH      the launcher, as it is called from there
//   keep PATH         from there too: the player's own, which moves along
//   option WORD       for the launcher when it starts again
#ifdef _WIN32
#define UNICODE
#include <windows.h>
#else
#define _GNU_SOURCE
#include <errno.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/syscall.h>
#endif
#endif
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { LARGEST_PLAN = 1 << 20, MOST_KEPT = 4096, MOST_OPTIONS = 64, PATH_ROOM = 4096, LOOK = 50 };
enum { ENDS_WITHIN = 30000, MOVES_WITHIN = 15000, STARTS_WITHIN = 60000 };         // milliseconds

static struct {
    long process;
    const char *place, *program, *keep[MOST_KEPT], *options[MOST_OPTIONS];
    int kept, option_count;
} plan;

// ---- What each system does in its own way -----------------------------------------------------------------------------------------------------------------------

#ifdef _WIN32
typedef wchar_t Wide[PATH_ROOM];
static HANDLE child;

static const wchar_t *wide(const char *text, Wide to) {
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, to, PATH_ROOM))
        to[0] = 0;
    return to;
}

static void rest(void) { Sleep(LOOK); }

static bool is_there(const char *path) {
    Wide w;
    return GetFileAttributesW(wide(path, w)) != INVALID_FILE_ATTRIBUTES;
}

// A folder with an open file in it cannot be moved. Programs that look into new files, against viruses, let go of them after a moment.
static bool move(const char *from, const char *to) {
    Wide a, b;
    wide(from, a), wide(to, b);
    for (int waited = 0; !MoveFileExW(a, b, 0); waited += LOOK) {
        if (waited >= MOVES_WITHIN || GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_ALREADY_EXISTS)
            return false;
        rest();
    }
    return true;
}

static bool has_ended(long process) {
    HANDLE one = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)process);
    if (!one)
        return true;
    bool ended = WaitForSingleObject(one, 0) == WAIT_OBJECT_0;
    CloseHandle(one);
    return ended;
}

static bool exchange_at_once(const char *a, const char *b) { return (void)a, (void)b, false; }

// Windows gives a program one line, which it takes apart by itself: a quote and the strokes before it need a stroke each
static void add_word(wchar_t *line, size_t room, const char *word) {
    Wide w;
    size_t at = wcslen(line), strokes = 0;
    wide(word, w);
    if (at + 2 * wcslen(w) + 4 >= room)
        return;
    line[at++] = L'"';
    for (const wchar_t *c = w; *c; c++) {
        if (*c == L'"')
            for (strokes++; strokes; strokes--)
                line[at++] = L'\\';
        strokes = *c == L'\\' ? strokes + 1 : 0;
        line[at++] = *c;
    }
    for (; strokes; strokes--)
        line[at++] = L'\\';
    line[at++] = L'"', line[at++] = L' ', line[at] = 0;
}

static bool start(const char *path, const char *news) {
    static wchar_t line[32000];
    Wide program, folder;
    STARTUPINFOW how = {.cb = sizeof how};
    PROCESS_INFORMATION made;
    line[0] = 0;
    add_word(line, 32000, path);
    for (int i = 0; i < plan.option_count; i++)
        add_word(line, 32000, plan.options[i]);
    add_word(line, 32000, news);
    if (!CreateProcessW(wide(path, program), line, NULL, NULL, FALSE, 0, NULL, wide(plan.place, folder), &how, &made))
        return false;
    CloseHandle(made.hThread);
    child = made.hProcess;
    return true;
}

static bool child_has_ended(void) { return WaitForSingleObject(child, 0) == WAIT_OBJECT_0; }

static void stop_child(void) {
    TerminateProcess(child, 1);
    WaitForSingleObject(child, MOVES_WITHIN);
}

static void leave_child(void) {}
#else
static pid_t child;

static void rest(void) { nanosleep(&(struct timespec){.tv_nsec = LOOK * 1000000L}, NULL); }

static bool is_there(const char *path) {
    struct stat file;
    return lstat(path, &file) == 0;
}

static bool move(const char *from, const char *to) { return !is_there(to) && rename(from, to) == 0; }

static bool has_ended(long process) { return kill((pid_t)process, 0) != 0 && errno == ESRCH; }

static bool exchange_at_once(const char *a, const char *b) {
#ifdef __APPLE__
    return renamex_np(a, b, RENAME_SWAP) == 0;
#else
    enum { HERE = -100, EXCHANGE = 2 };                    // AT_FDCWD and RENAME_EXCHANGE
    return syscall(SYS_renameat2, HERE, a, HERE, b, EXCHANGE) == 0;
#endif
}

static bool start(const char *path, const char *news) {
    const char *words[MOST_OPTIONS + 8];
    int count = 0;
#ifdef __APPLE__
    // The system is to know it as an app that was opened, with permissions of its own. `open` ends when the app does, so an early end shows here as well.
    const char *open[] = {"/usr/bin/open", "-n", "-W", plan.place, "--args"};
    (void)path;
    for (; count < 5; count++)
        words[count] = open[count];
#else
    words[count++] = path;
#endif
    for (int i = 0; i < plan.option_count; i++)
        words[count++] = plan.options[i];
    words[count++] = news;
    words[count] = NULL;
    child = fork();
    if (child == 0) {
        setsid();
        if (chdir("/") == 0)
            execv(words[0], (char *const *)words);
        _exit(127);
    }
    return child > 0;
}

static bool child_has_ended(void) { return waitpid(child, NULL, WNOHANG) != 0; }

static void stop_child(void) {
    kill(child, SIGKILL);
    waitpid(child, NULL, 0);
}

static void leave_child(void) {
#ifdef __APPLE__
    kill(child, SIGTERM);                    // `open`, which has nothing more to wait for
#endif
}
#endif

// ---- The same everywhere ----------------------------------------------------------------------------------------------------------------------------------------

// Where the disk cannot do it at once, there is no program at all for a moment
static bool exchange(const char *a, const char *b) {
    if (exchange_at_once(a, b))
        return true;
    if (!move(a, "aside"))
        return false;
    if (!move(b, a)) {
        move("aside", a);
        return false;
    }
    return move("aside", b);
}

static bool take_along(const char *from, const char *to) {
    static char a[PATH_ROOM], b[PATH_ROOM];
    bool all = true;
    for (int i = 0; i < plan.kept; i++) {
        bool fits = snprintf(a, sizeof a, "%s/%s", from, plan.keep[i]) < PATH_ROOM && snprintf(b, sizeof b, "%s/%s", to, plan.keep[i]) < PATH_ROOM;
        if (fits && is_there(a))
            all &= move(a, b);
    }
    return all;
}

static bool comes_up(void) {
    for (int waited = 0; waited < STARTS_WITHIN; waited += LOOK) {
        if (is_there("started"))
            return true;
        if (child_has_ended())
            return is_there("started");
        rest();
    }
    return false;
}

static void end_work(void) {
    FILE *file = fopen("done", "wb");
    if (file)
        fclose(file);
}

static bool read_plan(char *text) {
    for (char *line = strtok(text, "\n"); line; line = strtok(NULL, "\n")) {
        char *rest_of_line = strchr(line, ' ');
        if (!rest_of_line)
            return false;
        *rest_of_line++ = 0;
        if (strcmp(line, "wait") == 0)
            plan.process = strtol(rest_of_line, NULL, 10);
        else if (strcmp(line, "place") == 0)
            plan.place = rest_of_line;
        else if (strcmp(line, "program") == 0)
            plan.program = rest_of_line;
        else if (strcmp(line, "keep") == 0 && plan.kept < MOST_KEPT)
            plan.keep[plan.kept++] = rest_of_line;
        else if (strcmp(line, "option") == 0 && plan.option_count < MOST_OPTIONS)
            plan.options[plan.option_count++] = rest_of_line;
        else
            return false;
    }
    return plan.process > 0 && plan.place && plan.program;
}

int main(void) {
    static char text[LARGEST_PLAN], path[PATH_ROOM];
    FILE *file = fopen("plan", "rb");
    size_t size = file ? fread(text, 1, sizeof text - 1, file) : 0;
    if (file)
        fclose(file);
    if (!size || !read_plan(text) || snprintf(path, sizeof path, "%s/%s", plan.place, plan.program) >= PATH_ROOM)
        return 2;
    for (int waited = 0; !has_ended(plan.process); waited += LOOK) {
        if (waited >= ENDS_WITHIN) {
            end_work();
            return 1;
        }
        rest();
    }
    bool is_exchanged = exchange(plan.place, "app");
    if (is_exchanged && take_along("app", plan.place) && start(path, "--updated")) {
        if (comes_up()) {
            leave_child();
            end_work();
            return 0;
        }
        stop_child();
    }
    if (is_exchanged) {
        take_along(plan.place, "app");
        exchange(plan.place, "app");
    }
    end_work();
    start(path, "--not-updated");
    return 1;
}
