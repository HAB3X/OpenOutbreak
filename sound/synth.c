#include "synth.h"

#include <math.h>
#include <string.h>

enum { HALF = SYNTH_VOICES / 2, ONE = 1 << 12, HIGHEST_STEP = 0x3FFF, FULL = 0x4000, MOST_NOTES = 4, MOST_COUNT = 256, TAIL = 64 };

void synth_open(Synth *s) {
    memset(s, 0, sizeof *s);
    s->speakers = PLAIN_STEREO;
    for (int b = 0; b < SYNTH_BANKS; b++) {
        s->bank_volume[b] = 0x100;
        for (int c = 0; c < SYNTH_CHANNELS; c++)
            s->channels[b][c] = (SynthChannel){.volume = 127, .pan = PAN_MIDDLE, .bend = BEND_MIDDLE};
    }
}

void synth_close(Synth *s) {
    for (int b = 0; b < SYNTH_BANKS; b++)
        bank_close(&s->banks[b]);
    reverb_close(&s->reverb);
}

// The voice is needed at once, or its samples go away.
static void cut_off(Synth *s, Voice *v) {
    for (int c = 0; c < 2; c++)
        s->tail[c] = s->tail[c] * (float)s->tail_left / TAIL + v->last[c];
    s->tail_left = TAIL;
    v->used = false;
}

void synth_set_bank(Synth *s, int bank, Bank with) {
    for (int v = 0; v < SYNTH_VOICES; v++)
        if (s->voices[v].used && s->voices[v].bank == bank)
            cut_off(s, &s->voices[v]);
    bank_close(&s->banks[bank]);
    s->banks[bank] = with;
}

// ---- Which voice plays a note ----------------------------------------------------------------------------------------------------

// The chip's voices are two halves of 24. The first half is heard through the second, whose echo takes in all of it; of its own voices the
// second echoes those that ask for it. A sound that does not mind goes to the half with more voices free, the first when they are even.
static int choose_half(const Synth *s, int wanted) {
    if (wanted == 1 || wanted == 2)
        return wanted - 1;
    int used[2] = {0, 0};
    for (int v = 0; v < SYNTH_VOICES; v++)
        used[v / HALF] += s->voices[v].used;
    return used[1] < used[0];
}

// When every voice is taken: the least important one, a sound that is ending before one that is not, then the quietest.
static bool gives_way_before(const Voice *a, const Voice *b) {
    if (a->released != b->released)
        return a->released;
    if (a->note.priority != b->note.priority)
        return a->note.priority < b->note.priority;
    return a->envelope.level < b->envelope.level;
}

static Voice *choose_voice(Synth *s, const BankNote *note) {
    Voice *first = &s->voices[choose_half(s, note->half) * HALF], *weakest = NULL;
    for (Voice *v = first; v < first + HALF; v++) {
        if (!v->used)
            return v;
        if (v->note.priority <= note->priority && (!weakest || gives_way_before(v, weakest)))
            weakest = v;
    }
    return weakest;
}

void synth_note(Synth *s, int bank, int channel, int key, int velocity) {
    if (velocity == 0) {
        for (int v = 0; v < SYNTH_VOICES; v++) {
            Voice *voice = &s->voices[v];
            if (voice->used && !voice->released && voice->bank == bank && voice->channel == channel && voice->key == key) {
                voice->released = true;
                envelope_release(&voice->envelope);
                voice->used = !voice->waits;
            }
        }
        return;
    }
    BankNote notes[MOST_NOTES];
    bool plain = true;
    int count = bank_find(&s->banks[bank], s->channels[bank][channel].program, key, velocity, notes, MOST_NOTES, &plain);
    s->left_out |= !plain;
    for (int i = 0; i < count; i++) {
        Voice *voice = choose_voice(s, &notes[i]);
        if (!voice)
            continue;
        if (voice->used)
            cut_off(s, voice);
        *voice = (Voice){.used = true, .waits = true, .bank = bank, .channel = channel, .key = key, .note = notes[i],
                         .at = notes[i].start, .repeat = notes[i].start, .block_used = ADPCM_SAMPLES};
        envelope_start(&voice->envelope, notes[i].envelope);
    }
}

void synth_silence(Synth *s, int bank, int channel) {
    static const uint16_t at_once[2] = {0, 0};
    for (int v = 0; v < SYNTH_VOICES; v++) {
        Voice *voice = &s->voices[v];
        if (!voice->used || voice->bank != bank || voice->channel != channel)
            continue;
        if (voice->waits) {
            voice->used = false;
            continue;
        }
        memcpy(voice->envelope.settings, at_once, sizeof at_once);
        envelope_release(&voice->envelope);
        voice->released = true;
    }
}

bool synth_sounds(const Synth *s, int bank, int channel) {
    for (int v = 0; v < SYNTH_VOICES; v++)
        if (s->voices[v].used && s->voices[v].bank == bank && s->voices[v].channel == channel)
            return true;
    return false;
}

// ---- Volume and pitch ----------------------------------------------------------------------------------------------------------------

static int least(int a, int b) { return a < b ? a : b; }

// Sony's own whole-number steps, so that quiet sounds come out at the same volume as in the original.
static void find_volume(const Synth *s, Voice *v) {
    const SynthChannel *c = &s->channels[v->bank][v->channel];
    int channel = c->volume * 128 / 126, level = channel * 0x80 * v->note.volume >> 14;
    level = level * s->bank_volume[v->bank] >> 8;
    int away = v->note.pan + (c->pan > 0 ? c->pan : 1) - 2 * PAN_MIDDLE;      // from the middle, to the left below 0
    int left = 0x80, right = 0x80;
    if (!s->mono && away > 0)
        left = away >= 63 ? 0 : (63 - away) * 128 / 63;
    if (!s->mono && away < 0)
        right = away <= -63 ? 0 : (63 + away) * 128 / 63;
    v->target[0] = (float)least(left * level >> 7, FULL - 1) / FULL;
    v->target[1] = (float)least(right * level >> 7, FULL - 1) / FULL;
    v->placed = s->speakers != PLAIN_STEREO && !s->mono && c->from.placed;
    if (v->placed) {
        around_gains(s->speakers, c->from.angle, v->around_target);
        for (int i = 0; i < s->speakers; i++)
            v->around_target[i] *= (float)level / FULL;
    }
}

static void find_pitch(const Synth *s, Voice *v) {
    int bend = s->channels[v->bank][v->channel].bend - BEND_MIDDLE;
    int tuning = v->note.tuning + (bend < 0 ? v->note.bend_down : v->note.bend_up) * bend / BEND_MIDDLE;
    double as_recorded = floor(ONE * exp2(tuning / (12.0 * 128)));
    double step = floor(as_recorded * v->note.rate / SOUND_RATE);
    v->step = step < HIGHEST_STEP ? (uint32_t)step : HIGHEST_STEP;
}

void synth_tick(Synth *s) {
    for (int i = 0; i < SYNTH_VOICES; i++) {
        Voice *v = &s->voices[i];
        if (!v->used)
            continue;
        if (v->envelope.phase == ENVELOPE_OFF) {
            v->used = false;
            continue;
        }
        find_volume(s, v);
        find_pitch(s, v);
        if (v->waits) {
            v->gain[0] = -1;          // not heard yet: it starts at its volume, without a slide
            v->waits = false;
        }
    }
}

// ---- The sound itself ---------------------------------------------------------------------------------------------------------------

// The next sample of the bank's data. After the end of the sound come zeros, and `silent` counts them.
static float next_sample(const Bank *b, Voice *v) {
    if (v->block_used == ADPCM_SAMPLES) {
        if (v->last_block || v->at > b->samples_size || b->samples_size - v->at < ADPCM_BLOCK) {
            v->silent++;
            return 0;
        }
        const uint8_t *block = b->samples + v->at;
        if (block[1] & ADPCM_REPEAT_FROM)
            v->repeat = v->at;
        adpcm_decode(block, v->before, v->block);
        v->block_used = 0;
        v->last_block = (block[1] & ADPCM_LAST) && !(block[1] & ADPCM_REPEAT);
        v->at = block[1] & ADPCM_LAST ? v->repeat : v->at + ADPCM_BLOCK;
    }
    return (float)v->block[v->block_used++] / 32768.0f;
}

// Between samples the chip draws a soft curve through four of them, which also dulls the sound a little. Its table is not used here. This
// is Mitchell and Netravali's published family of curves with B = 0.9 and C = 0, which came closest to the original's recording.
static float near_sample(float away) { return (0.65f * away - 1.2f) * away * away + 0.7f; }
static float far_sample(float away) { return 0.15f * (2 - away) * (2 - away) * (2 - away); }

static float between(const float w[4], float t) {
    return far_sample(1 + t) * w[0] + near_sample(t) * w[1] + near_sample(1 - t) * w[2] + far_sample(2 - t) * w[3];
}

static void mix_voice(Synth *s, Voice *v, float group, float *dry, float *echo, float *around, int count) {
    const Bank *b = &s->banks[v->bank];
    if (v->gain[0] < 0) {
        for (int c = 0; c < 2; c++)
            v->gain[c] = v->target[c] * group;
        for (int c = 0; c < MOST_CHANNELS; c++)
            v->around_gain[c] = v->around_target[c] * group;
    }
    float slide[2] = {(v->target[0] * group - v->gain[0]) / (float)count, (v->target[1] * group - v->gain[1]) / (float)count};
    for (int i = 0; i < count; i++) {
        for (v->phase += v->step; v->phase >= ONE; v->phase -= ONE) {
            memmove(v->window, v->window + 1, 3 * sizeof *v->window);
            v->window[3] = next_sample(b, v);
        }
        if (v->silent >= 4)
            v->envelope.phase = ENVELOPE_OFF;
        if (v->envelope.phase == ENVELOPE_OFF)
            return;
        float sample = between(v->window, (float)v->phase / ONE) * (float)envelope_next(&v->envelope) / ENVELOPE_FULL;
        for (int c = 0; c < 2; c++) {
            v->gain[c] += slide[c];
            v->last[c] = sample * v->gain[c];
            if (!v->placed)
                dry[2 * i + c] += v->last[c];
            if (echo)
                echo[2 * i + c] += v->last[c];
        }
        for (int c = 0; v->placed && c < s->speakers; c++) {
            v->around_gain[c] += (v->around_target[c] * group - v->around_gain[c]) / (float)(count - i);
            around[s->speakers * i + c] += sample * v->around_gain[c];
        }
    }
}

static float in_range(float v) { return v > 1 ? 1 : v < -1 ? -1 : v; }

static void mix_some(Synth *s, const float groups[GROUPS], float *out, int count) {
    float dry[2 * MOST_COUNT] = {0}, echo[2 * MOST_COUNT] = {0}, around[MOST_CHANNELS * MOST_COUNT];
    if (s->speakers != PLAIN_STEREO)
        memset(around, 0, sizeof around);
    for (int i = 0; i < SYNTH_VOICES; i++) {
        Voice *v = &s->voices[i];
        if (v->used && !v->waits)
            mix_voice(s, v, s->muted ? 0 : groups[s->bank_group[v->bank]], dry, v->note.echo || i < HALF ? echo : NULL, around, count);
    }
    for (int i = 0; i < count && s->tail_left; i++) {
        s->tail_left--;
        for (int c = 0; c < 2; c++)
            dry[2 * i + c] += s->tail[c] * (float)s->tail_left / TAIL;
    }
    if (s->speakers == PLAIN_STEREO) {
        reverb_mix(&s->reverb, echo, dry, count);
        for (int i = 0; i < 2 * count; i++)
            out[i] += in_range(dry[i]);
        return;
    }
    float back[2 * MOST_COUNT] = {0};
    reverb_mix(&s->reverb, echo, back, count);
    around_echo(s->speakers, back, around, count);
    for (int i = 0; i < count; i++)
        for (int c = 0; c < s->speakers; c++)
            out[s->speakers * i + c] += in_range(around[s->speakers * i + c] + (c < 2 ? dry[2 * i + c] + back[2 * i + c] : 0));
}

void synth_mix(Synth *s, const float groups[GROUPS], float *out, int count) {
    for (int done = 0; done < count; done += MOST_COUNT)
        mix_some(s, groups, out + s->speakers * done, least(count - done, MOST_COUNT));
}
