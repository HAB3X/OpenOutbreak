// Writes sound to a WAV file: 48,000 samples a second, 16 bits, of two channels or of surround (around.h).
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef struct WavFile {
    FILE *file;
    uint32_t bytes;
    int channels;
} WavFile;

bool wav_create(WavFile *wav, const char *path, int channels);
bool wav_write(WavFile *wav, const int16_t *samples, uint32_t count);
bool wav_close(WavFile *wav);                // false when anything could not be written
