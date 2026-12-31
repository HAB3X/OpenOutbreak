#include "frames.h"

#include <stdio.h>
#include <string.h>

int32_t frame_size(const uint8_t *bytes, int32_t count) {
    if (count < 1)
        return 0;
    if (bytes[0] < 2 || bytes[0] > FRAME_MOST || bytes[0] == SERVER_FRAME)
        return -1;
    return bytes[0] <= count ? bytes[0] : 0;
}

bool frame_is_sound(const uint8_t *frame, int32_t size, int32_t sender) {
    enum { PING_SIZE = 7, PING_ROUNDS = 8, SMALLEST_DATA = 4 };
    if (size < 2 || size != frame[0] || (frame[1] & 0x0F) != sender)
        return false;
    switch (frame[1] & 0xF0) {
    case FRAME_PING:
        return size == PING_SIZE && frame[2] < PING_ROUNDS;
    case FRAME_PONG:
        return size == PING_SIZE + 1 && frame[2] < MOST_PLAYERS && frame[3] < PING_ROUNDS;
    case FRAME_DATA:
    case FRAME_PIECE:
        return size >= SMALLEST_DATA && size != SERVER_FRAME;
    case FRAME_DATA_PADDED:
    case FRAME_PIECE_PADDED:
        return size == SERVER_FRAME + 1;
    case FRAME_STEP:
        return size == 3 && frame[2] <= 4;
    case FRAME_STILL_HERE:
        return size == 2;
    }
    return false;
}

enum { WHO_ARE_YOU = 0x1031, FROM_SERVER = 0x28, FROM_PLAYER = 0x82, A_QUESTION = 1, AN_ANSWER = 2, SENT_DIGITS = 10, HALF = 100000 };

static void write_heading(uint8_t out[SERVER_HEAD], uint8_t from, uint8_t what, uint16_t length, uint16_t number) {
    const uint8_t heading[SERVER_HEAD] = {from, what, WHO_ARE_YOU >> 8, WHO_ARE_YOU & 0xFF, (uint8_t)(length >> 8), (uint8_t)length,
                                          (uint8_t)(number >> 8), (uint8_t)number, 0, 0xFF, 0xFF, 0xFF};
    memcpy(out, heading, SERVER_HEAD);
}

void write_question(uint8_t out[QUESTION_SIZE], uint16_t number) { write_heading(out, FROM_SERVER, A_QUESTION, 0, number); }

bool read_question(const uint8_t in[QUESTION_SIZE], uint16_t *number) {
    uint8_t expected[QUESTION_SIZE];
    *number = (uint16_t)(in[6] << 8 | in[7]);
    write_question(expected, *number);
    return memcmp(in, expected, 6) == 0;
}

static int32_t digits(const char *text, int count) {
    int32_t value = 0;
    for (int i = 0; i < count; i++) {
        if (text[i] < '0' || text[i] > '9')
            return -1;
        value = value * 10 + text[i] - '0';
    }
    return value;
}

void write_answer(uint8_t out[ANSWER_SIZE], uint16_t number, const char code[CODE_DIGITS + 1]) {
    char shifted[SENT_DIGITS + 1];
    write_heading(out, FROM_PLAYER, AN_ANSWER, SENT_DIGITS, number);
    snprintf(shifted, sizeof shifted, "%05d%05d", (digits(code, 4) + number) % HALF, (digits(code + 4, 4) + number) % HALF);
    memcpy(out + SERVER_HEAD, shifted, SENT_DIGITS);
}

bool read_answer(const uint8_t in[ANSWER_SIZE], uint16_t number, char code[CODE_DIGITS + 1]) {
    uint8_t heading[SERVER_HEAD];
    write_heading(heading, FROM_PLAYER, AN_ANSWER, SENT_DIGITS, number);
    int32_t first = digits((const char *)in + SERVER_HEAD, 5), second = digits((const char *)in + SERVER_HEAD + 5, 5);
    if (memcmp(in, heading, 8) != 0 || first < 0 || second < 0)
        return false;
    first = (first - number % HALF + HALF) % HALF;
    second = (second - number % HALF + HALF) % HALF;
    if (first > 9999 || second > 9999)
        return false;
    snprintf(code, CODE_DIGITS + 1, "%04d%04d", first, second);
    return true;
}
