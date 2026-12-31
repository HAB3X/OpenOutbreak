#include "bank.h"

#include <stdlib.h>
#include <string.h>

enum {
    HEAD = 0x10,                                         // the header's second part, with the places of the tables
    PROGRAMS_AT = HEAD + 0x14, SETS_AT = HEAD + 0x18, TONES_AT = HEAD + 0x1C, WAVES_AT = HEAD + 0x20,
    TABLE_COUNT = 12, TABLE_PLACES = 16,                 // in each table: the number of its last entry, then every entry's place
    PROGRAM_SIZE = 36, SPLIT_SIZE = 20, SET_SIZE = 6, TONE_SIZE = 42, WAVE_SIZE = 8,
    SOUND_COUNT = 14, SOUND_LIST = 16,
};
static const uint32_t NONE = 0xFFFFFFFF;

static uint32_t read16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static uint32_t read32(const uint8_t *p) { return read16(p) | read16(p + 2) << 16; }
static int signed8(const uint8_t *p) { return (int8_t)*p; }

static bool inside(uint32_t at, uint32_t length, uint32_t size) { return at <= size && length <= size - at; }

const char *bank_open(Bank *b, BankPart header, BankPart samples, BankPart sounds) {
    memset(b, 0, sizeof *b);
    if (header.size < WAVES_AT + 4 || memcmp(header.data, "IECSsreV", 8) != 0 || memcmp(header.data + HEAD, "IECSdaeH", 8) != 0)
        return "its header is not Sony's";
    uint32_t tables[] = {read32(header.data + PROGRAMS_AT), read32(header.data + SETS_AT), read32(header.data + TONES_AT),
                         read32(header.data + WAVES_AT)};
    for (int i = 0; i < 4; i++)
        if (!inside(tables[i], TABLE_PLACES, header.size))
            return "a table of its header is missing";
    b->header = malloc((size_t)header.size + samples.size + sounds.size);
    if (!b->header)
        return "there is no memory for it";
    b->samples = b->header + header.size;
    b->sounds = b->samples + samples.size;
    memcpy(b->header, header.data, header.size);
    memcpy(b->samples, samples.data, samples.size);
    memcpy(b->sounds, sounds.data, sounds.size);
    b->header_size = header.size;
    b->samples_size = samples.size;
    b->sounds_size = sounds.size;
    b->programs = tables[0];
    b->sets = tables[1];
    b->tones = tables[2];
    b->waves = tables[3];
    b->sound_count = sounds.size >= SOUND_LIST ? read16(b->sounds + SOUND_COUNT) : 0;
    return NULL;
}

void bank_close(Bank *b) {
    free(b->header);
    memset(b, 0, sizeof *b);
}

// An entry of one of the header's tables with at least `size` bytes, or null.
static const uint8_t *entry(const Bank *b, uint32_t table, uint32_t number, uint32_t size) {
    if (!b->header || number > read32(b->header + table + TABLE_COUNT))
        return NULL;
    uint64_t place_at = table + TABLE_PLACES + 4ull * number;
    if (place_at + 4 > b->header_size)
        return NULL;
    uint32_t place = read32(b->header + place_at);
    if (place == NONE || !inside(place, size, b->header_size - table))
        return NULL;
    return b->header + table + place;
}

static bool is_plain(const uint8_t *program, const uint8_t *split, const uint8_t *set, const uint8_t *tone) {
    static const uint8_t must_be_0[] = {5, 8, 14, 22, 24, 26, 28, 30, 40};     // what follows the key or the velocity; groups; waverings
    for (unsigned i = 0; i < sizeof must_be_0; i++)
        if (tone[must_be_0[i]])
            return false;
    return !program[10] && !split[10] && !split[12] && !split[14] && !((split[2] | split[4] | tone[2] | tone[4]) & 0x80) && set[0] == 0;
}

static bool read_note(const Bank *b, const uint8_t *program, const uint8_t *split, const uint8_t *tone, int key, int velocity, BankNote *n) {
    const uint8_t *wave = entry(b, b->waves, read16(tone), WAVE_SIZE);
    if (!wave || read32(wave) >= b->samples_size)
        return false;
    int outputs = tone[41], pan = (int)program[7] + split[17] + tone[13] - 0x80;
    *n = (BankNote){
        .start = read32(wave),
        .rate = read16(wave + 4),
        .volume = (int)((uint64_t)program[6] * split[16] * tone[16] * (uint32_t)velocity >> 14),
        .pan = pan < 0 ? 0 : pan > 0x7F ? 0x7F : pan,
        .tuning = (key + signed8(program + 8) + signed8(split + 18) - tone[11]) * 128 + signed8(program + 9) + signed8(split + 19) + signed8(tone + 12),
        .bend_down = (int)read16(split + 6),
        .bend_up = (int)read16(split + 8),
        .envelope = {(uint16_t)read16(tone + 18), (uint16_t)read16(tone + 20)},
        .priority = tone[15],
        .half = outputs >> 4 & 3,
        .echo = (outputs & 0x0C) != 0,
    };
    return true;
}

int bank_find(const Bank *b, int number, int key, int velocity, BankNote *notes, int most, bool *plain) {
    const uint8_t *program = entry(b, b->programs, (uint32_t)number, PROGRAM_SIZE);
    int found = 0;
    if (!program)
        return 0;
    uint32_t room = b->header_size - (uint32_t)(program - b->header), first = read32(program), size = program[5];
    for (uint32_t i = 0; i < program[4]; i++) {
        uint64_t at = first + (uint64_t)i * size;
        if (at + SPLIT_SIZE > room)
            break;
        const uint8_t *split = program + at;
        const uint8_t *set = entry(b, b->sets, read16(split), SET_SIZE);
        if (key < (split[2] & 0x7F) || key > (split[4] & 0x7F) || !set || velocity < set[1] || velocity > set[2])
            continue;
        for (uint32_t k = 0; k < set[3] && inside((uint32_t)(set - b->header) + 4 + 2 * k, 2, b->header_size); k++) {
            const uint8_t *tone = entry(b, b->tones, read16(set + 4 + 2 * k), TONE_SIZE);
            if (!tone || velocity < (tone[2] & 0x7F) || velocity > (tone[4] & 0x7F) || found == most)
                continue;
            if (read_note(b, program, split, tone, key, velocity, &notes[found])) {
                found++;
                *plain &= is_plain(program, split, set, tone);
            }
        }
    }
    return found;
}

bool bank_sound(const Bank *b, int number, uint32_t *at, int *priority) {
    if (number < 0 || (uint32_t)number >= b->sound_count || !inside(SOUND_LIST + 4 * (uint32_t)number, 4, b->sounds_size))
        return false;
    uint32_t place = read32(b->sounds + SOUND_LIST + 4 * number);
    *at = place & 0xFFFF;
    *priority = (int)(place >> 24);
    return true;
}
