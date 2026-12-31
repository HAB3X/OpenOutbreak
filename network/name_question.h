// The question "where is this name?", as computers ask it of a name server (DNS): one message there, one back. This file only writes and reads the messages;
// server_place.c sends them. What comes back is a stranger's: it is read with care, and counts only when it answers this very question.
#pragma once

#include <stdbool.h>
#include <stdint.h>

enum { QUESTION_ROOM = 512, NAME_MOST = 253 };       // the longest message of this kind, and the longest name
typedef enum { NAME_NOT_OURS, NAME_UNKNOWN, NAME_FOUND } NameAnswer;         // NOT_OURS: broken, or the answer to something else

int32_t name_question_write(uint8_t to[QUESTION_ROOM], uint16_t number, const char *name);         // its size; 0 when that is no name
NameAnswer name_answer_read(const uint8_t *bytes, int32_t size, uint16_t number, const char *name, uint32_t *host);
