#include "mpeg_video.h"

#include <stdlib.h>
#include <string.h>

#include "mpeg_blocks.h"
#include "mpeg_motion.h"
#include "mpeg_pieces.h"
#include "port.h"

// Kinds of pieces. 1 to LAST_STRIP are strips of the picture, one macroblock high, numbered from the top.
enum { PICTURE = 0x00, LAST_STRIP = 0xAF, SEQUENCE = 0xB3, EXTENSION = 0xB5 };
enum { SEQUENCE_EXTENSION = 1, PICTURE_EXTENSION = 8 };      // the first 4 bits of an extension
enum { KIND_I = 1, KIND_P = 2, KIND_B = 3 };
enum { LARGEST_SIDE = 2048 };
enum { OLDER, NEWER, BETWEEN, FRAMES };      // the two pictures others are built on, and one that nothing is built on

struct MpegVideo {
    MpegPieces pieces;
    const char *refusal;
    uint32_t faults;
    int32_t width, height, columns, lines;      // in dots; in macroblocks
    uint32_t rate, rate_divisor;
    uint8_t intra_weights[64], inter_weights[64];
    MpegFrame frames[FRAMES];
    int32_t kinds[FRAMES];
    bool started;                // a picture was begun
    bool newer_waits;            // the newest I or P is shown only after the B pictures that follow it in the file
    // The picture being decoded
    int32_t kind;
    int ranges[2][2];            // of the vectors: forward and backward, across and down
    bool extended;               // its second header has come
    int target;                  // the frame it goes to, or -1 before its first strip
};

// Gives the video up when it starts out as something this decoder does not know. Later it is damage: that picture is passed over.
static void refuse(MpegVideo *v, const char *why) {
    if (v->started)
        v->faults++;
    else
        v->refusal = why;
    v->kind = 0;
}

// ---- Headers (6.2) -------------------------------------------------------------------------------------------------------------

static void read_weights(MpegBits *bits, uint8_t weights[64]) {
    for (int i = 0; i < 64; i++)
        weights[mpeg_zigzag[i]] = (uint8_t)bits_take(bits, 8);
}

static void make_frames(MpegVideo *v) {
    for (int i = 0; i < FRAMES; i++) {
        MpegFrame *frame = &v->frames[i];
        frame->width = v->columns * 16;
        frame->height = v->lines * 16;
        size_t dots = (size_t)frame->width * (size_t)frame->height;
        frame->planes[0] = malloc(dots * 3 / 2);
        if (!frame->planes[0])
            stop_program("no memory for a movie of %d by %d dots", v->width, v->height);
        memset(frame->planes[0], 16, dots);                 // black
        memset(frame->planes[0] + dots, 128, dots / 2);
        frame->planes[1] = frame->planes[0] + dots;
        frame->planes[2] = frame->planes[1] + dots / 4;
    }
}

static void read_sequence(MpegVideo *v, MpegBits bits) {
    static const uint32_t rates[16][2] = {{0, 0}, {24000, 1001}, {24, 1}, {25, 1}, {30000, 1001}, {30, 1}, {50, 1}, {60000, 1001}, {60, 1}};
    int32_t width = (int32_t)bits_take(&bits, 12), height = (int32_t)bits_take(&bits, 12);
    bits_skip(&bits, 4);                 // the shape of a dot
    const uint32_t *rate = rates[bits_take(&bits, 4)];
    bits_skip(&bits, 18 + 1 + 10 + 1);   // bits a second, and the size of the buffer a decoder needs
    memset(v->inter_weights, 16, sizeof v->inter_weights);
    if (!bits_take(&bits, 1)) {
        refuse(v, "it uses the standard's own weights, which no movie of the games does");
        return;
    }
    read_weights(&bits, v->intra_weights);
    if (bits_take(&bits, 1))
        read_weights(&bits, v->inter_weights);
    if (width == 0 || height == 0 || width % 2 || height % 2 || width > LARGEST_SIDE || height > LARGEST_SIDE || rate[0] == 0) {
        refuse(v, "its size or its number of pictures a second makes no sense");
    } else if (v->width && (width != v->width || height != v->height)) {
        refuse(v, "its size changes on the way");
    } else if (!v->width) {
        v->width = width;
        v->height = height;
        v->columns = (width + 15) / 16;
        v->lines = (height + 15) / 16;
        v->rate = rate[0];
        v->rate_divisor = rate[1];
        make_frames(v);
    }
}

static void read_extension(MpegVideo *v, MpegBits bits) {
    uint32_t which = bits_take(&bits, 4);
    if (which == SEQUENCE_EXTENSION) {
        bits_skip(&bits, 8);                      // how much of the standard a decoder must know
        bool progressive = bits_take(&bits, 1);
        uint32_t colour = bits_take(&bits, 2), larger = bits_take(&bits, 4);
        if (!progressive || colour != 1 || larger != 0)
            refuse(v, "it is interlaced, has colour at full size, or is over 4,095 dots wide");
    } else if (which == PICTURE_EXTENSION && v->kind) {
        for (int i = 0; i < 4; i++) {
            int range = (int)bits_take(&bits, 4);
            v->ranges[i / 2][i % 2] = range;
            // 15 stands for "not used"
            if ((range < 1 || range > 9) && (range != 15 || v->kind > KIND_I + i / 2)) {
                v->faults++;
                v->kind = 0;
                return;
            }
        }
        // In order: averages of 8 bits, a whole picture, two marks for showing it by halves, prediction by whole pictures, no vectors
        // for damaged places, the scales of table 7-6, the words of table B.15, zigzag, no half shown twice, colour by whole pictures.
        if (bits_take(&bits, 13) != 0x6B3) {
            refuse(v, "it is written in a way that no movie of the games is");
            return;
        }
        v->extended = true;
    }
}

static void read_picture(MpegVideo *v, MpegBits bits) {
    bits_skip(&bits, 10);                         // its place among its neighbours, which the kinds give as well
    v->kind = (int32_t)bits_take(&bits, 3);
    v->extended = false;
    v->target = -1;
    if (v->kind < KIND_I || v->kind > KIND_B) {
        v->faults++;
        v->kind = 0;                              // its strips are passed over
    }
}

// ---- Strips and macroblocks (6.2.4, 6.2.5) ---------------------------------------------------------------------------------------

typedef struct Strip {
    MpegBits bits;
    int scale;                   // how coarse the frequencies are
    int averages[3];             // the last block's, for each plane
    MpegVector vectors[2];       // the last ones, forward and backward
    unsigned directions;         // of the last macroblock: MB_FORWARD, MB_BACKWARD
} Strip;

static int scale_of(uint32_t code) {        // table 7-6; 0 is not allowed
    static const uint8_t scales[32] = {0,  1,  2,  3,  4,  5,  6,  7,  8,  10, 12, 14, 16, 18, 20,  22,
                                       24, 28, 32, 36, 40, 44, 48, 52, 56, 64, 72, 80, 88, 96, 104, 112};
    return scales[code];
}

static void reset_averages(Strip *s) { s->averages[0] = s->averages[1] = s->averages[2] = 128; }

static void predict(MpegVideo *v, const Strip *s, int x, int y) {
    const MpegFrame *to = &v->frames[v->target];
    bool forward = s->directions & MB_FORWARD, inside = true;
    // A P picture goes into the older frame's place only when it begins, so its forward one is the newest.
    if (forward)
        inside &= motion_predict(&v->frames[v->kind == KIND_B ? OLDER : NEWER], to, x, y, s->vectors[0], false);
    if (s->directions & MB_BACKWARD)
        inside &= motion_predict(&v->frames[NEWER], to, x, y, s->vectors[1], forward);
    v->faults += !inside;
}

// A macroblock the file leaves out: in a P picture the same as before, in a B picture moved like the last one.
static bool skip_macroblock(MpegVideo *v, Strip *s, int x, int y) {
    reset_averages(s);
    if (v->kind == KIND_P) {
        s->directions = MB_FORWARD;
        s->vectors[0] = (MpegVector){0, 0};
    }
    if (v->kind == KIND_I || s->directions == 0)
        return false;
    predict(v, s, x, y);
    return true;
}

static bool read_blocks(MpegVideo *v, Strip *s, bool intra, unsigned pattern, int x, int y) {
    const MpegCodes *codes = mpeg_codes();
    const MpegFrame *to = &v->frames[v->target];
    for (int i = 0; i < 6; i++) {
        if (!(pattern & 32u >> i))
            continue;
        int plane = i < 4 ? 0 : i - 3, stride = plane ? to->width / 2 : to->width;
        int across = plane ? x / 2 : x + i % 2 * 8, down = plane ? y / 2 : y + i / 2 * 8;
        uint8_t *place = to->planes[plane] + (ptrdiff_t)down * stride + across;
        MpegBlock block;
        if (intra) {
            const MpegCodeTable *sizes = plane ? &codes->chroma_size : &codes->luma_size;
            if (!block_read_intra(&s->bits, sizes, &s->averages[plane], v->intra_weights, s->scale, &block))
                return false;
            block_put(&block, place, stride);
        } else {
            if (!block_read_inter(&s->bits, v->inter_weights, s->scale, &block))
                return false;
            block_add(&block, place, stride);
        }
    }
    return true;
}

static bool read_macroblock(MpegVideo *v, Strip *s, int x, int y) {
    const MpegCodes *codes = mpeg_codes();
    MpegCode kind = code_take(&s->bits, &codes->kind[v->kind]);
    unsigned brings = (unsigned)kind.value;
    if (kind.length == 0)
        return false;
    if (brings & MB_QUANTISER && (s->scale = scale_of(bits_take(&s->bits, 5))) == 0)
        return false;
    s->directions = brings & (MB_FORWARD | MB_BACKWARD);
    for (int i = 0; i < 2; i++)
        if (s->directions & (i ? MB_BACKWARD : MB_FORWARD) && !motion_read(&s->bits, v->ranges[i], &s->vectors[i]))
            return false;
    if (brings & MB_INTRA) {
        s->vectors[0] = s->vectors[1] = (MpegVector){0, 0};
        return read_blocks(v, s, true, 63, x, y);
    }
    reset_averages(s);
    if (s->directions == 0) {                 // only in a P picture: not moved
        s->directions = MB_FORWARD;
        s->vectors[0] = (MpegVector){0, 0};
    }
    predict(v, s, x, y);
    if (!(brings & MB_PATTERN))
        return true;
    MpegCode pattern = code_take(&s->bits, &codes->pattern);
    // The word for "no block at all" is only for other kinds of colour.
    return pattern.length != 0 && pattern.value != 0 && read_blocks(v, s, false, (unsigned)pattern.value, x, y);
}

// How many macroblocks on the next one is; 0 when the bits are damaged.
static int read_increment(MpegBits *bits, int most) {
    for (int sum = 0; sum <= most; sum += 33) {
        MpegCode code = code_take(bits, &mpeg_codes()->increment);
        if (code.length == 0)
            return 0;
        if (code.value != INCREMENT_ESCAPE)
            return sum + code.value;
    }
    return 0;
}

static bool read_strip(MpegVideo *v, MpegBits bits, int line) {
    Strip s = {.bits = bits};
    reset_averages(&s);
    s.scale = scale_of(bits_take(&s.bits, 5));
    if (s.scale == 0 || bits_take(&s.bits, 1))       // the bit announces notes for decoders, which the games' movies have not
        return false;
    int column = -1;
    do {
        int increment = read_increment(&s.bits, v->columns), next = column + increment;
        if (increment == 0 || next >= v->columns)
            return false;
        if (column >= 0)                             // before the first one nothing is left out: the strip starts there
            while (++column < next)
                if (!skip_macroblock(v, &s, column * 16, line * 16))
                    return false;
        column = next;
        if (!read_macroblock(v, &s, column * 16, line * 16))
            return false;
    } while (bits_peek(&s.bits, 23) != 0);
    return s.bits.at <= 8 * s.bits.size;
}

// ---- Pictures and their order ----------------------------------------------------------------------------------------------------

static void copy_frame(const MpegFrame *from, const MpegFrame *to) {
    memcpy(to->planes[0], from->planes[0], (size_t)from->width * (size_t)from->height * 3 / 2);
}

static void begin_picture(MpegVideo *v) {
    v->started = true;
    v->target = v->kind == KIND_B ? BETWEEN : OLDER;
    v->kinds[v->target] = v->kind;
    // What a damaged file leaves out then shows the picture before.
    copy_frame(&v->frames[NEWER], &v->frames[v->target]);
}

static void show(const MpegVideo *v, int frame, MpegPicture *picture) {
    const MpegFrame *f = &v->frames[frame];
    *picture = (MpegPicture){
        .width = v->width, .height = v->height, .kind = v->kinds[frame],
        .planes = {f->planes[0], f->planes[1], f->planes[2]}, .strides = {f->width, f->width / 2, f->width / 2},
        .rate = v->rate, .rate_divisor = v->rate_divisor,
    };
}

// The picture being decoded is complete. True when one can be shown.
static bool end_picture(MpegVideo *v, MpegPicture *picture) {
    if (v->target < 0)
        return false;
    int done = v->target;
    v->target = -1;
    v->kind = 0;
    if (done == BETWEEN) {
        show(v, BETWEEN, picture);
        return true;
    }
    MpegFrame frame = v->frames[OLDER];
    int32_t kind = v->kinds[OLDER];
    v->frames[OLDER] = v->frames[NEWER];
    v->kinds[OLDER] = v->kinds[NEWER];
    v->frames[NEWER] = frame;
    v->kinds[NEWER] = kind;
    bool waited = v->newer_waits;
    v->newer_waits = true;
    if (waited)
        show(v, OLDER, picture);
    return waited;
}

static void read_piece(MpegVideo *v, uint8_t kind, MpegBits piece) {
    if (kind == SEQUENCE) {
        read_sequence(v, piece);
    } else if (kind == EXTENSION) {
        read_extension(v, piece);
    } else if (kind == PICTURE) {
        read_picture(v, piece);
    } else if (kind <= LAST_STRIP && v->width && v->kind) {
        if (!v->extended) {
            refuse(v, "it is MPEG-1");
            return;
        }
        if (v->target < 0)
            begin_picture(v);
        v->faults += kind > v->lines || !read_strip(v, piece, kind - 1);
    }
}

bool mpeg_next(MpegVideo *v, MpegPicture *picture) {
    uint8_t kind;
    MpegBits piece;
    while (!v->refusal && pieces_next(&v->pieces, &kind, &piece)) {
        bool strip = kind != PICTURE && kind <= LAST_STRIP;
        bool ready = !strip && end_picture(v, picture);
        read_piece(v, kind, piece);
        if (ready)
            return true;
    }
    if (v->refusal)
        return false;
    if (end_picture(v, picture))
        return true;
    bool last = v->newer_waits;
    v->newer_waits = false;
    if (last)
        show(v, NEWER, picture);
    return last;
}

MpegVideo *mpeg_open(ByteSource source, void *context) {
    MpegVideo *v = calloc(1, sizeof *v);
    if (!v)
        stop_program("no memory for a movie");
    pieces_start(&v->pieces, source, context);
    v->target = -1;
    return v;
}

void mpeg_close(MpegVideo *v) {
    if (!v)
        return;
    pieces_end(&v->pieces);
    for (int i = 0; i < FRAMES; i++)
        free(v->frames[i].planes[0]);
    free(v);
}

uint32_t mpeg_faults(const MpegVideo *v) { return v->faults; }
const char *mpeg_refusal(const MpegVideo *v) { return v->refusal; }
