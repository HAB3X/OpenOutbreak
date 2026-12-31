#include "lobby_words.h"

#include <stdio.h>
#include <string.h>

enum { FROM_LOBBY = 0x18, FROM_GAME_SERVER = 0x28, FROM_PLAYER = 0x81, REFUSED = 0xFF };

int32_t lobby_head_read(const uint8_t *b, int32_t count, LobbyHead *head) {
    if (count < LOBBY_HEAD)
        return 0;
    *head = (LobbyHead){(LobbyWay)b[1], (uint16_t)(b[2] << 8 | b[3]), (uint16_t)(b[4] << 8 | b[5]), (uint16_t)(b[6] << 8 | b[7]), b[8] == REFUSED};
    if ((b[0] != FROM_LOBBY && b[0] != FROM_GAME_SERVER) || (b[1] != LOBBY_ASKS && b[1] != LOBBY_ANSWERS && b[1] != LOBBY_TELLS) || head->size > LOBBY_MOST - LOBBY_HEAD)
        return -1;
    return count >= LOBBY_HEAD + head->size ? LOBBY_HEAD + head->size : 0;
}

static const uint8_t *take(Reading *from, int32_t size) {
    if (from->short_of || from->end - from->at < size) {
        from->short_of = true;
        return NULL;
    }
    from->at += size;
    return from->at - size;
}

uint32_t read_number(Reading *from, int32_t bytes) {
    const uint8_t *b = take(from, bytes);
    uint32_t value = 0;
    for (int32_t i = 0; b && i < bytes; i++)
        value = value << 8 | b[i];
    return value;
}

void read_words(Reading *from, char *text, int32_t room) {
    int32_t size = (int32_t)read_number(from, 2), kept = 0;
    const uint8_t *b = take(from, size);
    for (; b && kept < size && kept < room - 1 && b[kept]; kept++)
        text[kept] = b[kept] >= ' ' && b[kept] <= '~' ? (char)b[kept] : '?';
    text[kept] = '\0';
}

void read_past(Reading *from) { take(from, (int32_t)read_number(from, 2)); }

void write_begin(Writing *to, LobbyWay way, uint16_t command, uint16_t number, uint16_t seed) {
    memset(to, 0, sizeof *to);
    to->number = number;
    to->seed = seed;
    const uint8_t head[LOBBY_HEAD] = {FROM_PLAYER, (uint8_t)way, (uint8_t)(command >> 8), (uint8_t)command, 0, 0, (uint8_t)(number >> 8), (uint8_t)number, 0, 0xFF, 0xFF, 0xFF};
    memcpy(to->bytes, head, sizeof head);
    to->size = LOBBY_HEAD;
}

void write_number(Writing *to, uint32_t value, int32_t bytes) {
    for (int32_t i = bytes - 1; i >= 0 && to->size < (int32_t)sizeof to->bytes; i--)
        to->bytes[to->size++] = (uint8_t)(value >> (8 * i));
}

// Each byte is changed by a letter of a fixed word and by a number that goes up; the plain bytes' sum goes along, for the server to check (lbs_encode_ex).
void write_scrambled(Writing *to, const void *text, int32_t size) {
    static const char word[] = "LOCKROCK";
    const uint8_t *plain = text;
    uint32_t sum = 0;
    if (size > (int32_t)sizeof to->bytes - to->size - 4)
        size = (int32_t)sizeof to->bytes - to->size - 4;
    for (int32_t i = 0; i < size; i++)
        sum += plain[i];
    write_number(to, (uint32_t)size + 2, 2);
    write_number(to, sum & 0x7FFF, 2);
    for (int32_t i = 0; i < size; i++)
        to->bytes[to->size++] = (uint8_t)(plain[i] ^ word[i & 7] ^ (uint8_t)(to->seed + (to->number & 0xFF) + i));
}

void write_session(Writing *to, const char *digits) {
    unsigned first = 0, second = 0;
    char ten[11];
    sscanf(digits, "%4u%4u", &first, &second);
    snprintf(ten, sizeof ten, "%05u%05u", (first + to->number) % 100000, (second + to->number) % 100000);
    for (int32_t i = 0; i < 10; i++)
        write_number(to, (uint8_t)ten[i], 1);
}

void write_refusal(Writing *to) { to->bytes[8] = REFUSED; }

void write_end(Writing *to) {
    int32_t size = to->size - LOBBY_HEAD;
    to->bytes[4] = (uint8_t)(size >> 8);
    to->bytes[5] = (uint8_t)size;
}
