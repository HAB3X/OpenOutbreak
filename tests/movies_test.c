// Decodes movies to their end and compares each with what its own header, written by CRI's tool, says of it.
//
//     movies-test [--damaged] [--pictures FIRST COUNT FILE] [--light FILE] LIST
//
// Each line of LIST is a movie: a file, a tab, where in it the movie starts, a tab, its size. With --damaged only the decoder's own
// safety is tested, so any result will do. --pictures writes some pictures of the first movie to a file, Y then Cb then Cr.
// --light writes, for each movie, the brightest dot that each of its rows and then each of its columns has in any picture: black bars stay near 16.
#include "../platform/movie_file.h"
#include "../platform/port.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { HEADER = 2048, PICTURE_COUNT = HEADER + 0xC0, SIZE_BYTES = HEADER + 0x1DC };      // in CRI's header, the file's second 2,048 bytes

void stop_program(const char *format, ...) {
    va_list values;
    va_start(values, format);
    vfprintf(stderr, format, values);
    va_end(values);
    exit(3);
}

typedef struct Part {
    FILE *file;
    size_t left;
} Part;

static size_t read_part(void *context, uint8_t *to, size_t size) {
    Part *part = context;
    size_t got = fread(to, 1, size < part->left ? size : part->left, part->file);
    part->left -= got;
    return got;
}

static double seconds(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

static void write_picture(const MpegPicture *p, FILE *to) {
    for (int i = 0; i < 3; i++)
        for (int y = 0; y < p->height / (i ? 2 : 1); y++)
            fwrite(p->planes[i] + (ptrdiff_t)y * p->strides[i], 1, (size_t)p->width / (i ? 2 : 1), to);
}

// Two lines of numbers for each movie: rows, columns.
static FILE *light;
static uint8_t brightest[2][4096];

static void look_for_light(const MpegPicture *p) {
    for (int y = 0; y < p->height; y++)
        for (int x = 0; x < p->width; x++) {
            uint8_t here = p->planes[0][(ptrdiff_t)y * p->strides[0] + x];
            brightest[0][y] = here > brightest[0][y] ? here : brightest[0][y];
            brightest[1][x] = here > brightest[1][x] ? here : brightest[1][x];
        }
}

static void write_light(const MpegPicture *p) {
    for (int way = 0; way < 2; way++)
        for (int i = 0, last = (way ? p->width : p->height) - 1; i <= last; i++)
            fprintf(light, "%d%c", brightest[way][i], i == last ? '\n' : ' ');
    memset(brightest, 0, sizeof brightest);
}

static uint32_t pictures, first, count;
static double time_taken;
static FILE *out;

// Whether the movie is whole and as its header says.
static bool check_movie(const char *path, long long start, size_t size) {
    uint8_t header[2 * HEADER] = {0};
    Part part = {fopen(path, "rb"), size};
    if (!part.file || fseeko(part.file, start, SEEK_SET) != 0) {
        printf("FAIL %s cannot be read\n", path);
        exit(2);
    }
    size_t header_size = fread(header, 1, sizeof header, part.file);
    fseeko(part.file, start, SEEK_SET);
    MovieFile file;
    movie_file_start(&file, read_part, &part);
    MpegVideo *video = mpeg_open(movie_file_video, &file);
    MpegPicture picture = {0};
    uint32_t number = 0;
    double began = seconds();
    for (; mpeg_next(video, &picture); number++) {
        if (out && number >= first && number < first + count)
            write_picture(&picture, out);
        if (light)
            look_for_light(&picture);
    }
    if (light)
        write_light(&picture);
    time_taken += seconds() - began;
    pictures += number;
    uint32_t promised = (uint32_t)header[PICTURE_COUNT] | (uint32_t)header[PICTURE_COUNT + 1] << 8 | (uint32_t)header[PICTURE_COUNT + 2] << 16;
    const uint8_t *s = header + SIZE_BYTES;
    int width = s[0] << 4 | s[1] >> 4, height = (s[1] & 15) << 8 | s[2];
    bool good = header_size == sizeof header && !mpeg_refusal(video) && mpeg_faults(video) == 0 && number == promised &&
                picture.width == width && picture.height == height && part.left < 2 * HEADER;
    if (!good)
        printf("%s at %lld: %u pictures of %u, %d by %d of %d by %d, %u faults%s%s\n", path, start, number, promised, picture.width,
               picture.height, width, height, mpeg_faults(video), mpeg_refusal(video) ? ", refused: " : "",
               mpeg_refusal(video) ? mpeg_refusal(video) : "");
    mpeg_close(video);
    fclose(part.file);
    return good;
}

int main(int argument_count, char **arguments) {
    bool damaged = false;
    int at = 1;
    if (at < argument_count && strcmp(arguments[at], "--damaged") == 0)
        damaged = at++;
    if (at + 3 < argument_count && strcmp(arguments[at], "--pictures") == 0) {
        first = (uint32_t)atoi(arguments[at + 1]);
        count = (uint32_t)atoi(arguments[at + 2]);
        out = fopen(arguments[at + 3], "wb");
        at += 4;
    }
    if (at + 1 < argument_count && strcmp(arguments[at], "--light") == 0) {
        light = fopen(arguments[at + 1], "w");
        at += 2;
    }
    FILE *list = at < argument_count ? fopen(arguments[at], "r") : NULL;
    if (!list)
        return 2;
    char path[1024];
    long long start;
    size_t size;
    int movies = 0, bad = 0;
    if (damaged && !freopen("/dev/null", "w", stdout))
        return 2;
    while (fscanf(list, "%1023[^\t]\t%lld\t%zu\n", path, &start, &size) == 3) {
        bad += !check_movie(path, start, size);
        movies++;
    }
    fprintf(stderr, "movies: %d, %d not as their headers say, %u pictures, %.0f a second\n", movies, bad, pictures, pictures / time_taken);
    if ((out && fclose(out) != 0) || (light && fclose(light) != 0))
        return 2;
    return movies == 0 || (bad && !damaged);
}
