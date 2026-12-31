// What a host and his guests say to each other before the match: small messages of one length each. A size, a kind, then what the kind says. Whatever
// comes in is looked at here, before anybody uses it: letters, numbers, places in lists.
#pragma once

#include "../sound/voice_coder.h"
#include "frames.h"
#include "room_facts.h"

enum { ROOM_WORD_MOST = 250, NAME_ROOM = 20, PASSWORD_ROOM = 20, CHAT_ROOM = 80 };
typedef enum { WORD_HELLO = 1, WORD_READY, WORD_SURVIVOR, WORD_CHAT, WORD_HERE,                 // from a guest
               WORD_VOICE,                                                                       // from both
               WORD_WELCOME = 16, WORD_REFUSED, WORD_ROOM, WORD_SAID, WORD_ARE_YOU_THERE, WORD_START } WordKind;
typedef enum RoomReason { NO_REASON, ROOM_IS_FULL, WRONG_PASSWORD, CONNECTION_LOST, REMOVED, OTHER_VERSION, ROOM_CLOSED, OTHER_GAME, REASONS } RoomReason;

typedef struct RoomWord {
    WordKind kind;
    char name[NAME_ROOM], password[PASSWORD_ROOM];     // HELLO
    uint32_t visitor;                                  // HELLO: a number his program made up when it began; only the host sees it
    int32_t game;                                      // HELLO: which of the two he plays
    int32_t number;                                    // READY 0 or 1; SURVIVOR; WELCOME: the guest's seat; REFUSED: why; SAID: whose words; VOICE: whose voice, which only the host knows for sure
    char text[CHAT_ROOM];                              // CHAT, SAID
    uint8_t voice[VOICE_PACKET];                       // VOICE
    Room room;                                         // ROOM, and what a host answers to a finder
    struct { uint16_t door; char code[CODE_DIGITS + 1]; int32_t me, players; uint8_t rules[RULES_PACKED]; uint8_t seats[PLAYERS]; } start;      // START; `seats`: where each player of the match sits in the room, by his number
} RoomWord;

int32_t room_word_write(const RoomWord *word, uint8_t *to);                    // answers how long it is
// How long the first message in `bytes` is; 0 while it is not whole; -1 when it cannot be one.
int32_t room_word_size(const uint8_t *bytes, int32_t count);
bool room_word_read(const uint8_t *bytes, int32_t size, RoomWord *word);
void copy_plain(char *to, const char *from, int32_t room);                     // letters the game can draw, and always an end
