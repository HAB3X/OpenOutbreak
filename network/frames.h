// The packets of a match, as the Japanese programs send them: one byte with the length of the whole, one with its kind (high half) and the number of the
// player who sent it (low half), then what it carries. docs/ONLINE.md
#pragma once

#include <stdbool.h>
#include <stdint.h>

enum { MOST_PLAYERS = 4, FRAME_MOST = 200 };
enum {
    FRAME_PING = 0x20,           // the number of a round and the sender's clock
    FRAME_PONG = 0x30,           // the answer: whose ping it was, then the ping
    FRAME_DATA = 0x40,           // a record of the game, or the last piece of one
    FRAME_PIECE = 0x50,          // a piece of a record that goes on
    FRAME_DATA_PADDED = 0x70,    // the same two with one byte too many: 40 bytes would look like a packet of the server's
    FRAME_PIECE_PADDED = 0x80,
    FRAME_STEP = 0x90,           // "I am here", "I have seen you" while a match starts
    FRAME_STILL_HERE = 0xF0,
};
enum { SERVER_FRAME = 0x28, SERVER_HEAD = 12 };     // what a server's own packets begin with, and the size of their heading

// How long the packet is that begins here: 0 when more has to come first, -1 when this can never become one.
int32_t frame_size(const uint8_t *bytes, int32_t count);
// Whether a whole packet is what player `sender` may say: its kind is known, its length is right for the kind and it is from him.
bool frame_is_sound(const uint8_t *frame, int32_t size, int32_t sender);

// A server's question at the start of a match, "who are you?", and the answer with a player's eight-digit code. The digits are shifted by
// the question's number, as the console does.
enum { QUESTION_SIZE = 12, ANSWER_SIZE = 22, CODE_DIGITS = 8 };
void write_question(uint8_t out[QUESTION_SIZE], uint16_t number);
bool read_question(const uint8_t in[QUESTION_SIZE], uint16_t *number);
void write_answer(uint8_t out[ANSWER_SIZE], uint16_t number, const char code[CODE_DIGITS + 1]);
bool read_answer(const uint8_t in[ANSWER_SIZE], uint16_t number, char code[CODE_DIGITS + 1]);
