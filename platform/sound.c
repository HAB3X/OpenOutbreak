// The game's sound driver ran on the PS2's second processor; the game sends it lists of requests and asks it questions. Here the
// requests go to our own driver (sound/driver.c).
#include "port.h"
#include "sound_output.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

// Sony's record of a connection to a program on the second processor
typedef struct Connection {
    uint32_t packet, number, semaphore, mode, command, buffer, copy, when_done, done_value, server;
} Connection;
enum { ANY_SERVER = 0x00100000, DRIVER_SEND = 0, DRIVER_GET = 1 };
static const uint32_t OUTPUT_MODE = 0x10, BANKS_ON_THEIR_WAY = 0x8000000C;

int32_t GAME_CALL g_sceSifBindRpc(uint32_t connection, uint32_t number, uint32_t mode) {
    (void)mode;
    if (number != DRIVER_SEND && number != DRIVER_GET)
        stop_program("the game connects to program %08X on the second processor, which the port does not know", number);
    Connection *c = game_pointer(connection);
    c->number = number;
    c->server = ANY_SERVER;     // not 0: the driver is up
    return 0;
}

// ---- The requests ---------------------------------------------------------------------------------------------------------------------

enum {
    PLAY = 0x00, STOP = 0x08, CHANGE = 0x09, LAST_CHANGE = 0x0F,           // the low three bits say what is given: volume, pan, bend
    ALL_VOLUME = 0x29, STOP_ALL = 0x40, MUTE = 0x41, STEREO = 0x42, ECHO = 0x44, EMPTY_PLACE = 0x4A, PLACE_VOLUME = 0x4C, LOAD = 0x4D,
    END = 0xFF,
};

// ---- Where sounds come from ----------------------------------------------------------------------------------------------------------------

// The game tells the place first (port/play/sound_places.c) and then plays or moves the sound; its request for that arrives here at the end of the step.
enum { SOUNDS_OF_A_BANK = 128 };
static Direction heard_from, of_sound[SYNTH_BANKS][SOUNDS_OF_A_BANK];

void GAME_CALL g_sound_heard_from(int32_t placed, float right, float ahead);
void GAME_CALL g_sound_heard_from(int32_t placed, float right, float ahead) {
    static const float DEGREES = 57.2957795f;
    float angle = atan2f(right, ahead) * DEGREES;
    heard_from = (Direction){placed, angle < 0 ? angle + 360 : angle};
}

// `sound`: the bank in the third byte, its sound in the second
void GAME_CALL g_sound_is_there(uint32_t sound);
void GAME_CALL g_sound_is_there(uint32_t sound) {
    uint32_t bank = sound >> 16 & 0x7F;
    if (heard_from.placed && sound_mixer()->driver.synth.speakers != PLAIN_STEREO)
        sound_note("place %u %u %.0f", bank, sound >> 8 & 0x7F, heard_from.angle);
    if (bank < SYNTH_BANKS)
        of_sound[bank][sound >> 8 & 0x7F] = heard_from;
}

// Music goes by no place, and a movie's sound track neither.
void GAME_CALL g_stream_is_there(int32_t stream);
void GAME_CALL g_stream_is_there(int32_t stream) {
    Mixer *m = sound_mixer();
    pthread_mutex_lock(&m->lock);
    if (m->stream_group[stream] == GROUP_SCENES || m->stream_group[stream] == GROUP_SPEECH)
        m->streams[stream].from = heard_from;
    pthread_mutex_unlock(&m->lock);
}

typedef struct Requests {
    const uint8_t *at, *end;
} Requests;

static int next(Requests *r) {
    if (r->at == r->end)
        stop_program("a list of sound requests ends in the middle of one");
    return *r->at++;
}
static int next16(Requests *r) {
    int high = next(r);
    return high << 8 | next(r);
}

static int next_place(Requests *r) {
    int place = next(r);
    if (place >= SYNTH_BANKS)
        stop_program("the sound driver is asked for place %d, and has %d", place, SYNTH_BANKS);
    return place;
}

static void sound_request(Driver *driver, int request, Requests *r) {
    int bank = next(r), sound = next(r), id = next(r);
    SoundName name = {(uint8_t)(bank & 0x7F), (uint8_t)(sound & 0x7F), (uint8_t)(id & 0x7F), bank >> 7, sound >> 7, id >> 7};
    bool plays = request < STOP;
    SoundLook look = plays ? (SoundLook){0x7F, PAN_MIDDLE, BEND_MIDDLE, 0, {0}} : (SoundLook){-1, -1, -1, -1, {0}};
    if (name.bank < SYNTH_BANKS)
        look.from = of_sound[name.bank][name.sound];
    if (request & 1)
        look.volume = next(r);
    if (request & 2)
        look.pan = next(r);
    if (request & 4)
        look.bend = next16(r);
    look.program = next(r);                 // the game sends one byte more with every kind; only a new sound uses it
    if (plays)
        driver_play(driver, name, look);
    else if (request == STOP)
        driver_stop(driver, name);
    else
        driver_change(driver, name, look);
}

// A part of a bank in the game's memory: its address in steps of 16 bytes with the size's top bits in the place of the last 4, then the
// rest of the size, in the same steps.
static BankPart next_part(Requests *r) {
    uint32_t address = (uint32_t)next16(r) << 16;
    address |= (uint32_t)next16(r);
    uint32_t size = (address & 15) << 20 | (uint32_t)next16(r) << 4;
    address &= ~15u;
    if (!game_memory_has(address, size))
        stop_program("a sound bank at %08X, %u bytes, is not in the game's memory", address, size);
    return (BankPart){game_pointer(address), size};
}

// Bank 12 has the room's enemies, or on a menu that menu's own sounds. The program that plays rooms tells the two apart.
static SoundGroup group_of(int bank) {
    static const SoundGroup groups[SYNTH_BANKS] = {
        GROUP_MENUS, GROUP_EFFECTS, GROUP_EFFECTS, GROUP_EFFECTS, GROUP_VOICES, GROUP_VOICES, GROUP_VOICES, GROUP_VOICES,
        GROUP_WEAPONS, GROUP_WEAPONS, GROUP_WEAPONS, GROUP_WEAPONS, GROUP_ENEMIES, GROUP_VOICES,
        [16] = GROUP_VOICES, GROUP_VOICES, GROUP_VOICES, GROUP_VOICES, GROUP_WEAPONS, GROUP_WEAPONS, GROUP_WEAPONS, GROUP_WEAPONS,    // the fifth person and on
    };
    return bank == 12 && !program_is_loaded("game") ? GROUP_MENUS : groups[bank];
}

static void load_bank(Mixer *m, Requests *r) {
    int place = next16(r);
    BankPart header = next_part(r), samples = next_part(r), sounds = next_part(r);
    if (place >= SYNTH_BANKS)
        stop_program("a sound bank is loaded to place %d, and there are %d", place, SYNTH_BANKS);
    Bank bank;
    const char *why = bank_open(&bank, header, samples, sounds);
    if (why)
        log_line("sound bank %d is silent: %s", place, why);
    pthread_mutex_lock(&m->lock);
    driver_set_bank(&m->driver, place, bank);
    m->driver.synth.bank_group[place] = group_of(place);
    pthread_mutex_unlock(&m->lock);
}

// The echoes of nine kinds of rooms are tables of the PS2's sound library, which is on the player's disc among the game's drivers: for each
// kind 2 unused numbers and then the chip's 32. The first kind starts with 0x7D, 0x5B.
static bool find_room(int kind, int16_t settings[REVERB_SETTINGS]) {
    enum { KINDS = 9, NUMBERS = REVERB_SETTINGS + 2, TABLE = KINDS * NUMBERS * 2 };
    static const uint8_t first[] = {0, 0, 0, 0, 0x7D, 0, 0x5B, 0};
    DiscFile file;
    if (!disc_find(game_drivers_file, &file))
        return false;
    uint32_t sectors = (file.size + SECTOR - 1) / SECTOR;
    uint8_t *drivers = malloc((size_t)sectors * SECTOR);
    if (!drivers)
        stop_program("no memory for the game's drivers");
    disc_read(file.sector, sectors, drivers);
    bool found = false;
    for (uint32_t at = 0; !found && at + TABLE <= file.size; at += 4)
        if (memcmp(drivers + at, first, sizeof first) == 0) {
            memcpy(settings, drivers + at + (uint32_t)(kind - 1) * NUMBERS * 2 + 4, REVERB_SETTINGS * 2);
            found = true;
        }
    free(drivers);
    return found;
}

static void set_echo(Mixer *m, Requests *r) {
    enum { SECOND_HALF = 0x80, KIND = 0x3F, KINDS = 9, BY_DELAY_1 = 7, BY_DELAY_2 = 8 };
    static int kind_now;
    int which = next(r), depth = next16(r), delay = next(r), feedback = next(r), kind = which & KIND;
    // The game only ever wants the echo on the second half of the voices. Two kinds of rooms go by the delay and the feedback it sends;
    // it uses neither, and for the others the numbers count for nothing.
    if (!(which & SECOND_HALF) || kind == BY_DELAY_1 || kind == BY_DELAY_2 || kind > KINDS)
        stop_program("the sound driver is asked for echo %02X with delay %d and feedback %d, which is not written", which, delay, feedback);
    int16_t room[REVERB_SETTINGS] = {0};
    bool new_room = kind != kind_now && kind != 0;
    if (new_room && !find_room(kind, room)) {
        log_line("sounds have no echo: the disc has no table of rooms");
        return;
    }
    pthread_mutex_lock(&m->lock);
    if (new_room && !reverb_set_room(&m->driver.synth.reverb, room))
        stop_program("no memory for the echo");
    m->driver.synth.reverb.gain = kind ? (float)(int16_t)depth / 32768.0f : 0;
    pthread_mutex_unlock(&m->lock);
    if (new_room)
        kind_now = kind;
}

static void take_request(Mixer *m, int request, Requests *r) {
    if (request == LOAD) {
        load_bank(m, r);
        return;
    }
    if (request == ECHO) {
        set_echo(m, r);
        return;
    }
    pthread_mutex_lock(&m->lock);
    Driver *driver = &m->driver;
    if (request >= PLAY && request <= LAST_CHANGE) {
        sound_request(driver, request, r);
    } else if (request == STOP_ALL) {
        for (int bank = 0; bank < SYNTH_BANKS; bank++)
            driver_stop_bank(driver, bank);
    } else if (request == EMPTY_PLACE) {
        driver_stop_bank(driver, next_place(r));
    } else if (request == MUTE) {
        driver->synth.muted = next(r) != 0;
    } else if (request == STEREO) {
        driver->synth.mono = next(r) == 0;
    } else if (request == ALL_VOLUME) {
        int volume = next16(r);
        for (int bank = 0; bank < SYNTH_BANKS; bank++)
            driver->synth.bank_volume[bank] = volume;
    } else if (request == PLACE_VOLUME) {
        int place = next_place(r);
        driver->synth.bank_volume[place] = next16(r);
    } else {
        stop_program("the sound driver is asked %02X, which the port does not know", request);
    }
    pthread_mutex_unlock(&m->lock);
}

static void note_requests(const uint8_t *list, int32_t size) {
    static const char digits[] = "0123456789abcdef";
    char text[2 * 0x200 + 1];
    int at = 0;
    for (int32_t i = 0; i < size && at + 2 < (int)sizeof text; i++) {
        text[at++] = digits[list[i] >> 4];
        text[at++] = digits[list[i] & 15];
    }
    text[at] = '\0';
    sound_note("driver %s", text);
}

static void take_list(uint32_t address, int32_t size) {
    if (size < 0 || !game_memory_has(address, (uint32_t)size))
        stop_program("a list of sound requests at %08X, %d bytes, is not in the game's memory", address, size);
    const uint8_t *list = game_pointer(address);
    note_requests(list, size);
    Requests r = {list, list + size};
    for (int request; (request = next(&r)) != END;)
        take_request(sound_mixer(), request, &r);
}

int32_t GAME_CALL g_sceSifCallRpc(uint32_t connection, uint32_t command, uint32_t mode, uint32_t send, int32_t send_size,
                                  uint32_t receive, int32_t receive_size, uint32_t when_done, uint32_t done_value) {
    (void)mode;
    const Connection *c = game_pointer(connection);
    if (c->number == DRIVER_SEND && command == 0) {
        take_list(send, send_size);
    } else if (c->number == DRIVER_GET && (command == OUTPUT_MODE || command == BANKS_ON_THEIR_WAY)) {
        // The answer comes back in the first word: the output is set, and no bank is still on its way.
        memset(game_pointer(receive), 0, (size_t)receive_size);
    } else {
        stop_program("the sound driver is asked %X on connection %u, which the port has no answer for", command, c->number);
    }
    if (when_done)
        call_game(when_done, done_value, 0, 0);
    return 0;
}
