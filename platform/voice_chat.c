#include "voice_chat.h"

#include <math.h>
#include <string.h>

#include "../network/match.h"
#include "../network/our_room.h"
#include "microphone.h"
#include "port.h"
#include "sound_output.h"
#include "voice_settings.h"

static bool is_on;
static bool talking;                         // the last packet of the player's own went out a moment ago
static uint64_t said;

// ---- What the player says -----------------------------------------------------------------------------------------------------------------------------------------

static void say(bool talks) {
    enum { SOME = 1024 };
    static VoiceCoder coder;
    static uint8_t number;
    static int16_t words[VOICE_SAMPLES];
    static int32_t count;
    int16_t heard[SOME];
    if (!microphone_open())
        return;
    for (int32_t some; (some = microphone_take(heard, SOME)) > 0;)
        for (int32_t i = 0; i < some; i++) {
            if (!talks) {                    // heard here and thrown away here
                count = 0;
                break;
            }
            words[count++] = heard[i];
            if (count < VOICE_SAMPLES)
                continue;
            uint8_t packet[VOICE_PACKET];
            count = 0;
            voice_encode(&coder, ++number, words, packet);
            room_speak(packet);
            said = network_milliseconds();
            sound_note("voice says %u at %llu", number, (unsigned long long)said);
        }
}

// ---- What the others say ------------------------------------------------------------------------------------------------------------------------------------------

typedef struct Place {
    float volume, away;
    Direction from;
} Place;
static Place places[PLAYERS];                // by seat

static float by_distance(float away) {
    static const float NEAR = 300, FAR = 2000, LEAST = 0.15f;        // the game's units are about a centimetre
    float part = (away - NEAR) / (FAR - NEAR);
    return part <= 0 ? 1 : part >= 1 ? LEAST : 1 - part * (1 - LEAST);
}

// The game's side says where each player of the match stands (port/play/voice_places.c): in the room of ours or not, how far, and which way the camera sees him.
void GAME_CALL g_voice_is_at(int32_t number, int32_t is_here, float away, float right, float ahead);
void GAME_CALL g_voice_is_at(int32_t number, int32_t is_here, float away, float right, float ahead) {
    static const float DEGREES = 57.2957795f, AT_THE_EAR = 30;
    float angle = atan2f(right, ahead) * DEGREES;
    places[room_seat_of(number)] = (Place){is_here ? by_distance(away) : 0, away, {is_here && away > AT_THE_EAR, angle < 0 ? angle + 360 : angle}};
}
void GAME_CALL g_port_tell_voice_places(void);

static void find_places(void) {
    for (int32_t seat = 0; seat < PLAYERS; seat++)
        places[seat] = (Place){.volume = 1};
    if (voice_chat_by_distance() && room_state() == ROOM_MATCH && match_is_on())
        g_port_tell_voice_places();
}

static void hear(void) {
    Mixer *m = sound_mixer();
    uint8_t packet[VOICE_PACKET];
    const Room *room = room_now();
    find_places();
    for (int32_t seat; room_heard(&seat, packet);) {
        sound_note("voice hears %d %u at %llu, loud %.2f, from %.0f, away %.0f", (int)seat, voice_number(packet), (unsigned long long)network_milliseconds(), places[seat].volume,
                   places[seat].from.placed ? places[seat].from.angle : 0, places[seat].away);
        pthread_mutex_lock(&m->lock);
        talker_take(&m->talkers[seat], packet, m->made);
        pthread_mutex_unlock(&m->lock);
    }
    pthread_mutex_lock(&m->lock);
    for (int32_t seat = 0; seat < PLAYERS; seat++) {
        Talker *t = &m->talkers[seat];
        if (!room->players[seat].here)
            memset(t, 0, sizeof *t);
        t->volume = room->players[seat].muted ? 0 : places[seat].volume * voice_chat_volume();
        t->from = places[seat].from;
    }
    pthread_mutex_unlock(&m->lock);
}

// ---- Both ---------------------------------------------------------------------------------------------------------------------------------------------------------

void voice_chat_end(void) {
    if (!is_on)
        return;
    is_on = talking = false;
    microphone_close();
    Mixer *m = sound_mixer();
    pthread_mutex_lock(&m->lock);
    memset(m->talkers, 0, sizeof m->talkers);
    pthread_mutex_unlock(&m->lock);
}

void voice_chat_step(bool talks) {
    enum { STAYS = 250 };
    const Room *room = room_now();
    if (!voice_chat_wanted() || !room || !room->voices) {
        uint8_t unheard[VOICE_PACKET];
        for (int32_t seat; room_heard(&seat, unheard);)
            continue;
        voice_chat_end();
        return;
    }
    is_on = true;
    say(talks);
    hear();
    talking = said && !network_is_past(said, STAYS);
}

bool voice_chat_speaks(int32_t seat) {
    if (!is_on || seat < 0 || seat >= PLAYERS)
        return false;
    if (seat == room_my_seat())
        return talking;
    Mixer *m = sound_mixer();
    pthread_mutex_lock(&m->lock);
    bool speaks = m->talkers[seat].volume > 0 && talker_is_heard(&m->talkers[seat], m->made);
    pthread_mutex_unlock(&m->lock);
    return speaks;
}
