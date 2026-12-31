// Decodes sounds of the disc to their end and compares their lengths with what their own headers say.
//
//     sounds-test LIST                       every stream (.adx) and bank (.snd) of the list
//     sounds-test --damaged ROUNDS LIST      plays damaged copies of each; any sound will do, as long as nothing else breaks
//     sounds-test --samples LIST FILE        writes the first stream's samples to a file, 16 bits each, the channels side by side,
//                                            made as ffmpeg makes them: it rounds the two weights to the nearest, CRI cuts them off
//
// Each line of LIST is a sound: a file, a tab, where in it the sound starts, a tab, its size.
#include "../sound/mixer.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { BANK_HEAD = 8, WAVES = 0x30, LAST_WAVE = 12, PLACES = 16, NOTES = 128, SECOND = SOUND_RATE };

typedef struct Sound {
    uint8_t *data;
    uint32_t size;
} Sound;

static uint32_t read32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

static Sound read_sound(const char *path, long long start, uint32_t size) {
    Sound s = {malloc(size), size};
    FILE *file = fopen(path, "rb");
    if (!s.data || !file || fseeko(file, start, SEEK_SET) != 0 || fread(s.data, 1, size, file) != size) {
        fprintf(stderr, "%s cannot be read\n", path);
        exit(2);
    }
    fclose(file);
    return s;
}

static const char *read_header(Sound s, AdxHeader *header) {
    uint8_t start[ADX_HEADER] = {0};
    memcpy(start, s.data, s.size < ADX_HEADER ? s.size : ADX_HEADER);
    return adx_read_header(start, s.size, header);
}

static void round_weights(Sound s, AdxHeader *h) {
    double lowest = s.data[16] << 8 | s.data[17];
    double a = sqrt(2) - cos(2 * 3.14159265358979323846 * lowest / h->rate), b = sqrt(2) - 1, r = (a - sqrt((a + b) * (a - b))) / b;
    h->weights[0] = (int)lrint(2 * r * 4096);
    h->weights[1] = (int)lrint(-r * r * 4096);
}

// The stated length is every sample of the file, or every one up to the loop's end.
static const char *check_stream(Sound s, FILE *out, double *seconds) {
    AdxHeader header;
    const char *why = read_header(s, &header);
    if (why)
        return why;
    if (out)
        round_weights(s, &header);
    Track track;
    track_start(&track, &header, s.data, s.size);
    track.loaded = s.size;
    uint32_t count = 0, length = header.loops ? header.loop_end : header.samples;
    int16_t sample[2];
    while (count < length && track_next(&track, sample) == TRACK_SAMPLE) {
        count++;
        if (out)
            fwrite(sample, sizeof *sample, (size_t)header.channels, out);
    }
    *seconds += (double)count / header.rate;
    if (count != length)
        return "it is shorter than its header says";
    if (header.loops ? track_next(&track, sample) != TRACK_SAMPLE : track_next(&track, sample) != TRACK_ENDS)
        return "it does not go on, or end, where its header says";
    // A header that asks for a loop must have got one.
    uint32_t loop_at = s.data[0x12] == 4 ? 0x24 : 0x18;
    if (header.data >= loop_at + 20 && s.data[loop_at + 3] && !header.loops)
        return "its loop was refused";
    return NULL;
}

static BankPart part(Sound s, int number) {
    uint32_t at = read32(s.data + BANK_HEAD + 8 * number), size = read32(s.data + BANK_HEAD + 8 * number + 4);
    return at <= s.size && size <= s.size - at ? (BankPart){s.data + at, size} : (BankPart){s.data, 0};
}

// The samples of a bank lie one after another, so each has to end where the next one starts.
static const char *check_bank(Sound s, double *seconds) {
    Bank bank;
    const char *why = bank_open(&bank, part(s, 0), part(s, 1), part(s, 2));
    if (why)
        return why;
    const uint8_t *waves = bank.header + bank.waves;
    uint32_t count = read32(waves + LAST_WAVE) + 1;
    for (uint32_t i = 0; i < count && !why; i++) {
        const uint8_t *wave = waves + read32(waves + PLACES + 4 * i);
        uint32_t at = read32(wave), next = i + 1 < count ? read32(waves + read32(waves + PLACES + 4 * i + 4)) : bank.samples_size;
        int before[2] = {0};
        int16_t block[ADPCM_SAMPLES];
        bool ended = false;
        for (; at < next && !ended; at += ADPCM_BLOCK) {
            adpcm_decode(bank.samples + at, before, block);
            ended = bank.samples[at + 1] & ADPCM_LAST;
            *seconds += (double)ADPCM_SAMPLES / (wave[4] | wave[5] << 8);
        }
        if (!ended || next - at > ADPCM_BLOCK)       // one silent block may follow
            why = "a sample does not end where the next one starts";
    }
    // Every sound of the list, struck as the game does it, has to be one we can play in full.
    static Driver driver;
    driver_open(&driver);
    driver_set_bank(&driver, 0, bank);
    for (uint8_t i = 0; i < NOTES && !why; i++) {
        static float out[2 * DRIVER_TICK];
        const float groups[GROUPS] = {0};
        driver_play(&driver, (SoundName){.sound = i}, (SoundLook){127, PAN_MIDDLE, BEND_MIDDLE, 0, {0}});
        driver_mix(&driver, groups, out, DRIVER_TICK);
        if (driver.synth.left_out || driver.unknown_command)
            why = "a sound asks for something that is not written";
    }
    driver_close(&driver);
    return why;
}

// ---- Damage -------------------------------------------------------------------------------------------------------------------------

static uint32_t chance_now = 1;
static uint32_t chance(uint32_t below) {          // the same numbers every time
    chance_now = chance_now * 1664525 + 1013904223;
    return (uint32_t)((uint64_t)chance_now * below >> 32);
}

static void damage(Sound *s) {
    // Mostly at the front, where the headers are.
    for (uint32_t n = 1 + chance(12); n; n--)
        s->data[chance(chance(4) ? (s->size < 0x400 ? s->size : 0x400) : s->size)] = (uint8_t)chance(256);
    if (chance(4) == 0)
        s->size = 1 + chance(s->size);
}

static void play_damaged(Sound whole, bool bank) {
    static Mixer mixer;
    static int16_t out[2 * SECOND];
    // A copy of its own size, so that the memory checker sees the first byte past its end.
    Sound s = {malloc(whole.size), whole.size};
    memcpy(s.data, whole.data, whole.size);
    damage(&s);
    s.data = realloc(s.data, s.size);
    mixer_open(&mixer);
    AdxHeader header;
    Bank opened;
    if (!bank && !read_header(s, &header)) {
        stream_start(&mixer.streams[0], &(StreamFile){header, s.data, s.size, s.size});
        mixer_make(&mixer, out, SECOND);
    } else if (bank && s.size >= 0x20 && !bank_open(&opened, part(s, 0), part(s, 1), part(s, 2))) {
        driver_set_bank(&mixer.driver, 0, opened);
        for (int i = 0; i < 24; i++) {
            driver_play(&mixer.driver, (SoundName){.sound = (uint8_t)chance(40)}, (SoundLook){127, (int)chance(128), (int)chance(0x4000), (int)chance(3), {0}});
            mixer_make(&mixer, out, SECOND / 48);
        }
    }
    mixer_close(&mixer);
    free(s.data);
}

int main(int argument_count, char **arguments) {
    int at = 1, rounds = 0;
    if (argument_count == 4 && strcmp(arguments[1], "--damaged") == 0) {
        rounds = atoi(arguments[2]);
        at = 3;
    }
    bool samples = argument_count == 4 && strcmp(arguments[1], "--samples") == 0;
    if (samples)
        at = 2;
    FILE *list = at < argument_count ? fopen(arguments[at], "r") : NULL, *out = samples ? fopen(arguments[3], "wb") : NULL;
    if (!list || (samples && !out))
        return 2;
    char path[1024];
    long long start;
    uint32_t size;
    int sounds[2] = {0}, bad = 0;
    double seconds[2] = {0};
    while (fscanf(list, "%1023[^\t]\t%lld\t%u\n", path, &start, &size) == 3) {
        Sound s = read_sound(path, start, size);
        bool bank = memcmp(s.data, "MOMO", 4) == 0;
        for (int i = 0; i < rounds; i++)
            play_damaged(s, bank);
        const char *why = rounds ? NULL : bank ? check_bank(s, &seconds[1]) : check_stream(s, out, &seconds[0]);
        if (why)
            printf("FAIL the sound at %lld: %s\n", start, why);
        bad += why != NULL;
        sounds[bank]++;
        free(s.data);
        if (samples)
            break;
    }
    fprintf(stderr, "%d streams of %.0f seconds, %d banks of %.0f seconds, %d wrong\n", sounds[0], seconds[0], sounds[1], seconds[1], bad);
    if (out && fclose(out) != 0)
        return 2;
    return sounds[0] + sounds[1] == 0 || bad;
}
