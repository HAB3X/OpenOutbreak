// Tests of the PC side alone, without the game's code: text, the copier's lists, semaphores, movie pictures. What is right comes from the C
// standard and the PS2's manuals. A test that must stop the program runs in a process of its own.
#include "../drawing/drawn_places.h"
#include "../drawing/picture_settings.h"
#include "../input/typing.h"
#include "../platform/card_folder.h"
#include "../platform/cheat_table.h"
#include "../platform/kept_rules.h"
#include "../platform/movie_picture.h"
#include "../platform/port.h"
#include "../platform/settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef _WIN32
#include <process.h>
#else
#include <sys/wait.h>
#endif

#include "folders.h"

int32_t GAME_CALL g_sprintf(uint32_t to, uint32_t pattern, uint32_t values);
int32_t GAME_CALL g_strcmp(uint32_t a, uint32_t b);
int32_t GAME_CALL g__strtol_r(uint32_t library, uint32_t text, uint32_t end, int32_t base);
uint32_t GAME_CALL g_strncpy(uint32_t to, uint32_t from, uint32_t size);
uint32_t GAME_CALL g_memcpy(uint32_t to, uint32_t from, uint32_t size);
uint32_t GAME_CALL g_sceDmaGetChan(int32_t channel);
void GAME_CALL g_sceDmaSend(uint32_t registers, uint32_t first_tag);
int32_t GAME_CALL g_AddDmacHandler(int32_t channel, uint32_t function, int32_t next);
int32_t GAME_CALL g_EnableDmac(int32_t channel);
int32_t GAME_CALL g_CreateSema(uint32_t settings);
int32_t GAME_CALL g_WaitSema(int32_t id);
int32_t GAME_CALL g_SignalSema(int32_t id);
int32_t GAME_CALL g_sceUsbKbRead(int32_t keyboard, uint32_t data);

void test_movie_player(void (*check)(bool right, const char *what));       // movie_player_test.c

enum { TO = 0x1000, PATTERN = 0x2000, VALUES = 0x3000, TEXT = 0x4000, LIST = 0x10000, HANDLER = 0x500000 };
static int passed, failed;

// What the rest of the program supplies when the game is there
const char *const step_functions[] = {"none"};
const uint32_t step_count = 1;
const GameName game_names[] = {{0, "main", "none"}};
const uint32_t game_name_count = 1;
const NativeFunction native_functions[] = {{"none", 0, NULL}};
const uint32_t native_function_count = 0;
const char *const game_boot_file = "SLPM_654.28", *const other_boot_file = "SLPM_656.92", *const game_drivers_file = "", *const game_letters_file = "s20le04.bin";
const int game_scenarios[] = {1};
const uint32_t game_scenario_count = 1;
const ProgramPlace program_places[] = {{"none", 0}};
const uint32_t program_place_count = 0;
const PicturePlace picture_places[] = {{"none", 0, 0}};
const uint32_t picture_place_count = 0;
int32_t GAME_CALL g_port_input_mode(void);
void GAME_CALL g_port_find_menu(void);
void GAME_CALL g_port_mark_item(int32_t item);
void GAME_CALL g_port_drag_item(int32_t item, int32_t part);
int32_t GAME_CALL g_port_input_mode(void) { return 0; }
void GAME_CALL g_port_find_menu(void) {}
void GAME_CALL g_port_mark_item(int32_t item) { (void)item; }
int32_t GAME_CALL g_port_back_buttons(void);
int32_t GAME_CALL g_port_back_buttons(void) { return 0; }
void GAME_CALL g_port_scroll_list(int32_t lines);
void GAME_CALL g_port_scroll_list(int32_t lines) { (void)lines; }
int32_t GAME_CALL g_port_is_aiming(void);
int32_t GAME_CALL g_port_is_aiming(void) { return 0; }
void GAME_CALL g_port_turn_player(int32_t turn);
void GAME_CALL g_port_turn_player(int32_t turn) { (void)turn; }
int32_t GAME_CALL g_port_place_is_solid(int32_t item, int32_t x, int32_t y);
int32_t GAME_CALL g_port_place_is_solid(int32_t item, int32_t x, int32_t y) { return item + x + y >= 0; }
void GAME_CALL g_port_turn_view(int32_t right, int32_t down);
void GAME_CALL g_port_turn_view(int32_t right, int32_t down) { (void)right, (void)down; }
int32_t GAME_CALL g_port_health(void);
int32_t GAME_CALL g_port_health(void) { return -1; }
int32_t GAME_CALL g_port_view_counts(void);
int32_t GAME_CALL g_port_view_counts(void) { return 0; }
int32_t GAME_CALL g_port_character(void);
int32_t GAME_CALL g_port_character(void) { return 0; }
int32_t GAME_CALL g_port_is_grabbed(void);
int32_t GAME_CALL g_port_is_grabbed(void) { return 0; }
int32_t GAME_CALL g_port_pointer_start(void);
int32_t GAME_CALL g_port_pointer_start(void) { return 0; }
int32_t GAME_CALL g_port_aim_at(int32_t x, int32_t y);
int32_t GAME_CALL g_port_aim_at(int32_t x, int32_t y) { return x && y; }
void GAME_CALL g_port_draw_aim(int32_t x, int32_t y, int32_t marks);
void GAME_CALL g_port_draw_aim(int32_t x, int32_t y, int32_t marks) { (void)x, (void)y, (void)marks; }
int32_t GAME_CALL g_port_carry(int32_t item, int32_t x, int32_t y);
int32_t GAME_CALL g_port_carry(int32_t item, int32_t x, int32_t y) { return item && x && y; }
void GAME_CALL g_port_drop_item(int32_t item, int32_t x, int32_t y);
void GAME_CALL g_port_drop_item(int32_t item, int32_t x, int32_t y) { (void)item, (void)x, (void)y; }
int32_t GAME_CALL g_port_put_item(void);
int32_t GAME_CALL g_port_put_item(void) { return -1; }
void GAME_CALL g_port_leave_item(void);
void GAME_CALL g_port_leave_item(void) {}
void GAME_CALL g_port_quick_items(int32_t turn, int32_t pocket);
void GAME_CALL g_port_quick_items(int32_t turn, int32_t pocket) { (void)turn, (void)pocket; }
void GAME_CALL g_port_no_quick_items(void);
void GAME_CALL g_port_no_quick_items(void) {}
void GAME_CALL g_port_show_struggle(void);
void GAME_CALL g_port_show_struggle(void) {}
void GAME_CALL g_port_show_cheats_key(void);
void GAME_CALL g_port_show_cheats_key(void) {}
int32_t GAME_CALL g_get_session_mode_byte(void);
int32_t GAME_CALL g_get_session_mode_byte(void) { return 0; }
int32_t GAME_CALL g_port_cheat(int32_t what, int32_t which, int32_t count);
int32_t GAME_CALL g_port_cheat(int32_t what, int32_t which, int32_t count) { return what + which + count < 0; }
int32_t GAME_CALL g_port_cheat_enemy(int32_t kind);
int32_t GAME_CALL g_port_cheat_enemy(int32_t kind) { return kind < 0; }
int32_t GAME_CALL g_port_cheat_item(int32_t row);
int32_t GAME_CALL g_port_cheat_item(int32_t row) { return row < 0 ? row : -1; }
uint32_t GAME_CALL g_port_cheat_item_name(void);
uint32_t GAME_CALL g_port_cheat_item_name(void) { return 0; }
int32_t GAME_CALL g_port_cheat_person(int32_t i);
int32_t GAME_CALL g_port_cheat_person(int32_t i) { return i < 0 ? i : -1; }
int32_t GAME_CALL g_port_cheat_room(int32_t i);
int32_t GAME_CALL g_port_cheat_room(int32_t i) { return i < 0 ? i : -1; }
int32_t GAME_CALL g_port_takes_no_back(void);
int32_t GAME_CALL g_port_takes_no_back(void) { return 0; }
int32_t GAME_CALL g_port_can_pause(void);
int32_t GAME_CALL g_port_can_pause(void) { return 0; }
int32_t GAME_CALL g_port_player_heading(void);
int32_t GAME_CALL g_port_player_heading(void) { return -1; }
int32_t GAME_CALL g_port_player_act(void);
int32_t GAME_CALL g_port_player_act(void) { return -1; }
void GAME_CALL g_port_ask_question(void);
void GAME_CALL g_port_ask_question(void) {}
void GAME_CALL g_port_ask_save_question(int32_t message);
void GAME_CALL g_port_ask_save_question(int32_t message) { (void)message; }
int32_t GAME_CALL g_port_option(int32_t which);
int32_t GAME_CALL g_port_option(int32_t which) { return which; }
void GAME_CALL g_port_set_option(int32_t which, int32_t value);
void GAME_CALL g_port_set_option(int32_t which, int32_t value) { (void)which, (void)value; }
uint32_t GAME_CALL g_get_scenario_description_lines(int32_t scenario);
uint32_t GAME_CALL g_get_scenario_description_lines(int32_t scenario) { return (uint32_t)scenario; }
void GAME_CALL g_our_page_sound(int32_t sound);
void GAME_CALL g_our_page_sound(int32_t sound) { (void)sound; }
int32_t GAME_CALL g_port_buttons_for_layout(int32_t wanted);
int32_t GAME_CALL g_port_buttons_for_layout(int32_t wanted) { return wanted; }
void GAME_CALL g_port_drag_item(int32_t item, int32_t part) { (void)item, (void)part; }
int32_t GAME_CALL g_port_refreshes_left(void) { return 2; }
_Noreturn void end_run(void) { exit(9); }
void call_game(uint32_t address, uint32_t a, uint32_t b, uint32_t c) {
    ((void(GAME_CALL *)(uint32_t, uint32_t, uint32_t))game_code_at(address))(a, b, c);
}

static void check(bool right, const char *what) {
    *(right ? &passed : &failed) += 1;
    if (!right)
        printf("FAIL %s\n", what);
}

static void put(uint32_t address, const char *text) { strcpy(game_pointer(address), text); }

static void prints(const char *expected, const char *pattern, const uint64_t *values, size_t count) {
    put(PATTERN, pattern);
    memcpy(game_pointer(VALUES), values, count * 8);
    int32_t length = g_sprintf(TO, PATTERN, VALUES);
    check(strcmp(game_text(TO), expected) == 0 && length == (int32_t)strlen(expected), pattern);
}

static uint64_t decimal(double d) {
    uint64_t bits;
    memcpy(&bits, &d, 8);
    return bits;
}

static void test_text(void) {
    put(TEXT, "netbio");
    prints("netbio00.dat", "%s%02d.dat", (uint64_t[]){TEXT, 0}, 2);
    prints("-5 fffffffb  7|", "%d %x %2d|", (uint64_t[]){(uint64_t)-5, (uint64_t)-5, 7}, 3);
    prints("1.50 100%", "%.2f %d%%", (uint64_t[]){decimal(1.5), 100}, 2);
    put(TEXT + 0x100, "ab");
    prints("[  ab][c]", "[%*s][%c]", (uint64_t[]){4, TEXT + 0x100, 'c'}, 3);
    prints("81985529216486895", "%ld", (uint64_t[]){0x0123456789ABCDEF}, 1);
    put(TEXT + 0x200, "b");
    check(g_strcmp(TEXT, TEXT + 0x200) == 'n' - 'b', "strcmp answers the difference of the bytes");
    strcpy(game_pointer(LIST), "  -42x");
    check(g__strtol_r(0, LIST, LIST + 0x100, 10) == -42 && *(uint32_t *)game_pointer(LIST + 0x100) == LIST + 5, "strtol reads a number and says where it ends");
    strcpy(game_pointer(LIST), "99999999999");
    check(g__strtol_r(0, LIST, 0, 10) == INT32_MAX, "strtol: a number too large for 4 bytes becomes the largest");
    memset(game_pointer(TO), 0x55, 16);
    g_strncpy(TO, TEXT, 8);
    check(memcmp(game_pointer(TO), "netbio\0\0\x55", 9) == 0, "strncpy fills with zeros and no further");
}

static uint32_t interrupts;
static void GAME_CALL count_interrupt(uint32_t channel) { interrupts += channel == 1; }

static void tag(uint32_t at, uint32_t kind, uint32_t size, uint32_t address) {
    memcpy(game_pointer(at), (uint32_t[]){kind << 28 | size, address, 0, 0}, 16);
}

static void test_copier(void) {
    enum { CNT = 1, NEXT = 2, REF = 3, CALL = 5, RET = 6, END = 7 };
    uint32_t channel = g_sceDmaGetChan(1);
    game_set_code(HANDLER, (void *)count_interrupt);
    g_AddDmacHandler(1, HANDLER, 0);
    g_EnableDmac(1);
    tag(LIST, CNT, 2, 0);                       // two pieces here, the next tag after them
    tag(LIST + 0x30, REF, 3, 0x20000);          // three elsewhere, the next tag right after this one
    tag(LIST + 0x40, CALL, 0, LIST + 0x100);
    tag(LIST + 0x50, NEXT, 0, LIST + 0x200);
    tag(LIST + 0x100, RET, 1, 0);
    tag(LIST + 0x200, END, 4, 0);
    uint64_t before = copier_quadwords();
    g_sceDmaSend(channel, LIST);
    check(copier_quadwords() - before == 2 + 3 + 1 + 4, "a list is followed through every kind of tag");
    check(interrupts == 1, "the end of a copy is told once");
}

static void test_semaphores(void) {
    memcpy(game_pointer(TO), (int32_t[]){0, 1, 1, 0, 0, 0}, 24);
    int32_t id = g_CreateSema(TO);
    check(id > 0 && g_WaitSema(id) == id && g_SignalSema(id) == id && g_WaitSema(id) == id, "a semaphore is taken and given back");
}

static void test_movie_picture(void) {
    uint8_t brightness[4 * 2], colour[2][2] = {{5, 6}, {7, 8}};       // 2 by 2 dots in lines of 4
    memcpy(brightness, (uint8_t[]){1, 2, 0, 0, 3, 4, 0, 0}, 8);
    MoviePicture given = {2, 2, {brightness, colour[0], colour[1]}, {4, 2, 2}, 0.5}, got;
    uint64_t first, second;
    check(!movie_picture_get(&got, &first), "no movie picture before the first");
    movie_picture_set(&given);
    memset(brightness, 0, sizeof brightness);
    check(movie_picture_get(&got, &first) && got.strides[0] == 2 && memcmp(got.planes[0], (uint8_t[]){1, 2, 3, 4}, 4) == 0 &&
              got.planes[1][0] == 5 && got.planes[2][0] == 7, "a movie picture is kept as it was given");
    movie_picture_set(&given);
    check(movie_picture_get(&got, &second) && second > first, "a new movie picture has a new number");
    movie_picture_clear();
    check(!movie_picture_get(&got, &second), "a movie that ended leaves no picture");
}

static void test_typed_keys(void) {
    uint32_t *read = game_pointer(TO);          // lights, modifiers, how many, then 2 bytes a key
    typing_key(4, 'A', true, false);
    g_sceUsbKbRead(0, TO);
    check(read[1] == 2 && read[2] == 1 && (read[3] & 0xFFFF) == 4, "a typed letter reaches the game's keyboard");
    g_sceUsbKbRead(0, TO);
    check(read[2] == 0, "and is let go");
}

static bool file_has(const char *path, const char *text) {
    static char all[8192];
    FILE *file = fopen(path, "rb");
    size_t size = file ? fread(all, 1, sizeof all - 1, file) : 0;
    all[size] = '\0';
    if (file)
        fclose(file);
    return strstr(all, text) != NULL;
}

// What docs/CUSTOM.md says of the cheats is what the game says of them.
static void test_cheats_are_written_down(void) {
    static char all[16384];
    FILE *file = fopen("docs/CUSTOM.md", "rb");
    size_t size = file ? fread(all, 1, sizeof all - 1, file) : 0;
    all[size] = '\0';
    if (file)
        fclose(file);
    bool same = true;
    for (int32_t i = 0; i < CHEATS; i++) {
        char row[160];
        snprintf(row, sizeof row, "| %s | %s | `%s` | %s", cheat_group_names[cheat_rows[i].group], cheat_rows[i].name, cheat_rows[i].code, cheat_rows[i].help);
        same &= strstr(all, row) != NULL;
    }
    check(same, "every cheat stands in docs/CUSTOM.md as it is");
}

static void write_file(const char *path, const char *text) {
    FILE *file = fopen(path, "wb");
    fputs(text, file);
    fclose(file);
}

static void test_card(void) {
    char place[] = "/tmp/openoutbreak-card-XXXXXX", card[64], bytes[4] = "";
    CardEntry entry, all[4];
    if (!folder_of_its_own(place)) {
        check(false, "a folder for the card test");
        return;
    }
    snprintf(card, sizeof card, "%s/card", place);
    card_open(card);
    check(!card_is_formatted() && card_write("A/B", "x", 1) == CARD_FAILED, "a card that was never formatted takes nothing");
    check(card_format() == CARD_DONE && card_is_formatted(), "a card is formatted");
    check(card_make_folder("SAVE") == CARD_DONE && card_make_folder("SAVE") == CARD_EXISTS, "a save's folder is made once");
    check(card_write("SAVE/TWO", "new", 3) == CARD_DONE && card_make_file("/SAVE/ONE") == CARD_DONE &&
              card_make_file("SAVE/ONE") == CARD_EXISTS, "files are written and made");
    check(card_look("SAVE/ONE", &entry) == CARD_DONE && entry.size == 0 && card_list("SAVE", all, 4) == 1,
          "a file without bytes is known, but not left in the folder should the program end now");
    check(card_write("SAVE/ONE", "", 0) == CARD_DONE, "until something is written");
    check(card_write("SAVE/TWO", "abc", 3) == CARD_DONE && card_read("SAVE/TWO", bytes, 1, 2) == 2 && memcmp(bytes, "bc", 2) == 0,
          "a file is written over and read from the middle");
    check(card_list("SAVE", all, 4) == 2 && strcmp(all[0].name, "ONE") == 0 && all[1].size == 3, "a folder is listed by name");
    check(card_used_kilobytes() == 4, "room is counted as a card counts it");
    check(card_look("SAVE/NONE", &entry) == CARD_NOT_FOUND && card_read("SAVE/NONE", bytes, 0, 1) == -1, "a file that is not there");
    check(card_format() == CARD_DONE && card_look("SAVE/TWO", &entry) == CARD_DONE, "formatting again loses nothing");
    check(card_write("../outside", "x", 1) == CARD_FAILED && card_remove("SAVE") == CARD_FAILED, "nothing outside the card, and no full folder, is touched");
    check(card_remove("SAVE/ONE") == CARD_DONE && card_remove("SAVE/TWO") == CARD_DONE && card_remove("SAVE") == CARD_DONE &&
              card_look("SAVE", &entry) == CARD_NOT_FOUND, "files and an empty folder are removed");
    rmdir(card);
    rmdir(place);
}

// The other game's saves can be read, and written over once, after a copy of them.
static void test_other_saves(void) {
    enum { ROOM = 128 };
    static const char NAME[] = "BISLPM-65692OB2/BISLPM-65692OB2", ICON[] = "BISLPM-65692OB2/icon.sys";
    char place[] = "/tmp/openoutbreak-other-XXXXXX", own[ROOM], other[ROOM], backups[ROOM], copy[ROOM], bytes[4] = "";
    CardEntry entry;
    if (!folder_of_its_own(place)) {
        check(false, "a folder for the test of the other game's saves");
        return;
    }
    snprintf(own, sizeof own, "%s/file1/saves", place);
    snprintf(other, sizeof other, "%s/file2/saves", place);
    snprintf(backups, sizeof backups, "%s/file2/backups", place);
    snprintf(copy, sizeof copy, "%s/%s", other, NAME);
    folders_make(copy);
    write_file(copy, "old");
    snprintf(copy, sizeof copy, "%s/%s", other, ICON);
    write_file(copy, "sys");
    card_open(own);
    check(card_format() == CARD_DONE && card_look(NAME, &entry) == CARD_DONE && entry.size == 3 && card_read(NAME, bytes, 0, 3) == 3 && memcmp(bytes, "old", 3) == 0,
          "it is found beside this game's and read");
    check(card_write(NAME, "bad", 3) == CARD_FAILED && card_remove(NAME) == CARD_FAILED && card_make_file("BISLPM-65692OB2/more") == CARD_FAILED &&
              card_make_folder("BISLPM-65692NEW") == CARD_FAILED && card_make_folder("BISLPM-65692OB2") == CARD_EXISTS, "nothing of it is changed, removed or added to");
    write_file(backups, "x");
    check(!card_back_up_other() && card_write(NAME, "bad", 3) == CARD_FAILED, "without a copy it is not written over");
    remove(backups);
    check(card_back_up_other() && card_write(ICON, "bad", 3) == CARD_FAILED && card_write(NAME, "bad", 3) == CARD_FAILED, "after a copy only its main file could be");
    sleep(1);                                    // the copies are named by the second
    folder_delete(backups);
    check(card_back_up_other() && card_write(NAME, "long", 4) == CARD_FAILED, "and only as large as it is");
    sleep(1);
    folder_delete(backups);
    check(card_back_up_other() && card_write("/BISLPM-65692OB2/BISLPM-65692OB2", "new", 3) == CARD_DONE &&
              card_write(NAME, "bad", 3) == CARD_FAILED && card_read(NAME, bytes, 0, 3) == 3 && memcmp(bytes, "new", 3) == 0, "after a copy it is written over once");
    check(folder_holds(backups, copy, sizeof copy) == 1 && strlen(copy) + sizeof NAME < sizeof copy && file_has(strcat(strcat(copy, "/"), NAME), "old"),
          "the copy holds what was there before");
    check(folder_delete(place), "the test's folder is gone");
}

// The one file with everything the player sets
static void test_settings(void) {
    const char *path = "build/settings-test.txt";
    remove(path);
    settings_read(path);
    check(file_has(path, "\nlanguage = english\n") && file_has(path, "\nprompts = brackets\n") && file_has(path, "\nlook = clean\n") &&
          !file_has(path, "#!"), "a file that is not there is made, with every setting");
    check(settings.english && settings.prompts == PROMPTS_BRACKETS && picture_settings().edges == EDGES_MSAA_4, "and it sets what there was without it");
    write_file(path, "look = clean\nedges = smaa\nlanguage = japanese\nprompts=keys   # as on my keyboard\n");
    settings_read(path);
    check(!settings.english && settings.prompts == PROMPTS_KEYS && picture_settings().edges == EDGES_SMAA && picture_settings().shape == SHAPE_OF_WINDOW,
          "names of the text and of the picture come from the same file, the later line last");
    write_file(path, "resolution 1280x960\ntextures original\nedges msaa9\nshadows soft\nshape 4:3\nfrom_the_future = 7");
    settings_read(path);
    check(picture_settings().shadows == SHADOWS_SOFT && picture_settings().shape == SHAPE_OF_TV, "a file without the = is still read");
    check(file_has(path, "#! edges can be off, smaa, msaa2, msaa4 or msaa8, not \"msaa9\"\nedges msaa9\n"), "a wrong value stays, with a remark");
    check(file_has(path, "\nfrom_the_future = 7\n") && file_has(path, "\nlanguage = english\n") && !file_has(path, "\nlook"),
          "a name that is not known stays; what the file does not name yet is added, and look does not undo what it has");
    settings_read(path);
    settings_read(path);
    check(file_has(path, "shadows soft\nshape 4:3\n"), "to read it again changes nothing more");
    write_file(path, "Language = JAPANESE\nPROMPTS = Keys\nEdges = SMAA\n");
    settings_read(path);
    check(!settings.english && settings.prompts == PROMPTS_KEYS && picture_settings().edges == EDGES_SMAA, "capitals do not matter");
    check(settings_set("look", "original") && settings_set("language", "english") && settings_set("prompts", "brackets") && !settings_set("look", "neat") &&
          !settings_set("colour", "red"), "for one run, by the same names");
    char value[32];
    write_file(path, "# mine\nlook = clean     # as it was\nshadows = soft\nedges = off\nshadows = sharp\nfrom_the_future = 7");
    settings_read(path);
    settings_keep("shadows", "original");
    settings_value("shadows", value, sizeof value);
    check(strcmp(value, "original") == 0 && picture_settings().shadows == SHADOWS_ORIGINAL, "a setting changed on a page counts at once");
    check(file_has(path, "# mine\nlook = clean     # as it was\nedges = off\n") && file_has(path, "\nfrom_the_future = 7\n") && file_has(path, "\nshadows = original\n") &&
          !file_has(path, "shadows = soft") && !file_has(path, "shadows = sharp"), "and is kept on one line; the rest of the file stays");
    settings_set("look", "clean");
    settings_read(path);
    check(picture_settings().shadows == SHADOWS_ORIGINAL && picture_settings().edges == EDGES_OFF, "it is there after a restart, whatever look stands before it");
    char servers[1510] = "";
    for (size_t used = 0; used + 100 < sizeof servers; used = strlen(servers))         // 16 servers with long names
        snprintf(servers + used, sizeof servers - used, "%s%.28s=%.63s", used ? ";" : "", "A Server With A Long Name...", "a.server.with.a.long.name.as.well.a.server.with.a.long.name.as.w");
    settings_keep("servers", servers);
    settings.servers[0] = '\0';
    settings_read(path);
    check(strcmp(settings.servers, servers) == 0, "a long list of servers is there after a restart");
    settings_set("servers", "none");
    RuleSet hard = rules_normal(), soft = hard, back;
    hard.choice[RULE_ENEMY_HEALTH] = 6, hard.choice[RULE_FRIENDLY_FIRE] = 1, soft.choice[RULE_INFECTION] = 0, hard.choice[RULE_ITEM_SHUFFLE] = 1;
    check(code_from_word("jill99", &hard.code) && !code_from_word("", &soft.code) && !code_from_word("A CODE", &soft.code) && !code_from_word("SEVENTY", &soft.code), "a code is one to six letters and digits");
    check(kept_rules_keep("Hard", &hard) && kept_rules_keep("Soft", &soft) && !kept_rules_keep("a=b", &soft) && !kept_rules_keep("  ", &soft) && !kept_rules_keep("Story", &soft), "sets of rules get names");
    kept_rules_used(&hard);
    settings.rule_sets[0] = settings.custom_rules[0] = '\0';
    kept_rules_count();
    settings_read(path);
    back = kept_rules_last();
    check(kept_rules_count() == READY_RULE_SETS + 2 && kept_rules_find(&soft) == READY_RULE_SETS + 1 && strcmp(kept_rules_name(READY_RULE_SETS), "Hard") == 0 && rules_are_same(&back, &hard), "they and the last ones are there after a restart");
    kept_rules_keep("hard", &soft);
    kept_rules_remove(READY_RULE_SETS + 1);
    check(kept_rules_count() == READY_RULE_SETS + 1 && kept_rules_find(&soft) == READY_RULE_SETS, "a name is there once, and a set can go");
    settings_set("rule_sets", "Odd=100 77 9;Longer Than A Name Can Be=1;None=");
    back = kept_rules_at(kept_rules_count() - 1);
    check(kept_rules_count() == READY_RULE_SETS + 2 && rules_are_normal(&back), "numbers that no row has count as the game's own");
    settings_set("rule_sets", "none");
    remove(path);
}

// Where the English really is
static void test_drawn_places(void) {
    const DrawnPlace asked = {100, 400, 230, 430}, sign = {112, 412, 128, 428}, word = {134, 412, 180, 428};
    DrawnPlace here = {0};
    places_new_step();
    check(!place_find(asked, &here), "nothing was drawn: there is no place");
    place_drawn((DrawnPlace){0, 0, 640, 448}, (DrawnPlace){0, 0, 640, 448});
    place_drawn(sign, (DrawnPlace){60, 410, 126, 430});
    place_drawn(word, word);
    check(!place_find(asked, &here), "a step that is still being drawn does not count");
    places_new_step();
    check(place_find(asked, &here) && here.left == 60 && here.top == 410 && here.right == 180 && here.bottom == 430,
          "a long key's sign and its word are one place, and the background is none");
    place_drawn(word, word);
    place_drawn(word, (DrawnPlace){134, 412, 300, 428});
    places_new_step();
    check(place_find(asked, &here) && here.left == 134 && here.right == 300, "of two things over each other the last one counts");
    places_new_step();
    check(!place_find(asked, &here), "what is no longer drawn has no place");
}

static void broken_list(void) {
    tag(LIST, 3, 1, 0x0F000000);
    g_sceDmaSend(g_sceDmaGetChan(1), LIST);
}
static void endless_list(void) {
    tag(LIST, 2, 0, LIST);
    g_sceDmaSend(g_sceDmaGetChan(1), LIST);
}
static void endless_wait(void) {
    memcpy(game_pointer(TO), (int32_t[]){0, 1, 0, 0, 0, 0}, 24);
    g_WaitSema(g_CreateSema(TO));
}
static void overlapping_copy(void) { g_memcpy(TEXT + 4, TEXT, 64); }
static void no_disc(void) { disc_open("/no/such/disc.iso"); }

static const char *asked;                         // on Windows this program starts anew for each, with its name

static void must_stop(void (*what)(void), const char *name) {
#ifdef _WIN32
    char quoted[256];
    snprintf(quoted, sizeof quoted, "\"%s\"", name);
    if (asked && strcmp(asked, name) == 0) {
        what();
        exit(0);
    }
    if (!asked)
        check(_spawnl(_P_WAIT, _pgmptr, _pgmptr, quoted, NULL) == 1, name);
#else
    fflush(stdout);
    pid_t child = fork();
    if (child == 0) {
        if (!freopen("/dev/null", "w", stderr))
            _exit(2);
        what();
        _exit(0);
    }
    int status = 0;
    waitpid(child, &status, 0);
    check(WIFEXITED(status) && WEXITSTATUS(status) == 1, name);
#endif
}

int main(int count, char **arguments) {
    asked = count > 1 ? arguments[1] : NULL;
    if (!game_memory_start())
        return 2;
    registers_start();
    if (!asked) {
        test_text();
        test_copier();
        test_semaphores();
        test_movie_picture();
        test_typed_keys();
        test_card();
        test_other_saves();
        test_drawn_places();
        test_settings();
    test_cheats_are_written_down();
        test_movie_player(check);
    }
    must_stop(broken_list, "a list that leaves the game's memory stops the program");
    must_stop(endless_list, "a list without an end stops the program");
    must_stop(endless_wait, "a wait that nothing ends stops the program");
    must_stop(overlapping_copy, "a memcpy onto itself stops the program");
    must_stop(no_disc, "a missing disc image stops the program");
    printf("platform: %d passed, %d failed\n", passed, failed);
    return failed != 0;
}
