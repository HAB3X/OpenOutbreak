// Who knocks at an open door and is not known yet. An address that is wrong again and again, with passwords or codes, is not listened to for a while: so nobody
// can try them all. And one address cannot take all the places at the door.
#pragma once

#include <stdbool.h>
#include <stdint.h>

enum { FROM_ONE_ADDRESS = 3 };               // at the door at once: a home's players have one address together
enum { MOST_WRONG = 8, OUT_FOR = 60000 };    // so often within this time (milliseconds), and it is out until so long after the last
enum { MOST_STRANGERS = 64 };
typedef struct Strangers {
    struct { uint32_t host; int32_t wrong; uint64_t last; } list[MOST_STRANGERS];
} Strangers;

bool stranger_is_out(const Strangers *all, uint32_t host);
void stranger_was_wrong(Strangers *all, uint32_t host);
