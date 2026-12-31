// How a Japanese server's lobby speaks: a heading of 12 bytes, then numbers with the high byte first and texts with their length before them. Texts to the
// server are scrambled, texts from it are not. What comes in is only read through a Reading, which never goes past the message's end.
#pragma once

#include <stdbool.h>
#include <stdint.h>

enum { LOBBY_HEAD = 12, LOBBY_MOST = 4096, SESSION_DIGITS = 8 };
typedef enum { LOBBY_ASKS = 1, LOBBY_ANSWERS = 2, LOBBY_TELLS = 16 } LobbyWay;

typedef struct LobbyHead {
    LobbyWay way;
    uint16_t command, size, number;          // of the message; an answer has the number of its question
    bool refused;
} LobbyHead;
// -1: this is no lobby's message; 0: not whole yet; else how long it is, with its heading.
int32_t lobby_head_read(const uint8_t *bytes, int32_t count, LobbyHead *head);

typedef struct Reading {
    const uint8_t *at, *end;
    bool short_of;                           // something was asked for that is not there; everything read since is 0 or ""
} Reading;
uint32_t read_number(Reading *from, int32_t bytes);
void read_words(Reading *from, char *text, int32_t room);        // plain letters only; others become ?
void read_past(Reading *from);               // a text or record that nobody wants

typedef struct Writing {
    uint8_t bytes[LOBBY_HEAD + 512];
    int32_t size;
    uint16_t number, seed;                   // both scramble the texts; the server gives the seed
} Writing;
void write_begin(Writing *to, LobbyWay way, uint16_t command, uint16_t number, uint16_t seed);
void write_number(Writing *to, uint32_t value, int32_t bytes);
void write_scrambled(Writing *to, const void *text, int32_t size);
void write_session(Writing *to, const char *digits);             // the eight digits of the login, as ten that change with each message
void write_refusal(Writing *to);              // the answer is that there is none
void write_end(Writing *to);
