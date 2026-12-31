#include "mpeg_motion.h"

static bool read_part(MpegBits *bits, int range, int *part) {
    MpegCode code = code_take(bits, &mpeg_codes()->motion);
    if (code.length == 0)
        return false;
    int step = 1 << (range - 1), change = code.value;
    if (step > 1 && change != 0) {
        int size = change < 0 ? -change : change;
        size = (size - 1) * step + (int)bits_take(bits, (unsigned)range - 1) + 1;
        change = change < 0 ? -size : size;
    }
    int limit = 16 * step, sum = *part + change;      // past either end it goes on at the other
    *part = sum < -limit ? sum + 2 * limit : sum >= limit ? sum - 2 * limit : sum;
    return true;
}

bool motion_read(MpegBits *bits, const int range[2], MpegVector *vector) {
    return read_part(bits, range[0], &vector->across) && read_part(bits, range[1], &vector->down);
}

// Copies a square. A place between dots is the mean of the two or four around it, halves rounded up (7.6.4).
static void copy(const uint8_t *from, uint8_t *to, int stride, int size, bool half_across, bool half_down, bool average) {
    const int right = half_across, below = half_down ? stride : 0;
    for (int y = 0; y < size; y++, from += stride, to += stride) {
        uint8_t line[16];
        if (half_across && half_down)
            for (int x = 0; x < size; x++)
                line[x] = (uint8_t)((from[x] + from[x + 1] + from[x + stride] + from[x + stride + 1] + 2) >> 2);
        else
            for (int x = 0; x < size; x++)       // on a whole dot both are the same one
                line[x] = (uint8_t)((from[x] + from[x + right + below] + 1) >> 1);
        for (int x = 0; x < size; x++)
            to[x] = average ? (uint8_t)((to[x] + line[x] + 1) >> 1) : line[x];
    }
}

// Moves a square's place, in half dots, to the nearest inside a plane.
static bool keep_inside(int *place, int size, int plane) {
    int most = 2 * (plane - size), asked = *place;
    *place = asked < 0 ? 0 : asked > most ? most : asked;
    return *place == asked;
}

bool motion_predict(const MpegFrame *from, const MpegFrame *to, int x, int y, MpegVector vector, bool average) {
    bool inside = true;
    for (int i = 0; i < 3; i++) {
        int part = i ? 2 : 1, size = 16 / part, stride = from->width / part;
        // The colour planes have half the dots: half the vector, cut off towards 0.
        int across = 2 * x / part + vector.across / part, down = 2 * y / part + vector.down / part;
        inside &= keep_inside(&across, size, stride);
        inside &= keep_inside(&down, size, from->height / part);
        const uint8_t *place = from->planes[i] + (ptrdiff_t)(down >> 1) * stride + (across >> 1);
        copy(place, to->planes[i] + (ptrdiff_t)(y / part) * stride + x / part, stride, size, across & 1, down & 1, average);
    }
    return inside;
}
