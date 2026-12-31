#include "voice_signs.h"

#include <stdint.h>

#include "../network/our_room.h"
#include "../platform/port.h"
#include "../platform/voice_chat.h"
#include "parts.h"

// The game has no picture for it, so it is put together from its boxes, as the lock is: a loudspeaker and two waves.
void voice_sign(float x, float y) {
    draw_box((Box){x - 8, y - 2, 4, 5}, GREEN, 1);
    draw_box((Box){x - 4, y - 4, 2, 9}, GREEN, 1);
    draw_box((Box){x - 2, y - 6, 2, 13}, GREEN, 1);
    draw_box((Box){x + 3, y - 2, 2, 5}, GREEN, 0.9f);
    draw_box((Box){x + 7, y - 5, 2, 11}, GREEN, 0.7f);
}

void voice_signs_draw(void) {
    enum { LEFT = 16, BOTTOM = 300, HIGH = 22, INSIDE = 8, SIGN = 24 };
    const Room *room = room_now();
    if (!room || room_state() != ROOM_MATCH)
        return;
    float y = BOTTOM;
    for (int32_t seat = PLAYERS - 1; seat >= 0; seat--) {
        if (!room->players[seat].here || !voice_chat_speaks(seat))
            continue;
        const char *name = room->players[seat].name;
        y -= HIGH + 2;
        draw_box((Box){LEFT, y, 2 * INSIDE + SIGN + words_width(name, &PLAIN_WORDS), HIGH}, 0x080E20, 0.55f);
        voice_sign(LEFT + INSIDE + 8, y + HIGH / 2);
        draw_words(name, LEFT + INSIDE + SIGN, y + HIGH / 2, WORDS_LEFT, &PLAIN_WORDS, LIGHT, 1);
    }
}
