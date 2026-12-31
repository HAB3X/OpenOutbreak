#include "picture_watch.h"

#include <stdio.h>
#include <stdlib.h>

#include "../platform/port.h"

enum { KEPT = LONGEST_FLASH + 2, LONG_ENOUGH = 140, LARGE_ENOUGH = 2500, MOST_SAVED = 400 };
enum { NOTHING, DARK, LIGHT };

static const char *folder;
static uint8_t *kept[KEPT];                 // the newest last
static int32_t kept_width, kept_height;
static int count, saved;

static int light_of(const uint8_t *dot) { return dot[0] + dot[1] + dot[2]; }

// What a dot does in the steps between the first picture and the last.
static uint8_t kind_of(uint8_t *const *pictures, int steps, size_t at) {
    int before = light_of(pictures[0] + at), after = light_of(pictures[steps + 1] + at);
    int low = before < after ? before : after, high = before > after ? before : after;
    bool dark = low > 24, light = true;
    for (int i = 1; i <= steps; i++) {
        int now = light_of(pictures[i] + at);
        dark &= now * 5 < low * 3;
        light &= now > 45 && now * 3 > high * 5;
    }
    return dark ? DARK : light ? LIGHT : NOTHING;
}

static bool is_cut(uint8_t *const *pictures, int steps, size_t dots) {
    size_t changed = 0;
    for (size_t i = 0; i < dots; i++)
        changed += abs(light_of(pictures[0] + i * 4) - light_of(pictures[steps + 1] + i * 4)) > 24;
    return changed > dots / 3;
}

// Takes the shape that begins at `start` out of the kinds, and measures it.
static Flash take_shape(uint8_t *kinds, int32_t *waiting, int32_t start, int32_t width, int32_t height) {
    uint8_t kind = kinds[start];
    Flash shape = {width, height, 0, 0, 0, kind == DARK};
    waiting[shape.dots++] = start;
    kinds[start] = NOTHING;
    for (int32_t next = 0; next < shape.dots; next++) {
        int32_t x = waiting[next] % width, y = waiting[next] / width;
        shape.left = x < shape.left ? x : shape.left;
        shape.right = x > shape.right ? x : shape.right;
        shape.top = y < shape.top ? y : shape.top;
        shape.bottom = y > shape.bottom ? y : shape.bottom;
        for (int32_t beside = 0; beside < 9; beside++) {
            int32_t nx = x + beside % 3 - 1, ny = y + beside / 3 - 1, at = ny * width + nx;
            if (nx >= 0 && ny >= 0 && nx < width && ny < height && kinds[at] == kind) {
                kinds[at] = NOTHING;
                waiting[shape.dots++] = at;
            }
        }
    }
    return shape;
}

bool find_flash(uint8_t *const *pictures, int steps, int32_t width, int32_t height, Flash *found) {
    size_t dots = (size_t)width * (size_t)height;
    if (is_cut(pictures, steps, dots))
        return false;
    uint8_t *kinds = malloc(dots);
    int32_t *waiting = malloc(dots * sizeof *waiting);
    if (!kinds || !waiting)
        stop_program("no memory to look at a picture");
    for (size_t i = 0; i < dots; i++)
        kinds[i] = kind_of(pictures, steps, i * 4);
    bool is_found = false;
    for (int32_t i = 0; i < width * height && !is_found; i++) {
        if (kinds[i] == NOTHING)
            continue;
        *found = take_shape(kinds, waiting, i, width, height);
        bool is_long = found->right - found->left >= LONG_ENOUGH || found->bottom - found->top >= LONG_ENOUGH;
        is_found = (is_long && found->dots >= LONG_ENOUGH) || found->dots >= LARGE_ENOUGH;
    }
    free(kinds);
    free(waiting);
    return is_found;
}

static void save(const uint8_t *dots, uint32_t step, int number) {
    char name[1024];
    snprintf(name, sizeof name, "%s/%06u-%d.ppm", folder, step, number);
    FILE *file = fopen(name, "wb");
    if (!file)
        stop_program("%s cannot be written", name);
    fprintf(file, "P6\n%d %d\n255\n", kept_width, kept_height);
    for (int64_t i = 0; i < (int64_t)kept_width * kept_height; i++)
        fwrite(dots + i * 4, 1, 3, file);
    fclose(file);
}

void picture_watch_start(const char *where) { folder = where; }

void picture_watch(const Graphics *graphics, GraphicsTexture *picture, int32_t width, int32_t height, uint32_t step) {
    if (!folder)
        return;
    if (width != kept_width || height != kept_height) {
        kept_width = width;
        kept_height = height;
        count = 0;
        for (int i = 0; i < KEPT; i++) {
            free(kept[i]);
            kept[i] = malloc((size_t)width * (size_t)height * 4);
            if (!kept[i])
                stop_program("no memory to watch the pictures");
        }
    }
    uint8_t *oldest = kept[0];
    for (int i = 1; i < KEPT; i++)
        kept[i - 1] = kept[i];
    kept[KEPT - 1] = oldest;
    graphics->read(picture, oldest);
    count++;
    for (int steps = 1; steps <= LONGEST_FLASH && count >= steps + 2; steps++) {
        Flash flash;
        uint8_t *const *first = kept + KEPT - steps - 2;
        if (!find_flash(first, steps, width, height, &flash))
            continue;
        log_line("flash: up to step %u, %d long, %s, %d dots, x %d to %d, y %d to %d", step - 1, steps, flash.is_dark ? "dark" : "light", flash.dots, flash.left,
                 flash.right, flash.top, flash.bottom);
        if (saved++ < MOST_SAVED)
            for (int i = 0; i < steps + 2; i++)
                save(first[i], step - 1, i);
        return;
    }
}
