// Tests of the sound's parts alone, on sounds made here: streams, the ring before the sound device, envelopes, and the rules of the sound
// driver. What is right comes from CRI's and Capcom's own code (docs/SOUND.md) and from the published descriptions of the chip.
#include "../sound/mixer.h"
#include "../sound/ring.h"

#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int passed, failed;
static void check(bool right, const char *what) {
    *(right ? &passed : &failed) += 1;
    if (!right)
        printf("FAIL %s\n", what);
}

// ---- Streams ------------------------------------------------------------------------------------------------------------------------

enum { DATA = 0x40, BLOCKS = 100, LENGTH = BLOCKS * ADX_BLOCK_SAMPLES, LEVEL = 8000 };

static void put32(uint8_t *p, uint32_t v) {
    for (int i = 0; i < 4; i++)
        p[i] = (uint8_t)(v >> (24 - 8 * i));
}

// A sound of one channel that goes up to a level in its first blocks and stays there: what follows the guess with no correction would
// sink, so each sample gets what is missing. With `waves` the level goes up and down.
static StreamFile make_stream(uint32_t rate, uint32_t samples, uint32_t loop_from, int level, bool waves) {
    uint32_t size = DATA + (BLOCKS + 1) * ADX_BLOCK;
    uint8_t *data = calloc(1, size);
    memcpy(data, (uint8_t[]){0x80, 0, 0, DATA - 4, 3, 18, 4, 1}, 8);
    put32(data + 8, rate);
    put32(data + 12, samples);
    data[17] = 0xF4, data[16] = 1, data[18] = 3;
    if (loop_from) {
        put32(data + 0x18, 1);
        put32(data + 0x1C, loop_from);
        put32(data + 0x20, DATA + loop_from / ADX_BLOCK_SAMPLES * ADX_BLOCK);
        put32(data + 0x24, samples);
    }
    StreamFile f = {.data = data, .size = size, .loaded = size};
    const char *why = adx_read_header(data, size, &f.header);
    check(!why && f.header.loops == (loop_from != 0), "a made stream is taken");
    int one = 0, two = 0;
    for (int b = 0; b < BLOCKS; b++) {
        uint8_t *block = data + DATA + b * ADX_BLOCK;
        enum { SCALE = 600 };
        block[0] = (SCALE - 1) >> 8, block[1] = (SCALE - 1) & 0xFF;
        for (int i = 0; i < ADX_BLOCK_SAMPLES; i++) {
            int guess = (f.header.weights[0] * one + f.header.weights[1] * two) >> 12;
            int bits = (int)lround((double)((waves ? level * (b % 5) / 4 : level) - guess) / SCALE);
            bits = bits > 7 ? 7 : bits < -8 ? -8 : bits;
            block[2 + i / 2] |= (uint8_t)((bits & 15) << (i % 2 ? 0 : 4));
            two = one;
            one = guess + bits * SCALE;
        }
    }
    data[DATA + BLOCKS * ADX_BLOCK] = 0x80;
    return f;
}

static float out[2 * 4 * LENGTH];
static const float *mixed(Stream *s, int count, float group) {
    memset(out, 0, sizeof out);
    for (int i = 0; i < count; i += 200)
        stream_mix(s, out + 2 * i, count - i < 200 ? count - i : 200, group);
    return out;
}

static float biggest_jump(const float *samples, int count) {
    float most = 0;
    for (int i = 1; i < count; i++)
        most = fmaxf(most, fabsf(samples[2 * i] - samples[2 * i - 2]));
    return most;
}

static void test_loop(void) {
    enum { FROM = 12 * ADX_BLOCK_SAMPLES, END = LENGTH - 7 };
    static int16_t first[LENGTH], sample[2];
    StreamFile f = make_stream(48000, END, FROM, LEVEL, true);
    Track t;
    track_start(&t, &f.header, f.data, f.size);
    t.loaded = f.size;
    bool same = true;
    for (int i = 0; i < END; i++)
        same &= track_next(&t, sample) == TRACK_SAMPLE, first[i] = sample[0];
    for (int round = 0; round < 3; round++)
        for (int i = FROM; i < END; i++)
            same &= track_next(&t, sample) == TRACK_SAMPLE && sample[0] == first[i];
    check(same, "every round of a loop has the same samples as the first");
    free((void *)f.data);
}

static void test_streams(void) {
    StreamFile plain = make_stream(48000, LENGTH, 0, LEVEL, false), half = make_stream(24000, LENGTH, 0, LEVEL, false);
    StreamFile loop = make_stream(48000, LENGTH, 10 * ADX_BLOCK_SAMPLES, LEVEL, false);
    Stream s = {.gain = 1};
    stream_start(&s, &plain);
    mixed(&s, LENGTH - 10, 1);
    check(s.playing && fabsf(out[LENGTH] - LEVEL / 32768.0f) < 0.02f && out[LENGTH] == out[LENGTH + 1], "a stream of one channel is on both sides at its level");
    mixed(&s, 200, 1);
    check(!s.playing && s.finished == 1, "it ends after its last sample");
    check(biggest_jump(out, 200) < 0.03f, "its end does not click");
    stream_start(&s, &half);
    mixed(&s, 2 * LENGTH - 10, 1);
    check(s.playing, "a stream of half the rate lasts twice as long");
    mixed(&s, 200, 1);
    check(!s.playing, "and then ends");
    stream_start(&s, &loop);
    mixed(&s, 4 * LENGTH, 1);
    check(s.playing && biggest_jump(out + 2 * LENGTH, 3 * LENGTH) < 0.05f, "a stream with a loop goes on without a click");

    stream_start(&s, &plain);
    check(stream_add(&s, &plain), "a second file is taken");
    mixed(&s, 2 * LENGTH - 10, 1);
    check(s.playing && s.finished == 1, "files in a row follow each other");
    mixed(&s, 200, 1);
    check(!s.playing && s.finished == 2, "and end after the last");

    stream_start(&s, &loop);
    mixed(&s, LENGTH, 1);
    s.gain = 0.1f;
    mixed(&s, 400, 1);
    check(biggest_jump(out, 400) < 0.03f && out[600] < 0.04f, "a new volume is reached without a jump");
    s.gain = 1;
    mixed(&s, 400, 1);
    float last = out[798];
    stream_pause(&s, true);
    mixed(&s, 400, 1);
    check(fabsf(out[0] - last) < 0.02f && out[300] == 0 && biggest_jump(out, 400) < 0.02f, "a pause fades out at once");
    uint32_t place = s.track.at;
    mixed(&s, 4000, 1);
    check(s.track.at == place && out[0] == 0, "nothing moves during a pause");
    stream_pause(&s, false);
    mixed(&s, 400, 1);
    check(fabsf(out[0]) < 0.01f && out[798] > 0.1f, "after it the sound fades in again");
    stream_stop(&s);
    mixed(&s, 400, 1);
    check(!s.playing && out[0] > 0.1f && out[300] == 0, "a stop fades out at once");
    s.gain = 0.5f;
    stream_start(&s, &plain);
    mixed(&s, 2000, 0.5f);
    check(fabsf(out[3998] - 0.25f * LEVEL / 32768) < 0.01f, "the player's volume comes on top of the game's");

    StreamFile late = plain;
    late.loaded = DATA + 10 * ADX_BLOCK;
    s.gain = 1;
    stream_start(&s, &late);
    mixed(&s, 2000, 1);
    check(s.playing && s.starved > 1000 && out[3998] == 0, "a file that comes too slowly is waited for");
    stream_loaded(&s, late.data, late.size);
    mixed(&s, LENGTH - 10 * ADX_BLOCK_SAMPLES, 1);
    check(s.playing, "and loses no sample");
    mixed(&s, 1, 1);
    check(!s.playing, "when it goes on");

    uint8_t start[ADX_HEADER];
    AdxHeader header;
    memcpy(start, plain.data, ADX_HEADER);
    start[0x13] = 8;
    check(adx_read_header(start, plain.size, &header) != NULL, "a scrambled file is refused");
    memcpy(start, loop.data, ADX_HEADER);
    put32(start + 0x20, loop.size + 5);
    check(!adx_read_header(start, loop.size, &header) && !header.loops, "a loop to a place outside the file is left out");
    free((void *)plain.data);
    free((void *)half.data);
    free((void *)loop.data);
}

// ---- The ring -----------------------------------------------------------------------------------------------------------------------

enum { THROUGH = 2000000 };
static Ring ring;

static void *write_numbers(void *unused) {
    (void)unused;
    for (uint32_t n = 0; n < THROUGH;) {
        int16_t some[2 * 100];
        for (uint32_t i = 0; i < 100; i++)
            some[2 * i] = (int16_t)(n + i), some[2 * i + 1] = (int16_t)~(n + i);
        for (uint32_t sent = 0; sent < 100;)
            sent += ring_write(&ring, some + 2 * sent, 100 - sent);
        n += 100;
    }
    return NULL;
}

static void test_ring(void) {
    pthread_t writer;
    pthread_create(&writer, NULL, write_numbers, NULL);
    bool right = true;
    for (uint32_t n = 0; n < THROUGH;) {
        int16_t some[2 * 64];
        if (ring_filled(&ring) < 64)
            continue;
        ring_read(&ring, some, 64);
        for (uint32_t i = 0; i < 64; i++, n++)
            right &= some[2 * i] == (int16_t)n && some[2 * i + 1] == (int16_t)~n;
    }
    pthread_join(writer, NULL);
    check(right && atomic_load(&ring.gaps) == 0, "two million samples cross from thread to thread in order");

    memset(&ring, 0, sizeof ring);
    int16_t some[2 * 256], loud[2 * 100];
    ring_read(&ring, some, 256);
    check(atomic_load(&ring.gaps) == 0 && some[0] == 0, "silence before the first sample is no gap");
    for (int i = 0; i < 200; i++)
        loud[i] = 20000;
    ring_write(&ring, loud, 100);
    ring_read(&ring, some, 256);
    bool smooth = true;
    for (int i = 1; i < 256; i++)
        smooth &= abs(some[2 * i] - some[2 * i - 2]) < 700;
    check(smooth && some[2 * 99] == 20000 && some[2 * 255] == 0 && atomic_load(&ring.gaps) == 1, "an empty ring fades to silence and is counted");
    for (int i = 0; i < 100; i++)
        ring_write(&ring, loud, 100);
    check(ring_filled(&ring) == RING_ROOM, "a full ring takes no more");
}

// ---- Envelopes ------------------------------------------------------------------------------------------------------------------------

static int samples_until(Envelope *e, int level, bool up) {
    int n = 0;
    while (n < 1000000 && (up ? e->level < level : e->level > level))
        envelope_next(e), n++;
    return n;
}

static void test_envelopes(void) {
    // Straight up at speed 11 step 7: 7 a sample. Hold for ever. Straight down at speed 13: 8 every fourth sample.
    Envelope e;
    envelope_start(&e, (uint16_t[]){11 << 10 | 0xFF, 0x5FC0 | 13});
    check(samples_until(&e, ENVELOPE_FULL, true) == 0x7FFF / 7 + (0x7FFF % 7 != 0), "an attack takes the time its rate says");
    for (int i = 0; i < 100000; i++)
        envelope_next(&e);
    check(e.level == ENVELOPE_FULL, "a sound that is held stays as loud");
    envelope_release(&e);
    check(samples_until(&e, 0, false) == 4 * 0x1000 && e.phase == ENVELOPE_OFF, "a release takes the time its rate says");
    // Fast up, then down by halves to a half.
    envelope_start(&e, (uint16_t[]){6 << 4 | 7, 0x5FC0});
    samples_until(&e, ENVELOPE_FULL, true);
    samples_until(&e, 0x4000, false);
    for (int i = 0; i < 1000; i++)
        envelope_next(&e);
    check(e.phase == ENVELOPE_SUSTAIN && e.level <= 0x4000 && e.level > 0x3E00, "a decay ends at the level the sound holds");
    envelope_release(&e);
    check(samples_until(&e, 0, false) >= 30, "no release is quick enough to click");
}

// ---- The driver ----------------------------------------------------------------------------------------------------------------------

enum { WAVE_BLOCKS = 320, TONE_RATE = 24000, SOUNDS = 20, SOUND_BYTES = 0x400 };

static void little(uint8_t *p, uint32_t v, int bytes) {
    for (int i = 0; i < bytes; i++)
        p[i] = (uint8_t)(v >> 8 * i);
}

// A bank with one program of one key range and one sample that goes round for ever, in Sony's layout.
static Bank make_bank(uint8_t outputs, bool ends) {
    static uint8_t header[0x140], samples[WAVE_BLOCKS * ADPCM_BLOCK], sounds[SOUND_BYTES];
    memset(header, 0, sizeof header);
    memcpy(header, "IECSsreV", 8);
    memcpy(header + 0x10, "IECSdaeH", 8);
    enum { PROGRAM = 0x40, SET = 0xA0, TONE = 0xC0, WAVE = 0x110 };
    const uint32_t tables[] = {PROGRAM, SET, TONE, WAVE};
    for (int i = 0; i < 4; i++) {
        little(header + 0x24 + 4 * i, tables[i], 4);
        little(header + tables[i] + 16, 0x14, 4);            // the one entry comes after its place
    }
    uint8_t *program = header + PROGRAM + 0x14, *split = program + 36, *set = header + SET + 0x14, *tone = header + TONE + 0x14;
    uint8_t *wave = header + WAVE + 0x14;
    little(program, 36, 4);
    program[4] = 1, program[5] = 20, program[6] = 128, program[7] = 64;
    split[4] = 127, split[16] = 128, split[17] = 64;
    little(split + 6, 256, 2), little(split + 8, 256, 2);
    set[1] = 1, set[2] = 127, set[3] = 1;
    tone[2] = 1, tone[4] = 127, tone[11] = 60, tone[13] = 64, tone[15] = 10, tone[16] = 127, tone[41] = outputs;
    little(tone + 18, 0x00FF, 2), little(tone + 20, 0x5FC0, 2);
    little(wave + 4, TONE_RATE, 2);
    // Every sample +7 of 15 at scale 0: a steady level, so loudness is easy to read off.
    for (int b = 0; b < WAVE_BLOCKS; b++) {
        memset(samples + b * ADPCM_BLOCK, 0x44, ADPCM_BLOCK);
        samples[b * ADPCM_BLOCK] = 0;
        samples[b * ADPCM_BLOCK + 1] = b == 0 ? ADPCM_REPEAT_FROM : 0;
    }
    samples[(WAVE_BLOCKS - 1) * ADPCM_BLOCK + 1] = ends ? ADPCM_LAST : ADPCM_LAST | ADPCM_REPEAT;
    // Each sound as the discs have them: volume, program, note, wait until it is silent, let the note go, end.
    memset(sounds, 0, sizeof sounds);
    little(sounds + 14, SOUNDS, 2);
    for (uint32_t i = 0; i < SOUNDS; i++) {
        uint32_t at = 0x100 + 16 * i;
        little(sounds + 16 + 4 * i, at | (i == 19 ? 9u << 24 : 0), 4);       // the last one matters more
        memcpy(sounds + at, (uint8_t[]){0xE0, i == 1 ? 64 : 127, 0xE2, 0, 0xB0, 127, 0xFE, 0, 0xB0, 0, 0xFF}, 11);
    }
    sounds[0x100 + 16 * 2] = 0xF3;       // a command no bank has
    memcpy(sounds + 0x100 + 16 * 3, (uint8_t[]){0xE2, 0, 24, 0, 0xB0, 127, 0xFE, 0, 0xFF}, 9);       // waits 24 ticks first
    Bank bank;
    const char *why = bank_open(&bank, (BankPart){header, sizeof header}, (BankPart){samples, sizeof samples}, (BankPart){sounds, sizeof sounds});
    check(!why, "a made bank is taken");
    return bank;
}

static Driver driver;
static const float all_full[GROUPS] = {1, 1, 1, 1, 1, 1, 1, 1, 1};
static void test_around(void) {
    float at[MOST_CHANNELS], most = 0, least = 9;
    around_gains(SURROUND_5_1, 0, at);
    check(at[2] > 1.4f && at[0] == 0 && at[4] == 0, "a sound ahead plays in the middle");
    around_gains(SURROUND_5_1, 110, at);
    check(at[5] > 1.4f && at[4] < 0.01f, "one at the right and behind plays there");
    around_gains(SURROUND_7_1, 270, at);
    check(at[6] > 1.4f, "one at the left plays at the left side");
    for (int angle = 0; angle <= 360; angle++) {
        float power = 0;
        around_gains(SURROUND_7_1, (float)angle, at);
        for (int c = 0; c < SURROUND_7_1; c++)
            power += at[c] * at[c];
        most = power > most ? power : most;
        least = power < least ? power : least;
    }
    check(least > 1.99f && most < 2.01f, "a sound is equally loud all the way round");
}

static const SoundLook plain_look = {127, PAN_MIDDLE, BEND_MIDDLE, 0, {0}};

static void play(uint8_t sound) { driver_play(&driver, (SoundName){.sound = sound}, plain_look); }

static void run(int ticks) {
    for (int i = 0; i < ticks; i++) {
        float *tick = out + 2 * DRIVER_TICK * (i % 16);
        memset(tick, 0, 2 * DRIVER_TICK * sizeof *tick);
        driver_mix(&driver, all_full, tick, DRIVER_TICK);
    }
}

static int count_playing(void) {
    int n = 0;
    for (int c = 0; c < SYNTH_CHANNELS; c++)
        n += driver.sounds[0][c].playing;
    return n;
}

static void new_driver(uint8_t outputs, bool ends) {
    driver_close(&driver);
    driver_open(&driver);
    driver_set_bank(&driver, 0, make_bank(outputs, ends));
}

static float level_after(int ticks) {
    run(ticks);
    return out[2 * DRIVER_TICK * ((ticks - 1) % 16) + 2 * (DRIVER_TICK - 1)];
}

static void test_driver(void) {
    new_driver(3, false);
    play(0);
    float full = level_after(20);
    check(full > 0.4f && full < 0.6f, "a sound is as loud as its bank says");
    check(driver_plays(&driver, (SoundName){.sound = 0}) && !driver_plays(&driver, (SoundName){.sound = 4}), "the driver knows what plays");
    driver_change(&driver, (SoundName){.sound = 0}, (SoundLook){64, -1, -1, -1, {0}});
    float changed = level_after(5);
    check(fabsf(changed / full - 64.0f / 127) < 0.02f, "a change of volume is heard");
    driver_change(&driver, (SoundName){.sound = 0}, (SoundLook){127, 127, -1, -1, {0}});
    run(5);
    check(out[2 * 4 * DRIVER_TICK + 200] == 0 && out[2 * 4 * DRIVER_TICK + 201] > 0.4f, "a sound can be all on the right");
    driver.synth.mono = true;
    run(5);
    check(fabsf(out[2 * 4 * DRIVER_TICK + 200] - out[2 * 4 * DRIVER_TICK + 201]) < 1e-5f, "mono has it on both sides");
    driver.synth.mono = false;
    driver.synth.bank_volume[0] = 0x80;
    driver_change(&driver, (SoundName){.sound = 0}, plain_look);
    check(fabsf(level_after(5) / full - 0.5f) < 0.01f, "the game's volume for effects counts");
    driver.synth.muted = true;
    check(level_after(5) == 0 && count_playing() == 1, "a muted sound goes on unheard");
    driver_stop(&driver, (SoundName){.sound = 0});
    run(5);
    check(count_playing() == 0, "a stop ends a sound that goes round for ever");

    new_driver(3, false);
    play(1);
    check(fabsf(level_after(20) / full - 64.0f / 127) < 0.02f, "a sound's own volume counts");
    new_driver(3, true);
    play(0);
    int ticks = 0;
    while (count_playing() && ticks < 1000)
        run(1), ticks++;
    int expected = WAVE_BLOCKS * ADPCM_SAMPLES * 2 / DRIVER_TICK;
    check(ticks >= expected && ticks <= expected + 5, "a sound without a repeat ends by itself");
    driver_play(&driver, (SoundName){.sound = 0}, (SoundLook){127, PAN_MIDDLE, 0x3FFF, 0, {0}});      // two semitones up
    for (ticks = 0; count_playing() && ticks < 1000; ticks++)
        run(1);
    check(abs(ticks - (int)(expected / pow(2, 2 / 12.0)) - 3) <= 2, "a bend makes it higher and shorter");

    new_driver(3, false);
    play(3);
    run(20);
    check(out[2 * DRIVER_TICK * 3 + 100] == 0 && count_playing() == 1, "a wait in a sound is waited");
    check(level_after(10) > 0.4f, "and then its note is heard");
    play(2);
    run(1);
    check(driver.unknown_command == 0xF3 && count_playing() == 1, "a sound with a command that is not known ends");

    new_driver(3, false);
    for (int i = 0; i < SYNTH_CHANNELS; i++) {
        play(i ? 19 : 0);
        run(1);
    }
    play(1);
    check(count_playing() == SYNTH_CHANNELS && !driver_plays(&driver, (SoundName){.sound = 0}) && driver_plays(&driver, (SoundName){.sound = 1}),
          "with every channel taken the least important sound gives way");
    play(19);
    play(4);
    check(!driver_plays(&driver, (SoundName){.sound = 4}), "and one that matters less than all is not played");

    new_driver(3, false);
    driver_play(&driver, (SoundName){.sound = 5, .ends_sound = true}, plain_look);
    play(5);
    run(2);
    driver_play(&driver, (SoundName){.sound = 5, .ends_sound = true}, plain_look);
    run(3);
    check(count_playing() == 2, "a marked sound ends the marked one before it and no other");
    driver_set_bank(&driver, 0, (Bank){0});
    run(1);
    check(count_playing() == 0 && out[150] == 0 && biggest_jump(out, DRIVER_TICK) < 0.03f, "a bank that goes takes its sounds with it, without a click");
}

static int16_t room[REVERB_SETTINGS];

// How loud the echo of a steady sound is.
static float echo_of(uint8_t outputs) {
    new_driver(outputs, false);
    play(0);
    float dry = level_after(40);
    new_driver(outputs, false);
    reverb_set_room(&driver.synth.reverb, room);
    driver.synth.reverb.gain = 0.5f;
    play(0);
    return level_after(40) - dry;
}

static void test_echo(void) {
    // A room with one tap: what goes in comes back at half the loudness, after 300 units of 4 samples at half our rate, one unit more
    // for each of the two filters behind it, and the length of the filters that change the rate.
    enum { SAME_TO = 10, TAP_1_FROM = 12, SAME_FROM = 16, CROSS_TO = 18, CROSS_FROM = 24, SMEARS = 26, IN = 30 };
    room[0] = room[1] = 1, room[2] = 0x7FFF, room[3] = 0x4000, room[IN] = room[IN + 1] = 0x7FFF;
    for (int c = 0; c < 2; c++) {
        room[SAME_TO + c] = (int16_t)(400 + 500 * c), room[TAP_1_FROM + c] = (int16_t)(100 + 500 * c), room[SAME_FROM + c] = (int16_t)(50 + 500 * c);
        room[CROSS_TO + c] = (int16_t)(1400 + 500 * c), room[CROSS_FROM + c] = (int16_t)(1100 + 500 * c);
        room[SMEARS + c] = (int16_t)(2400 + c * 10), room[SMEARS + 2 + c] = (int16_t)(2450 + c * 10);
    }
    static Reverb reverb;
    static float in[2 * 6000], back[2 * 6000];
    check(reverb_set_room(&reverb, room), "a room is set");
    reverb.gain = reverb.gain_now = 0.5f;
    for (int i = 1000; i < 1100; i++)
        in[2 * i] = 0.5f;
    reverb_mix(&reverb, in, back, 6000);
    int first = 0;
    while (first < 5900 && fabsf(back[2 * first]) < 0.05f)
        first++;
    check(abs(first - (1000 + 2 * 4 * 302 + 38)) < 12, "an echo comes back after the time the room gives");
    check(fabsf(back[2 * (first + 50)] - 0.125f) < 0.01f && back[2 * (first + 50) + 1] == 0, "as loud as it says, and on its own side");
    // From the left alone, with walls and only the tap of what was thrown across: first on the left, and on the right one wall later.
    static int16_t across[REVERB_SETTINGS];
    memcpy(across, room, sizeof across);
    across[3] = 0, across[5] = 0x4000, across[7] = 0x4000, across[20] = 1200, across[21] = 1700;
    memset(back, 0, sizeof back);
    reverb_set_room(&reverb, across);
    for (int i = 0; i < 6000; i++)
        in[2 * i + 1] = 0;
    reverb_mix(&reverb, in, back, 6000);
    int left = 0, right = 0;
    while (left < 5900 && fabsf(back[2 * left]) < 0.02f)
        left++;
    while (right < 5900 && fabsf(back[2 * right + 1]) < 0.02f)
        right++;
    check(left < right && abs(right - left - 2 * 4 * 300) < 12, "a wall throws the sound to the other side");
    reverb_close(&reverb);

    // A menu's sound asks for the second half of the voices, where only those that ask for an echo have one.
    check(echo_of(3) > 0.05f && echo_of(15) > 0.05f, "a sound of the first half has an echo whatever its bank says");
    check(echo_of(0x2F) > 0.05f, "one of the second half has it when it asks");
    check(echo_of(0x23) == 0, "and none when it does not");
    new_driver(15, false);
    play(0);
    play(4);
    run(1);
    const Voice *v = driver.synth.voices;
    check(v[0].used && v[SYNTH_VOICES / 2].used, "sounds go to the half of the voices with more room");
}

static void test_mixer(void) {
    static Mixer mixer;
    static int16_t made[2 * 4000];
    mixer_open(&mixer);
    StreamFile loop = make_stream(48000, LENGTH, 10 * ADX_BLOCK_SAMPLES, LEVEL, false);
    mixer.stream_group[0] = GROUP_MUSIC;
    stream_start(&mixer.streams[0], &loop);
    driver_set_bank(&mixer.driver, 0, make_bank(3, false));
    mixer.driver.synth.bank_group[0] = GROUP_MENUS;
    mixer_make(&mixer, made, 4000);
    check(abs(made[7998] - LEVEL) < 700 && mixer.made == 4000, "a stream comes out of the mixer as loud as it is");
    driver_play(&mixer.driver, (SoundName){0}, plain_look);
    mixer_make(&mixer, made, 4000);
    int both = made[7998];
    mixer.group_volume[GROUP_MUSIC] = 0;
    mixer_make(&mixer, made, 4000);
    check(abs(both - made[7998] - LEVEL) < 700 && made[7998] > 10000, "the player's volumes are one for each group");
    mixer_close(&mixer);
    free((void *)loop.data);
}

// A voice of 440 waves a second goes through packets and comes out of the mixer.
static double loudness(const int16_t *samples, int count, int side) {
    double sum = 0;
    for (int i = 0; i < count; i++)
        sum += (double)samples[2 * i + side] * samples[2 * i + side];
    return sqrt(sum / count);
}

static void test_voices(void) {
    enum { PACKETS = 50, EACH = VOICE_SAMPLES * SOUND_RATE / VOICE_RATE, LOUD = 12000 };
    static Mixer mixer;
    static int16_t made[2 * EACH * PACKETS];
    VoiceCoder coder = {0};
    int16_t said[VOICE_SAMPLES], heard[VOICE_SAMPLES];
    uint8_t packet[VOICE_PACKET];
    int farthest = 0;
    mixer_open(&mixer);
    Talker *t = &mixer.talkers[1];
    t->volume = 1;
    for (int k = 0; k < PACKETS; k++) {
        for (int i = 0; i < VOICE_SAMPLES; i++)
            said[i] = (int16_t)(LOUD * sin(2 * M_PI * 440 * (k * VOICE_SAMPLES + i) / VOICE_RATE));
        voice_encode(&coder, (uint8_t)(k + 230), said, packet);           // the numbers go round
        bool good = voice_decode(packet, heard);
        for (int i = 0; good && k && i < VOICE_SAMPLES; i++)
            farthest = abs(said[i] - heard[i]) > farthest ? abs(said[i] - heard[i]) : farthest;
        talker_take(t, packet, mixer.made);
        if (k == PACKETS / 2)
            t->from = (Direction){true, 90};
        mixer_make(&mixer, made + 2 * EACH * k, EACH);
    }
    check(farthest < LOUD / 10, "a voice is the same after its packet");
    double wanted = LOUD / sqrt(2), middle = loudness(made + 2 * EACH * 15, EACH * 5, 0);
    check(loudness(made, EACH * 4, 0) == 0 && fabs(middle / wanted - 1) < 0.06, "a voice waits a tenth of a second, and is as loud as it was said");
    check(loudness(made + 2 * EACH * 40, EACH * 5, 1) > 2 * loudness(made + 2 * EACH * 40, EACH * 5, 0), "a voice at the right is louder there, and still heard at the left");
    int before = t->count;
    talker_take(t, packet, mixer.made);
    voice_encode(&coder, (uint8_t)(voice_number(packet) + 1), said, packet);
    packet[3] = 89;
    talker_take(t, packet, mixer.made);
    check(t->count == before, "a packet that came before, and a broken one, are dropped");
    for (int k = 0; k < 100; k++) {
        voice_encode(&coder, (uint8_t)(k + 30), said, packet);
        talker_take(t, packet, mixer.made);
    }
    check(t->count <= VOICE_ROOM, "a voice that all comes at once does not pile up");
    mixer_make(&mixer, made, EACH * PACKETS);
    check(!t->plays && !talker_is_heard(t, mixer.made) && made[2 * EACH * PACKETS - 1] == 0, "when nothing more comes it is silent");
    mixer_close(&mixer);
}

int main(void) {
    test_around();
    test_loop();
    test_streams();
    test_ring();
    test_envelopes();
    test_driver();
    test_echo();
    test_mixer();
    test_voices();
    driver_close(&driver);
    printf("sound: %d passed, %d failed\n", passed, failed);
    return failed != 0;
}
