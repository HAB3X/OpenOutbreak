#include "driver.h"

#include <string.h>

enum {
    NOTE = 0x80, VOLUME = 0xE0, PROGRAM = 0xE2, UNTIL_SILENT = 0xFE, END = 0xFF,       // commands; below NOTE is a wait
    KEY_OF_NOTE_0 = 12, FULL_VOLUME = 127, MOST_COMMANDS = 256,
};

void driver_open(Driver *d) {
    memset(d, 0, sizeof *d);
    synth_open(&d->synth);
}

void driver_close(Driver *d) { synth_close(&d->synth); }

void driver_set_bank(Driver *d, int bank, Bank with) {
    memset(d->sounds[bank], 0, sizeof d->sounds[bank]);
    synth_set_bank(&d->synth, bank, with);
}

static int in_range(int v, int most) { return v < 0 ? 0 : v > most ? most : v; }

// ---- What the game asks for --------------------------------------------------------------------------------------------------------------

// A free channel, the last one first. With none, the oldest of the least important sounds gives way, if the new one matters more.
static PlayingSound *choose_channel(PlayingSound *sounds, int priority) {
    for (int c = SYNTH_CHANNELS - 1; c >= 0; c--)
        if (!sounds[c].playing)
            return &sounds[c];
    PlayingSound *chosen = NULL;
    int highest = priority ? priority - 1 : 0;
    uint32_t oldest = 0;
    for (int c = SYNTH_CHANNELS - 1; c >= 0; c--)
        if (sounds[c].priority <= highest && sounds[c].age > oldest) {
            chosen = &sounds[c];
            oldest = chosen->age;
            highest = chosen->priority;
        }
    return chosen;
}

void driver_play(Driver *d, SoundName name, SoundLook look) {
    uint32_t at;
    int priority;
    if (name.bank >= SYNTH_BANKS || !bank_sound(&d->synth.banks[name.bank], name.sound, &at, &priority))
        return;
    PlayingSound *sounds = d->sounds[name.bank], *chosen = choose_channel(sounds, priority);
    if (!chosen)
        return;
    for (int c = 0; c < SYNTH_CHANNELS; c++) {
        const SoundName *other = &sounds[c].name;
        if (sounds[c].playing && ((name.ends_bank && other->ends_bank) || (name.ends_sound && other->ends_sound && other->sound == name.sound) ||
                                  (name.ends_id && other->ends_id && other->id == name.id)))
            sounds[c].stops = true;
    }
    *chosen = (PlayingSound){
        .playing = true, .name = name, .priority = priority, .at = at, .volume = look.volume, .pan = look.pan, .bend = look.bend,
        .program = look.program, .from = look.from, .own_volume = FULL_VOLUME,
    };
}

static bool is_named(const PlayingSound *s, SoundName name) { return s->playing && s->name.sound == name.sound && s->name.id == name.id; }

void driver_change(Driver *d, SoundName name, SoundLook look) {
    for (int c = 0; name.bank < SYNTH_BANKS && c < SYNTH_CHANNELS; c++) {
        PlayingSound *s = &d->sounds[name.bank][c];
        if (!is_named(s, name))
            continue;
        if (look.volume >= 0)
            s->volume = look.volume;
        if (look.pan >= 0)
            s->pan = look.pan;
        if (look.bend >= 0)
            s->bend = look.bend;
        s->from = look.from;
    }
}

void driver_stop(Driver *d, SoundName name) {
    for (int c = 0; name.bank < SYNTH_BANKS && c < SYNTH_CHANNELS; c++)
        if (is_named(&d->sounds[name.bank][c], name))
            d->sounds[name.bank][c].stops = true;
}

void driver_stop_bank(Driver *d, int bank) {
    for (int c = 0; c < SYNTH_CHANNELS; c++)
        d->sounds[bank][c].stops = d->sounds[bank][c].playing;
}

bool driver_plays(const Driver *d, SoundName name) {
    for (int c = 0; name.bank < SYNTH_BANKS && c < SYNTH_CHANNELS; c++)
        if (is_named(&d->sounds[name.bank][c], name))
            return true;
    return false;
}

// ---- A sound's own commands ----------------------------------------------------------------------------------------------------------------

typedef struct Place {
    Driver *driver;
    int bank, channel;
} Place;

static int byte_at(const Place *p, uint32_t at) {
    const Bank *b = &p->driver->synth.banks[p->bank];
    return at < b->sounds_size ? b->sounds[at] : END;
}

static void end_sound(const Place *p, PlayingSound *s) {
    synth_silence(&p->driver->synth, p->bank, p->channel);
    s->playing = false;
}

static void set_channel(const Place *p, const PlayingSound *s) {
    SynthChannel *c = &p->driver->synth.channels[p->bank][p->channel];
    c->volume = in_range(s->own_volume * s->volume / FULL_VOLUME, 127);
    c->pan = in_range(s->pan, 127);
    c->bend = in_range(s->bend, 0x3FFF);
    c->from = s->from;
}

// Takes the sound's commands up to its next wait. `sounding`: its channel had a voice before this tick.
static void take_commands(const Place *p, PlayingSound *s, bool sounding) {
    for (int n = 0; n < MOST_COMMANDS; n++) {
        int command = byte_at(p, s->at), value = byte_at(p, s->at + 1);
        if (command < NOTE) {
            // One byte when the next has its top bit set, and is a command of its own; else two.
            s->wait = value & 0x80 ? command * 4 + 3 : command + (value << 7);
            s->at += value & 0x80 ? 1 : 2;
            return;
        }
        if (command < VOLUME) {
            int velocity = value;
            s->at += 2;
            if (value & 0x80)                // a name for the note comes first; nothing uses it
                velocity = byte_at(p, s->at++);
            s->since_note = 0;
            synth_note(&p->driver->synth, p->bank, p->channel, (command & 0x7F) + KEY_OF_NOTE_0, velocity & 0x7F);
            continue;
        }
        bool quiet = !sounding && s->since_note != 0;
        if (command == VOLUME) {
            s->own_volume = value;
        } else if (command == PROGRAM) {
            p->driver->synth.channels[p->bank][p->channel].program = in_range(value + s->program, 127);
        } else if (command == UNTIL_SILENT && value == 0) {
            if (!quiet)
                return;
        } else if (command == END) {
            if (quiet)
                end_sound(p, s);
            return;
        } else {
            p->driver->unknown_command = (uint8_t)command;
            break;
        }
        s->at += 2;
    }
    end_sound(p, s);
}

static void step(const Place *p, PlayingSound *s, bool sounding) {
    if (s->stops) {
        // A sound that waits for its note to end goes on behind the wait, where it lets the note go. Any other is cut off.
        if (byte_at(p, s->at) != UNTIL_SILENT || byte_at(p, s->at + 1) != 0) {
            end_sound(p, s);
            return;
        }
        s->at += 2;
        s->stops = false;
    }
    s->age++;
    s->since_note++;
    if (s->wait)
        s->wait--;
    else
        take_commands(p, s, sounding);
    if (s->playing)
        set_channel(p, s);
}

static void tick(Driver *d) {
    bool sounding[SYNTH_BANKS][SYNTH_CHANNELS];
    for (int b = 0; b < SYNTH_BANKS; b++)
        for (int c = 0; c < SYNTH_CHANNELS; c++)
            sounding[b][c] = d->sounds[b][c].playing && synth_sounds(&d->synth, b, c);
    for (int b = 0; b < SYNTH_BANKS; b++)
        for (int c = 0; c < SYNTH_CHANNELS; c++)
            if (d->sounds[b][c].playing)
                step(&(Place){d, b, c}, &d->sounds[b][c], sounding[b][c]);
    synth_tick(&d->synth);
}

void driver_mix(Driver *d, const float groups[GROUPS], float *out, int count) {
    while (count > 0) {
        if (d->until_tick == 0) {
            tick(d);
            d->until_tick = DRIVER_TICK;
        }
        int some = count < d->until_tick ? count : d->until_tick;
        synth_mix(&d->synth, groups, out, some);
        d->until_tick -= some;
        out += d->synth.speakers * some;
        count -= some;
    }
}
