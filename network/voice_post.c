#include "voice_post.h"

#include <string.h>

enum { WHOLE = 1000 };

bool voice_may_come(VoicePost *post, int32_t seat, uint64_t now) {
    uint64_t gone = now - post->from[seat].since;
    int32_t *credit = &post->from[seat].credit;
    post->from[seat].since = now;
    *credit = gone >= WHOLE ? VOICES_AT_ONCE * WHOLE : *credit + (int32_t)gone * VOICES_A_SECOND;
    if (*credit > VOICES_AT_ONCE * WHOLE)
        *credit = VOICES_AT_ONCE * WHOLE;
    if (*credit < WHOLE)
        return false;
    *credit -= WHOLE;
    return true;
}

void voice_put(VoicePost *post, int32_t seat, const uint8_t packet[VOICE_PACKET]) {
    if (post->count == VOICES_WAITING) {             // nobody takes them: the oldest is worth the least
        post->first = (post->first + 1) % VOICES_WAITING;
        post->count--;
    }
    int32_t last = (post->first + post->count++) % VOICES_WAITING;
    post->waiting[last].seat = (uint8_t)seat;
    memcpy(post->waiting[last].packet, packet, VOICE_PACKET);
}

bool voice_next(VoicePost *post, int32_t *seat, uint8_t packet[VOICE_PACKET]) {
    if (!post->count)
        return false;
    *seat = post->waiting[post->first].seat;
    memcpy(packet, post->waiting[post->first].packet, VOICE_PACKET);
    post->first = (post->first + 1) % VOICES_WAITING;
    post->count--;
    return true;
}
