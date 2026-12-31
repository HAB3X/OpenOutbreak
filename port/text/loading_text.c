/* The names of places while a door opens, and the times and places of scenes ("Meanwhile"). The game shows two texts then: English in the middle,
   which the disc has itself, and Japanese down the right edge. In English there is one, from our tables, so that a place has one name everywhere.
   Instead of the disc's texts LoadingText_Show takes these two (port/corrections.tsv). */
#include "common.h"
#include "port/text/lines.h"

enum { MIDDLE_ROOM = 0x40, EDGE_ROOM = 0x80, MAP_ROOM = 0x30 };         /* the game's room for each text */

s32 strlen(const char *text);
char *strcpy(char *to, const char *from);

/* The disc has them with every bit turned round. */
static void turn_round(char *to, const char *from, s32 room) {
    s32 i;

    for (i = 0; i < room - 1 && from[i] != 0 && (u8)from[i] != 0xFF; i++) {
        to[i] = from[i] ^ 0xFF;
    }
    to[i] = '\0';
}

void show_text_in_middle(char *to, const char *on_disc, const char *japanese) {
    char name[EDGE_ROOM];
    char *english;

    turn_round(name, japanese, EDGE_ROOM);
    english = english_line(name);
    if (english != name && strlen(english) < MIDDLE_ROOM) {
        strcpy(to, english);
    } else {
        turn_round(to, on_disc, MIDDLE_ROOM);
    }
}

void show_text_down_edge(char *to, const char *japanese) {
    if (english_shows()) {
        to[0] = '\0';
    } else {
        turn_round(to, japanese, EDGE_ROOM);
    }
}

/* The map's heading, which the game has in MapView.roomName. */
void put_name_in_english(char *name) {
    char *english = english_line(name);

    if (english != name && strlen(english) < MAP_ROOM) {
        strcpy(name, english);
    }
}
