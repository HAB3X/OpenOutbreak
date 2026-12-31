#include "mod_textures.h"

#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#include "../platform/port.h"
#include "decode.h"
#include "packed_picture.h"
#include "texture_name.h"

enum State { ON_DISK, ASKED, READ, OF_NO_USE };

struct ModTexture {
    TextureName name;
    size_t rank;                            // in the list; the first counts
    char *path;
    enum State state;                       // this and the next two are under `lock`
    PackedPicture picture;                  // when READ
    ModTexture *next_asked;
};

enum {
    BYTES_A_PICTURE = 24 << 20,             // sent to the card while one picture is made, so that a new room does not hold it up
    MOST_ON_CARD = 1536u << 20,             // past this, new ones come without their largest copy: a quarter of the size
};

static ModTexture *mods;                    // sorted by name when the game starts
static size_t mod_count, mod_room;
static bool waits;
static uint64_t bytes_on_card, bytes_this_picture;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t work = PTHREAD_COND_INITIALIZER, done = PTHREAD_COND_INITIALIZER;
static ModTexture *first_asked, **next_place = &first_asked;

bool mod_textures_add(const char *name, const char *path) {
    ModTexture mod = {.rank = mod_count};
    if (!texture_name_read(name, &mod.name))
        return false;
    if (mod_count == mod_room) {
        mod_room = mod_room ? mod_room * 2 : 1024;
        mods = realloc(mods, mod_room * sizeof *mods);
    }
    mod.path = strdup(path);
    if (!mods || !mod.path)
        stop_program("no memory for the list of mods");
    mods[mod_count++] = mod;
    return true;
}

static int compare_names(const TextureName *a, const TextureName *b) {
    return a->dots != b->dots ? (a->dots < b->dots ? -1 : 1) : a->colours != b->colours ? (a->colours < b->colours ? -1 : 1) : 0;
}

static int compare(const void *a, const void *b) {
    const ModTexture *one = a, *other = b;
    int names = compare_names(&one->name, &other->name);
    return names ? names : one->rank < other->rank ? -1 : one->rank > other->rank;
}

static void *read_files(void *unused) {
    (void)unused;
    pthread_mutex_lock(&lock);
    for (;;) {
        while (!first_asked)
            pthread_cond_wait(&work, &lock);
        ModTexture *mod = first_asked;
        first_asked = mod->next_asked;
        if (!first_asked)
            next_place = &first_asked;
        pthread_mutex_unlock(&lock);
        const char *fault = NULL;
        PackedPicture picture = packed_picture_read(mod->path, &fault);
        if (fault)
            log_line("mods: %s: %s", mod->path, fault);
        pthread_mutex_lock(&lock);
        mod->picture = picture;
        mod->state = fault ? OF_NO_USE : READ;
        pthread_cond_broadcast(&done);
    }
    return NULL;
}

void mod_textures_start(bool wait) {
    waits = wait;
    if (!mod_count)
        return;
    qsort(mods, mod_count, sizeof *mods, compare);
    pthread_t thread;
    if (pthread_create(&thread, NULL, read_files, NULL) != 0)
        stop_program("no thread to read the pictures of mods");
    pthread_detach(thread);
    log_line("mods: %zu pictures", mod_count);
}

ModTexture *mod_texture_find(int32_t format, int32_t width, int32_t height, const uint8_t *dots, int32_t palette_format, const uint8_t *palette) {
    TextureName name;
    if (!mod_count || palette_format != FORMAT_32 || !texture_name(format, width, height, dots, palette, &name))
        return NULL;
    size_t from = 0, to = mod_count;                      // the first that is not before it
    while (from < to) {
        size_t middle = (from + to) / 2;
        if (compare_names(&mods[middle].name, &name) < 0)
            from = middle + 1;
        else
            to = middle;
    }
    return from < mod_count && compare_names(&mods[from].name, &name) == 0 ? &mods[from] : NULL;
}

GraphicsTexture *mod_texture_get(const Graphics *graphics, ModTexture *mod, int32_t *width, int32_t *height, uint64_t *bytes) {
    pthread_mutex_lock(&lock);
    if (mod->state == ON_DISK) {
        mod->state = ASKED;
        mod->next_asked = NULL;
        *next_place = mod;
        next_place = &mod->next_asked;
        pthread_cond_signal(&work);
    }
    while (waits && mod->state == ASKED)
        pthread_cond_wait(&done, &lock);
    bool ready = mod->state == READ && (waits || bytes_this_picture < BYTES_A_PICTURE);
    PackedPicture picture = mod->picture;
    if (ready) {
        mod->picture = (PackedPicture){0};
        mod->state = ON_DISK;                             // for the next time the game sends it
    }
    pthread_mutex_unlock(&lock);
    if (!ready)
        return NULL;
    if (bytes_on_card > MOST_ON_CARD)
        packed_picture_drop_largest(&picture);
    GraphicsTexture *made = packed_picture_to_card(graphics, &picture, bytes);
    *width = picture.width;
    *height = picture.height;
    packed_picture_free(&picture);
    bytes_on_card += *bytes;
    bytes_this_picture += *bytes;
    return made;
}

void mod_texture_freed(uint64_t bytes) { bytes_on_card -= bytes; }

void mod_textures_picture_drawn(void) { bytes_this_picture = 0; }
