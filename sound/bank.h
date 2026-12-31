// A sound bank: short samples and what to do with them, in Sony's format for the PS2 (its header, "HD", and its samples, "BD") with
// Capcom's list of sounds ("TQ") beside it. The layout is in docs/SOUND.md. Everything read is checked, so a damaged bank is silent.
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct Bank {
    uint8_t *header, *samples, *sounds;      // our own copies, in one piece of memory that starts at `header`
    uint32_t header_size, samples_size, sounds_size;
    uint32_t programs, sets, tones, waves;   // where the header's four tables are
    uint32_t sound_count;
} Bank;

typedef struct BankPart {
    const uint8_t *data;
    uint32_t size;
} BankPart;

// One sample to play for a note, with everything the bank says about it
typedef struct BankNote {
    uint32_t start;                  // in the bank's samples
    uint32_t rate;                   // samples a second at the note it was recorded at
    int volume;                      // 0 to 0x4000
    int pan;                         // 0 left, 0x40 middle, 0x7F right
    int tuning;                      // from the sample's own pitch, in 1/128 of a semitone
    int bend_down, bend_up;          // how far the pitch bends at most, in the same unit
    uint16_t envelope[2];
    uint8_t priority;
    uint8_t half;                    // which half of the chip's voices it wants: 1 or 2, 0 for either
    bool echo;
} BankNote;

// Answers null, or why the bank cannot be used.
const char *bank_open(Bank *bank, BankPart header, BankPart samples, BankPart sounds);
void bank_close(Bank *bank);
// The samples that a note of a program plays, `most` at most; answers how many. `plain` is made false when the bank asks for something
// that no bank of the discs does and that is left out here (docs/SOUND.md).
int bank_find(const Bank *bank, int program, int key, int velocity, BankNote *notes, int most, bool *plain);
// Where the list of sounds has one sound's commands, and its priority; false when it has no such sound.
bool bank_sound(const Bank *bank, int number, uint32_t *at, int *priority);
