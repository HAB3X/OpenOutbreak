#include "card_folder.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "port.h"
#include "replace_file.h"

enum { LONGEST_PATH = 1024, MOST_IN_A_FOLDER = 256 };
static const char *root;
static const char BEING_WRITTEN[] = ".being-written";
// A file is made in one step of the game and filled some steps later. Until then it is only here: a program that ends in between must not
// leave an empty save behind, which the game would call damaged.
static char made[LONGEST_PATH];
static int problem;                                     // errno of the last thing that failed
static bool copy_failed;                                // and it was the copy of the other game's saves
static bool place_of_other(const char *inside, char path[LONGEST_PATH]);

static bool make_folder(const char *path) {
#ifdef _WIN32
    return mkdir(path) == 0;
#else
    return mkdir(path, 0755) == 0;
#endif
}

// The folder and those it lies in: on a player's first day there is none of them.
static bool make_folders(const char *path) {
    char part[LONGEST_PATH];
    snprintf(part, sizeof part, "%s", path);
    for (char *c = part + 1; *c; c++)
        if (*c == '/') {
            *c = '\0';
            make_folder(part);                          // it may be there already
            *c = '/';
        }
    return make_folder(part);
}

void card_open(const char *folder) {
    if (strlen(folder) + 64 > LONGEST_PATH)
        stop_program("the path of the memory card's folder is too long");
#ifdef _WIN32
    static char path[LONGEST_PATH];         // Windows takes both strokes between folders; here there is one
    snprintf(path, sizeof path, "%s", folder);
    for (char *c = path; *c; c++)
        *c = *c == '\\' ? '/' : *c;
    folder = path;
#endif
    root = folder;
}

const char *card_problem(void) {
    switch (problem) {
    case EACCES: case EPERM: case EROFS:
        return "No permission to write:";
    case ENOSPC:
#ifdef EDQUOT                        // Windows has no such number
    case EDQUOT:
#endif
        return "Disk full:";
    case ENOENT:
        return "Folder not found:";
    case ENOTDIR: case EEXIST:
        return "A file is in the way:";
    case EIO: case ENXIO: case ENODEV:
        return "Disk not responding:";
    }
    return "Unknown error:";
}

const char *card_place(void) {
    enum { LINE = 46, DOTS = 3 };
    static char shown[LINE + 1];
    char whole[2 * LONGEST_PATH] = "", other[LONGEST_PATH];
    const char *folder = copy_failed && place_of_other("backups", other) ? other : root;
    if (!folder)
        return "none";
    if (folder[0] != '/' && folder[0] != '\\' && !strchr(folder, ':') && getcwd(whole, LONGEST_PATH))
        strcat(whole, "/");
    strcat(whole, folder);
    size_t length = strlen(whole);
    snprintf(shown, sizeof shown, "%s%s", length > LINE ? "..." : "", length > LINE ? whole + length - (LINE - DOTS) : whole);
    for (char *c = shown; *c; c++)
        *c = *c == '\\' ? '/' : *c < ' ' || *c > '~' || strchr("~^`{}<>%", *c) ? '?' : *c;
    return shown;
}

bool card_is_formatted(void) {
    struct stat s;
    return root && stat(root, &s) == 0 && S_ISDIR(s.st_mode);
}

CardResult card_format(void) {
    if (card_is_formatted())
        return CARD_DONE;
    if (root && make_folders(root))
        return CARD_DONE;
    problem = root ? errno : 0;
    return CARD_FAILED;
}

// ---- The other game's saves ----------------------------------------------------------------------------------------------------------------------------

static bool may_write_over_other;

// SLPM_654.28 is BISLPM-65428 on a card
static void code_of_other(char code[16]) {
    const char *file = other_boot_file;
    snprintf(code, 16, "BI%.4s-%.3s%.2s", file, file + 5, file + 9);
}

static bool is_of_other(const char *name) {
    char code[16];
    code_of_other(code);
    return strncmp(name, code, strlen(code)) == 0;
}

// `inside` is saves or backups. False when this game's folder is not one of the launcher's two, so that nobody knows where the other lies.
static bool place_of_other(const char *inside, char path[LONGEST_PATH]) {
    static const char SAVES[] = "/saves", FILE[] = "/file";
    char whole[LONGEST_PATH];
    snprintf(whole, sizeof whole, "/%s", root ? root : "");
    for (char *c = whole; *c; c++)
        *c = *c == '\\' ? '/' : *c;
    size_t length = strlen(whole);
    while (length > 1 && whole[length - 1] == '/')
        whole[--length] = '\0';
    size_t ending = strlen(FILE) + 1 + strlen(SAVES);
    if (length < ending)
        return false;
    char *number = whole + length - strlen(SAVES) - 1;
    if (strcmp(number + 1, SAVES) != 0 || (*number != '1' && *number != '2') || strncmp(number - strlen(FILE), FILE, strlen(FILE)) != 0)
        return false;
    *number = *number == '1' ? '2' : '1';
    number[1] = '\0';
    return snprintf(path, LONGEST_PATH, "%s/%s", whole + 1, inside) < LONGEST_PATH;
}

// ---- Names ------------------------------------------------------------------------------------------------------------------------------------------

typedef enum { TO_READ, TO_CHANGE } Purpose;

// The game's name inside the card's folder. False for one that would lead out of it or that a PC cannot store, and for a change to the other game's saves.
static bool path_of(const char *name, Purpose purpose, char path[LONGEST_PATH]) {
    while (*name == '/')
        name++;
    if (!root || !*name || strstr(name, "..") || strpbrk(name, "\\:*?\"<>|"))
        return false;
    char other[LONGEST_PATH];
    struct stat s;
    if (is_of_other(name)) {
        if (purpose == TO_CHANGE)
            return false;
        if (place_of_other("saves", other) && snprintf(path, LONGEST_PATH, "%s/%s", other, name) < LONGEST_PATH && stat(path, &s) == 0)
            return true;
    }
    return snprintf(path, LONGEST_PATH, "%s/%s", root, name) < LONGEST_PATH;
}

static bool look_at(const char *path, const char *name, CardEntry *entry) {
    struct stat s;
    if (stat(path, &s) != 0)
        return false;
    *entry = (CardEntry){.is_folder = S_ISDIR(s.st_mode), .size = S_ISDIR(s.st_mode) ? 0 : (int32_t)s.st_size, .changed = s.st_mtime};
    snprintf(entry->name, sizeof entry->name, "%s", name);
    return true;
}

CardResult card_look(const char *name, CardEntry *entry) {
    char path[LONGEST_PATH];
    if (!path_of(name, TO_READ, path))
        return CARD_FAILED;
    const char *last = strrchr(name, '/');
    last = last ? last + 1 : name;
    if (look_at(path, last, entry))
        return CARD_DONE;
    if (strcmp(path, made) != 0)
        return CARD_NOT_FOUND;
    *entry = (CardEntry){.changed = time(NULL)};
    snprintf(entry->name, sizeof entry->name, "%s", last);
    return CARD_DONE;
}

static int by_name(const void *a, const void *b) { return strcmp(((const CardEntry *)a)->name, ((const CardEntry *)b)->name); }

static int32_t list(const char *path, CardEntry *entries, int32_t most) {
    DIR *folder = opendir(path);
    if (!folder)
        return 0;
    int32_t count = 0;
    char inside[LONGEST_PATH];
    for (struct dirent *e; count < most && (e = readdir(folder));)
        if (e->d_name[0] != '.' && snprintf(inside, sizeof inside, "%s/%s", path, e->d_name) < (int)sizeof inside)
            count += look_at(inside, e->d_name, &entries[count]);
    closedir(folder);
    qsort(entries, (size_t)count, sizeof *entries, by_name);
    return count;
}

int32_t card_list(const char *name, CardEntry *entries, int32_t most) {
    char path[LONGEST_PATH];
    if (!*name || strcmp(name, "/") == 0)
        return root ? list(root, entries, most) : 0;
    return path_of(name, TO_READ, path) ? list(path, entries, most) : 0;
}

// As a card counts: whole kilobytes, and one for every two names.
int32_t card_used_kilobytes(void) {
    static CardEntry saves[MOST_IN_A_FOLDER], files[MOST_IN_A_FOLDER];
    int32_t save_count = card_list("", saves, MOST_IN_A_FOLDER), used = (save_count + 1) / 2;
    for (int32_t i = 0; i < save_count; i++) {
        int32_t file_count = card_list(saves[i].name, files, MOST_IN_A_FOLDER);
        used += (file_count + 1) / 2 + 1;
        for (int32_t k = 0; k < file_count; k++)
            used += (files[k].size + 1023) / 1024;
    }
    return used;
}

int32_t card_read(const char *name, void *to, int32_t from, int32_t size) {
    char path[LONGEST_PATH];
    FILE *file = path_of(name, TO_READ, path) ? fopen(path, "rb") : NULL;
    if (!file)
        return -1;
    int32_t got = fseek(file, from, SEEK_SET) == 0 ? (int32_t)fread(to, 1, (size_t)size, file) : -1;
    if (ferror(file))
        got = -1;
    fclose(file);
    return got;
}

// The whole file, or the old one stays as it was.
static CardResult write_file(const char *path, const void *bytes, int32_t size) {
    char fresh[LONGEST_PATH + sizeof BEING_WRITTEN];
    snprintf(fresh, sizeof fresh, "%s%s", path, BEING_WRITTEN);
    errno = 0;
    FILE *file = fopen(fresh, "wb");
    problem = errno;
    if (!file)
        return CARD_FAILED;
    bool good = fwrite(bytes, 1, (size_t)size, file) == (size_t)size;
    good = fclose(file) == 0 && good;
    if (good && replace_file(fresh, path)) {
        if (strcmp(path, made) == 0)
            made[0] = '\0';
        return CARD_DONE;
    }
    problem = errno;
    remove(fresh);
    return CARD_FAILED;
}

// The one write into the other game's saves: its main file, which has the name of its folder, there already and as large.
static bool is_allowed_once(const char *name, int32_t size, char path[LONGEST_PATH]) {
    const char *slash = strchr(name, '/');
    struct stat s;
    char other[LONGEST_PATH];
    bool allowed = may_write_over_other && slash && strlen(slash + 1) == (size_t)(slash - name) && strncmp(name, slash + 1, (size_t)(slash - name)) == 0 &&
                   !strstr(name, "..") && place_of_other("saves", other) && snprintf(path, LONGEST_PATH, "%s/%s", other, name) < LONGEST_PATH &&
                   stat(path, &s) == 0 && S_ISREG(s.st_mode) && s.st_size == size;
    may_write_over_other = false;
    return allowed;
}

CardResult card_write(const char *name, const void *bytes, int32_t size) {
    char path[LONGEST_PATH];
    while (*name == '/')
        name++;
    copy_failed = false;
    if (is_of_other(name) ? !is_allowed_once(name, size, path) : !path_of(name, TO_CHANGE, path))
        return CARD_FAILED;
    return write_file(path, bytes, size);
}

CardResult card_make_file(const char *name) {
    CardEntry entry;
    CardResult there = card_look(name, &entry);
    if (there != CARD_NOT_FOUND)
        return there == CARD_DONE ? CARD_EXISTS : there;
    // Whether it can be written shows now, as on a card, and not only when the game has bytes for it
    CardResult can = card_write(name, "", 0);
    if (can == CARD_DONE && path_of(name, TO_CHANGE, made))
        remove(made);
    return can;
}

CardResult card_make_folder(const char *name) {
    char path[LONGEST_PATH];
    CardEntry entry;
    if (is_of_other(name) && card_look(name, &entry) == CARD_DONE)
        return CARD_EXISTS;
    if (!path_of(name, TO_CHANGE, path))
        return CARD_FAILED;
    if (make_folder(path))
        return CARD_DONE;
    problem = errno;
    return problem == EEXIST ? CARD_EXISTS : CARD_FAILED;
}

CardResult card_remove(const char *name) {
    char path[LONGEST_PATH];
    CardEntry entry;
    if (!path_of(name, TO_CHANGE, path))
        return CARD_FAILED;
    if (strcmp(path, made) == 0) {
        made[0] = '\0';
        return CARD_DONE;
    }
    if (!look_at(path, "", &entry))
        return CARD_NOT_FOUND;
    return (entry.is_folder ? rmdir(path) : remove(path)) == 0 ? CARD_DONE : CARD_FAILED;
}

// ---- A copy of the other game's saves ---------------------------------------------------------------------------------------------------------------

// Null when it cannot be read as a whole.
static uint8_t *whole_file(const char *path, int32_t size) {
    uint8_t *bytes = malloc((size_t)size + 1);
    FILE *file = fopen(path, "rb");
    bool good = bytes && file && fread(bytes, 1, (size_t)size + 1, file) == (size_t)size && !ferror(file);
    if (file)
        fclose(file);
    if (!good) {
        free(bytes);
        return NULL;
    }
    return bytes;
}

static bool copy_file(const char *from, const char *to, int32_t size) {
    uint8_t *bytes = whole_file(from, size), *again = NULL;
    bool good = bytes && write_file(to, bytes, size) == CARD_DONE && (again = whole_file(to, size)) && memcmp(bytes, again, (size_t)size) == 0;
    free(bytes);
    free(again);
    return good;
}

// Both folders exist or can be made; what lies deeper than the files of a save is not a save's.
static bool copy_save(const char *from, const char *to) {
    static CardEntry files[MOST_IN_A_FOLDER];
    char here[LONGEST_PATH], there[LONGEST_PATH];
    int32_t count = list(from, files, MOST_IN_A_FOLDER);
    bool good = count > 0 && make_folder(to);
    for (int32_t i = 0; good && i < count; i++)
        good = !files[i].is_folder && snprintf(here, sizeof here, "%s/%s", from, files[i].name) < (int)sizeof here &&
               snprintf(there, sizeof there, "%s/%s", to, files[i].name) < (int)sizeof there && copy_file(here, there, files[i].size);
    return good;
}

// A copy that did not get whole. Only what this program has just made there.
static void remove_copy(const char *folder) {
    static CardEntry saves[MOST_IN_A_FOLDER], files[MOST_IN_A_FOLDER];
    char save[LONGEST_PATH], file[LONGEST_PATH];
    for (int32_t i = list(folder, saves, MOST_IN_A_FOLDER) - 1; i >= 0; i--) {
        if (snprintf(save, sizeof save, "%s/%s", folder, saves[i].name) >= (int)sizeof save)
            continue;
        for (int32_t k = list(save, files, MOST_IN_A_FOLDER) - 1; k >= 0; k--)
            if (snprintf(file, sizeof file, "%s/%s", save, files[k].name) < (int)sizeof file)
                remove(file);
        rmdir(save);
    }
    rmdir(folder);
}

bool card_back_up_other(void) {
    static CardEntry saves[MOST_IN_A_FOLDER];
    char from[LONGEST_PATH], to[LONGEST_PATH], made_first[LONGEST_PATH], here[LONGEST_PATH], there[LONGEST_PATH], date[32];
    time_t now = time(NULL);
    may_write_over_other = false;
    copy_failed = true;
    errno = 0;
    // The launcher lists its back-ups by names of this form (launcher/src/saves.cpp), and never throws one away that has nothing behind the date
    if (!strftime(date, sizeof date, "/%Y-%m-%d %H.%M.%S", localtime(&now)) || !place_of_other("saves", from) || !place_of_other("backups", to) ||
        strlen(to) + strlen(date) + sizeof BEING_WRITTEN >= sizeof to)
        return false;
    strcat(to, date);
    snprintf(made_first, sizeof made_first, "%s%s", to, BEING_WRITTEN);        // it gets its name when it is whole
    int32_t count = list(from, saves, MOST_IN_A_FOLDER), copied = 0;
    bool good = make_folders(made_first);
    for (int32_t i = 0; good && i < count; i++) {
        if (!saves[i].is_folder || !is_of_other(saves[i].name))
            continue;
        if (snprintf(here, sizeof here, "%s/%s", from, saves[i].name) >= (int)sizeof here || snprintf(there, sizeof there, "%s/%s", made_first, saves[i].name) >= (int)sizeof there ||
            !copy_save(here, there))
            good = false;
        copied++;
    }
    may_write_over_other = good && copied > 0 && rename(made_first, to) == 0;
    copy_failed = !may_write_over_other;
    problem = errno;
    if (copy_failed)
        remove_copy(made_first);
    return may_write_over_other;
}
