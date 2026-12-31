/* A suspended game with more than three people. The disc's save has room for three records of a person. Those of the others go into a stretch of the same file
   that both games leave empty, so a save stays one file and the original can still read it. */
#include "common.h"
#include "ver.h"
#include "port/play/more_players.h"

enum { OF_THE_DISC = 3, OURS = 5, RECORD = 0x10C, MARK = 0x4550384F, COUNT_AT = 0xB };        /* RECORD: SavedPlayer in scores_stats_and_restore.c */
enum { EMPTY_AT = VER(0x18000, 0x7820) };

typedef struct MorePeople { u32 mark; u8 people[OURS][RECORD]; } MorePeople;
static MorePeople more;
extern u8 gSuspendedGame[];

/* The record of person i; `first` is the disc's first. */
void *suspended_person(void *first, int i) {
    return i < OF_THE_DISC ? (u8 *)first + i * RECORD : more.people[i - OF_THE_DISC];
}

static void write_more(u8 *section) {
    more.mark = MARK;
    memcpy(section + EMPTY_AT, &more, sizeof more);
}

/* A save without ours, from before, goes on with the three it knows. */
static void read_more(const u8 *section) {
    memcpy(&more, section + EMPTY_AT, sizeof more);
    if (more.mark != MARK && gSuspendedGame[COUNT_AT] > OF_THE_DISC) {
        gSuspendedGame[COUNT_AT] = OF_THE_DISC;
    }
}

#ifdef VERSION_F2
void game_store_save_sections_to_block(char *base);
void game_load_save_sections_from_block(char *base);

void store_save_sections_to_block(char *base) {
    game_store_save_sections_to_block(base);
    write_more((u8 *)base);
}

void load_save_sections_from_block(char *base) {
    game_load_save_sections_from_block(base);
    read_more((u8 *)base);
}
#else
void game_write_suspended_game_to_save(u8 *head, u8 *b);
void game_read_suspended_game_from_save(u8 *b);

void write_suspended_game_to_save(u8 *head, u8 *b) {
    game_write_suspended_game_to_save(head, b);
    write_more(b);
}

void read_suspended_game_from_save(u8 *b) {
    game_read_suspended_game_from_save(b);
    read_more(b);
}
#endif
