#include "wav.h"

#include "groups.h"

#include <string.h>

enum { HEADER = 44 };
static uint32_t sample_size(const WavFile *w) { return (uint32_t)w->channels * sizeof(int16_t); }

static void put(uint8_t *to, uint32_t v, int bytes) {
    for (int i = 0; i < bytes; i++)
        to[i] = (uint8_t)(v >> 8 * i);
}

static bool write_header(WavFile *w) {
    uint8_t h[HEADER];
    memcpy(h, "RIFF....WAVEfmt ....................data", 40);
    put(h + 4, HEADER - 8 + w->bytes, 4);
    put(h + 16, 16, 4);
    put(h + 20, 1, 2);                       // plain samples
    put(h + 22, (uint32_t)w->channels, 2);
    put(h + 24, SOUND_RATE, 4);
    put(h + 28, SOUND_RATE * sample_size(w), 4);
    put(h + 32, sample_size(w), 2);
    put(h + 34, 16, 2);
    put(h + 40, w->bytes, 4);
    return fseek(w->file, 0, SEEK_SET) == 0 && fwrite(h, sizeof h, 1, w->file) == 1;
}

bool wav_create(WavFile *w, const char *path, int channels) {
    *w = (WavFile){.file = fopen(path, "wb"), .channels = channels};
    return w->file && write_header(w);
}

bool wav_write(WavFile *w, const int16_t *samples, uint32_t count) {
    w->bytes += count * sample_size(w);
    return fwrite(samples, sample_size(w), count, w->file) == count;
}

bool wav_close(WavFile *w) {
    bool good = !ferror(w->file) && write_header(w);
    return fclose(w->file) == 0 && good;
}
