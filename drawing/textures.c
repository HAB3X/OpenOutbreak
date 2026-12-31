#include "textures.h"

#include <stdlib.h>
#include <string.h>

#include "../platform/port.h"
#include "decode.h"
#include "mod_textures.h"
#include "smaller_copies.h"

enum { SLOTS = ENGINE_TEXTURES + MENU_TEXTURES + 1 };

// One texture with one palette. A texture that is used with several palettes has several of these.
typedef struct Kept {
    struct Kept *next;
    uint32_t handle, palette_sent;
    TextureSource source;                       // as the game last asked for it
    uint64_t content;                           // a number made from its dots, colours and size
    bool sent_again;                            // by the game, and not looked at since
    TextureUse uses[2];                         // without and with smaller copies; each made when it is asked for
    const EnglishPicture *english;              // what is known of its words
    ModTexture *mod;                            // a player's picture for it
    TextureUse mod_use;                         // when that is on the card
    uint64_t mod_bytes;
} Kept;

static Kept *kept[SLOTS];                       // by the texture's number
static uint32_t palette_sent[SLOTS];            // goes up each time the game sends the palette again
static GraphicsTexture **unwanted;
static uint32_t unwanted_count, unwanted_room;

void texture_free_later(GraphicsTexture *texture) {
    if (unwanted_count == unwanted_room) {
        unwanted_room = unwanted_room ? unwanted_room * 2 : 64;
        unwanted = realloc(unwanted, unwanted_room * sizeof *unwanted);
        if (!unwanted)
            stop_program("no memory for the list of textures to free");
    }
    unwanted[unwanted_count++] = texture;
}

void textures_picture_drawn(const Graphics *graphics) {
    for (uint32_t i = 0; i < unwanted_count; i++)
        graphics->free_texture(unwanted[i]);
    unwanted_count = 0;
    mod_textures_picture_drawn();
}

static void free_uses_later(Kept *gone) {
    for (int i = 0; i < 2; i++)
        if (gone->uses[i].texture)
            texture_free_later(gone->uses[i].texture);
    memset(gone->uses, 0, sizeof gone->uses);
    if (gone->mod_use.texture) {
        texture_free_later(gone->mod_use.texture);
        mod_texture_freed(gone->mod_bytes);
    }
    gone->mod_use = (TextureUse){0};
}

static uint32_t slot(uint32_t number) {
    if (number >= SLOTS)
        stop_program("the engine has no texture %u", number);
    return number;
}

// The game's side: what is in this place of the engine's lists is new. The game sends many textures again in every step though nothing in them has
// changed, so what was made from it is only looked at again (texture_get). What nobody asked for since the last time goes.
void GAME_CALL g_renderer_texture_sent(uint32_t texture) {
    for (Kept **at = &kept[slot(texture)]; *at;) {
        Kept *one = *at;
        if (!one->sent_again) {
            one->sent_again = true;
            at = &one->next;
            continue;
        }
        *at = one->next;
        free_uses_later(one);
        free(one);
    }
}

void GAME_CALL g_renderer_palette_sent(uint32_t palette) { palette_sent[slot(palette)]++; }

static const uint8_t *dots_at(uint32_t address, uint32_t size) {
    if (!size || !game_memory_has(address, size))
        stop_program("a texture of %u bytes at %08X is not in the game's memory, or has an unknown format", size, address);
    return game_pointer(address);
}

static uint32_t palette_bytes(const TextureSource *source) {
    return format_has_palette(source->format) ? texture_bytes(source->palette_format, source->format == FORMAT_8 ? 256 : 16, 1) : 0;
}

static uint64_t add_to_number(uint64_t number, const uint8_t *bytes, uint32_t count) {
    for (uint32_t i = 0; i < count; i += 8) {
        uint64_t eight = 0;
        memcpy(&eight, bytes + i, count - i < 8 ? count - i : 8);
        number = (number ^ eight) * 0x9E3779B97F4A7C15ull;
        number ^= number >> 32;
    }
    return number;
}

static uint64_t content_of(const TextureSource *source) {
    const int32_t form[4] = {source->width, source->height, source->format, source->palette_format};
    uint32_t dots = texture_bytes(source->format, source->width, source->height), palette = palette_bytes(source);
    uint64_t number = add_to_number(1, (const uint8_t *)form, sizeof form);
    number = add_to_number(number, dots_at(source->dots, dots), dots);
    return palette ? add_to_number(number, dots_at(source->palette, palette), palette) : number;
}

static const EnglishPicture *english_of(const TextureSource *source) {
    uint32_t size = texture_bytes(source->format, source->width, source->height);
    return english_picture_find(dots_at(source->dots, size), size, source->width, source->height);
}

// Pictures with words of ours stay ours
static ModTexture *mod_of(const TextureSource *source, const EnglishPicture *english) {
    if (english || !format_has_palette(source->format))
        return NULL;
    return mod_texture_find(source->format, source->width, source->height, dots_at(source->dots, texture_bytes(source->format, source->width, source->height)),
                            source->palette_format, dots_at(source->palette, palette_bytes(source)));
}

static TextureUse make(const Graphics *graphics, const TextureSource *source, const EnglishPicture *english, bool with_copies) {
    const uint8_t *dots = dots_at(source->dots, texture_bytes(source->format, source->width, source->height)), *palette = NULL;
    if (format_has_palette(source->format))
        palette = dots_at(source->palette, palette_bytes(source));
    uint32_t count = (uint32_t)(source->width * source->height);
    uint8_t *colours = malloc(count * 4);
    if (!colours)
        stop_program("no memory to read a texture of %d by %d dots", source->width, source->height);
    decode_texture(source->format, dots, count, source->palette_format, palette, colours);
    if (english)
        english_picture_edit(english, &(Picture){source->width, source->height, colours});
    TextureUse made = {.holes = has_holes(colours, source->width, source->height)};
    int32_t copies = with_copies ? copies_of(source->width, source->height) : 1;
    if (copies > 1) {
        uint8_t *all = with_smaller_copies(colours, source->width, source->height, copies);
        if (!all)
            stop_program("no memory for the smaller copies of a texture of %d by %d dots", source->width, source->height);
        free(colours);
        colours = all;
    }
    made.texture = graphics->make_texture(source->width, source->height, copies, colours);
    free(colours);
    return made;
}

int32_t GAME_CALL g_renderer_dot_is_solid(uint32_t texture, int32_t x, int32_t y) {
    enum { HALF = 0x40 };                   // of 0x80, the PS2's number for solid
    const Kept *found = kept[slot(texture & 0xFFFF)];
    while (found && found->handle != texture)
        found = found->next;
    if (!found || x < 0 || y < 0 || x >= found->source.width || y >= found->source.height)
        return 0;
    // Dots of 4 bits come in pairs
    const TextureSource *s = &found->source;
    uint32_t first = (uint32_t)(y * s->width + (x & ~1)), before = first ? texture_bytes(s->format, (int32_t)first, 1) : 0;
    const uint8_t *palette = format_has_palette(s->format) ? dots_at(s->palette, texture_bytes(s->palette_format, s->format == FORMAT_8 ? 256 : 16, 1)) : NULL;
    uint8_t colours[2][4];
    decode_texture(s->format, dots_at(s->dots, texture_bytes(s->format, s->width, s->height)) + before, 2, s->palette_format, palette, colours[0]);
    return colours[x & 1][3] >= HALF;
}

TextureUse texture_get(const Graphics *graphics, const TextureSource *source, bool with_copies) {
    uint32_t n = slot(source->handle & 0xFFFF), sent = palette_sent[slot(source->handle >> 16)];
    Kept *found = kept[n];
    while (found && found->handle != source->handle)
        found = found->next;
    bool look_again = !found || found->sent_again || found->palette_sent != sent;
    if (!found) {
        found = malloc(sizeof *found);
        if (!found)
            stop_program("no memory for a texture's record");
        *found = (Kept){.next = kept[n], .handle = source->handle};
        kept[n] = found;
    }
    found->source = *source;
    if (look_again) {
        uint64_t content = content_of(source);
        if (content != found->content) {
            free_uses_later(found);
            found->english = english_of(source);
            found->mod = mod_of(source, found->english);
        }
        found->content = content;
        found->palette_sent = sent;
        found->sent_again = false;
    }
    TextureUse *use = &found->uses[with_copies];
    if (!use->texture)
        *use = make(graphics, source, found->english, with_copies);
    if (found->mod && !found->mod_use.texture) {
        int32_t width, height;
        GraphicsTexture *texture = mod_texture_get(graphics, found->mod, &width, &height, &found->mod_bytes);
        if (texture)
            found->mod_use = (TextureUse){texture, use->holes, (float)width / (float)source->width, (float)height / (float)source->height};
    }
    return found->mod_use.texture ? found->mod_use : *use;
}

const EnglishPicture *texture_english(const TextureSource *source) {
    for (Kept *found = kept[slot(source->handle & 0xFFFF)]; found; found = found->next)
        if (found->handle == source->handle)
            return found->english;
    return NULL;
}
