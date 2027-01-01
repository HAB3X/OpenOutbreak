#include "draw.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../drawing/contrast.h"
#include "../drawing/disc_pictures.h"
#include "../drawing/seeing.h"
#include "../drawing/shapes.h"
#include "../drawing/textures.h"
#include "../drawing/renderer.h"
#include "../drawing/smaller_copies.h"
#include "../platform/port.h"
#include "../platform/prompt.h"
#include "../platform/window.h"
#include "larger_pages.h"

enum { MENU_WIDTH = 640, FULL = 0x80 };
static const uint32_t IN_FRONT = 0xFFFFFFFF;                 // the game's menus lie there too (drawing/depth.h)
static float solidity = 1;

const WordsLook PLAIN_WORDS = {{.letters = LETTERS_TEXT, .colour = {0xFF, 0xFF, 0xFF, FULL}, .edge = {0x04, 0x04, 0x10, 0x60}}, 1};
const WordsLook KEY_WORDS = {{.letters = LETTERS_TEXT, .colour = {0xFF, 0xFF, 0xFF, FULL}, .edge = {0x00, 0x28, 0x50, FULL}}, 1};      // the rows of keys before a scenario
const WordsLook HEADING_WORDS = {{.letters = LETTERS_WIDE, .colour = {0xFF, 0xFF, 0xFF, FULL}, .edge = {0x30, 0x20, 0xC8, FULL}}, 1};   // SCENARIO SELECT

void draw_solidity(float now) { solidity = now; }

// ---- Shapes ---------------------------------------------------------------------------------------------------------------------------------------------

static uint32_t with_alpha(uint32_t colour, float solid) { return colour | (uint32_t)(solid * solidity * FULL + 0.5f) << 24; }

// A texture's colours are multiplied by a colour that is full at 0x80.
static uint32_t halved(uint32_t colour) { return (colour >> 1 & 0x7F7F7F) + (colour & 0x010101); }

static void add_shape(enum ShapeKind kind, ShapeCorner *corners, int count, GraphicsTexture *texture, bool adds) {
    static const Blend THROUGH = {BLEND_ADD, FACTOR_SOURCE_ALPHA, FACTOR_REST_OF_SOURCE_ALPHA}, ADDED = {BLEND_ADD, FACTOR_SOURCE_ALPHA, FACTOR_ONE};
    int32_t width, height;
    renderer_game_size(&width, &height);
    float left = corners[0].x, top = corners[0].y;
    for (int i = 1; i < count; i++) {
        left = fminf(left, corners[i].x);
        top = fminf(top, corners[i].y);
    }
    // All corners of one shape go with its upper left one, or a shape over the border between two parts of a page would be torn.
    Box whole = larger_box((Box){left, top, 1, 1});
    for (int i = 0; i < count; i++) {
        corners[i].x = whole.x + (corners[i].x - left) * whole.width;
        corners[i].y = whole.y + (corners[i].y - top) * whole.height;
    }
    for (int i = 0; i < count; i++) {
        corners[i].x *= (float)width / MENU_WIDTH;
        corners[i].z = IN_FRONT;
    }
    ShapeLook look = {{adds ? ADDED : THROUGH, DEPTH_ALWAYS, false, true}, texture, {0, 0, width, height}, ALPHA_ALWAYS << EFFECT_ALPHA_TEST_SHIFT, false, IN_THE_MIDDLE, 0, {0, 0}, 0, 0};
    look.effects |= texture ? EFFECT_TEXTURE | EFFECT_CLAMP : 0;
    renderer_add_shape(&look, kind, corners);
}

void draw_box(Box w, uint32_t colour, float solid) {
    ShapeCorner corners[2] = {{.x = w.x, .y = w.y}, {.x = w.x + w.width, .y = w.y + w.height, .colour = with_alpha(colour, solid)}};
    add_shape(SHAPE_BOX, corners, 2, NULL, false);
}

void draw_blend(Box w, uint32_t left, float left_solid, uint32_t right, float right_solid) {
    uint32_t a = with_alpha(left, left_solid), b = with_alpha(right, right_solid);
    ShapeCorner corners[4] = {{.x = w.x, .y = w.y, .colour = a}, {.x = w.x + w.width, .y = w.y, .colour = b},
                              {.x = w.x, .y = w.y + w.height, .colour = a}, {.x = w.x + w.width, .y = w.y + w.height, .colour = b}};
    add_shape(SHAPE_STRIP, corners, 4, NULL, false);
}

static void draw_texture(GraphicsTexture *texture, Box w, const float from[2], const float to[2], uint32_t colour, float solid, bool adds) {
    ShapeCorner corners[2] = {{.x = w.x, .y = w.y, .s = from[0], .t = from[1]},
                              {.x = w.x + w.width, .y = w.y + w.height, .s = to[0], .t = to[1], .colour = with_alpha(halved(colour), solid)}};
    add_shape(SHAPE_BOX, corners, 2, texture, adds);
}

// ---- Pieces of the disc's pictures ----------------------------------------------------------------------------------------------------------------------------

// A face of 256 dots may be shown on 60 of the screen's. It is read from a copy that is at most twice as fine as the place it goes to, or it would sparkle.
typedef struct Kept {
    const Picture *picture;
    int32_t copies;
    uint8_t *dots;                           // the picture and its copies, each half as wide and high, one after the other
    GraphicsTexture *textures[12];           // each made when it is first used
} Kept;

static Kept *kept_picture(const char *file, int32_t number) {
    enum { MOST = 64 };
    static Kept all[MOST];
    const Picture *picture = disc_picture(file, number_on_disc(file, number));
    int i = 0;
    while (i < MOST && all[i].picture && all[i].picture != picture)
        i++;
    if (i == MOST)
        stop_program("our pages use more than %d pictures of the disc", MOST);
    if (!all[i].picture) {
        all[i].picture = picture;
        all[i].copies = copies_of(picture->width, picture->height);
        all[i].dots = with_smaller_copies(picture->dots, picture->width, picture->height, all[i].copies);
    }
    return &all[i];
}

static float screen_dots(float size) {
    enum { MANY = 6400 };                    // whole numbers are asked for, so of a long way
    int32_t width, height;
    window_size(&width, &height);
    return width > 0 && height > 0 ? size * (float)renderer_size_in_window(width, height, MANY) / MANY : size;
}

static int32_t copy_for(const Kept *kept, const DiscPiece *piece, Box where) {
    float across = (float)piece->width / screen_dots(where.width), down = (float)piece->height / screen_dots(where.height), dots = across < down ? across : down;
    int32_t copy = 0;
    for (; dots >= 2 && copy + 1 < kept->copies && copy + 1 < (int32_t)COUNT(kept->textures); dots /= 2)
        copy++;
    return copy;
}

static GraphicsTexture *texture_of_copy(Kept *kept, int32_t copy) {
    int32_t width = kept->picture->width, height = kept->picture->height;
    const uint8_t *dots = kept->dots;
    for (int32_t i = 0; i < copy; i++) {
        dots += width * height * 4;
        width = width > 1 ? width / 2 : 1;
        height = height > 1 ? height / 2 : 1;
    }
    if (!kept->textures[copy])
        kept->textures[copy] = renderer_make_texture(width, height, dots);
    return kept->textures[copy];
}

void draw_piece(const DiscPiece *p, Box where, uint32_t colour, float solid, HowDrawn how) {
    if (!renderer_draws())
        return;
    Kept *kept = kept_picture(p->file, p->number);
    int32_t copy = copy_for(kept, p, where);
    float part = 1.0f / (float)(1 << copy);
    float from[2] = {(float)p->left * part, (float)p->top * part}, to[2] = {(float)(p->left + p->width) * part, (float)(p->top + p->height) * part};
    for (int way = 0; way < 2; way++)
        if (how & (way ? TURNED_DOWN : TURNED_ACROSS)) {
            float first = from[way];
            from[way] = to[way];
            to[way] = first;
        }
    draw_texture(texture_of_copy(kept, copy), where, from, to, colour, solid, how & ADDS_LIGHT);
}

// ---- Words ----------------------------------------------------------------------------------------------------------------------------------------------------

typedef struct Written {
    char text[96];
    WordStyle style;
    uint32_t version, used;                  // the last step it was drawn in
    int32_t width, height;                   // of the words; the texture has the soft edge around them
    GraphicsTexture *texture;
} Written;

// A line that was drawn before is kept as a texture, until others need its place.
static const Written *written(const char *text, const WordStyle *style) {
    enum { MOST = 192, AROUND = EDGE + 1 };
    static Written all[MOST];
    uint32_t version = strchr(text, '{') ? prompts_version() : 0;
    Written *oldest = &all[0];
    for (int i = 0; i < MOST; i++) {
        Written *w = &all[i];
        if (w->texture && w->version == version && strcmp(w->text, text) == 0 && memcmp(&w->style, style, sizeof *style) == 0) {
            w->used = game_step();
            return w;
        }
        if (w->used < oldest->used)
            oldest = w;
    }
    if (oldest->texture)
        texture_free_later(oldest->texture);
    int32_t width = words_line(NULL, 0, 0, text, style);
    Picture picture = picture_new(width + 2 * AROUND, LINE_HEIGHT + 2 * AROUND);
    words_line(&picture, AROUND, picture.height / 2, text, style);
    *oldest = (Written){.style = *style, .version = version, .used = game_step(), .width = width, .height = LINE_HEIGHT,
                        .texture = renderer_make_texture(picture.width, picture.height, picture.dots)};
    if (snprintf(oldest->text, sizeof oldest->text, "%s", text) >= (int)sizeof oldest->text)
        stop_program("a line of our pages is too long: %s", text);
    picture_free(&picture);
    return oldest;
}

float words_width(const char *text, const WordsLook *look) { return (float)words_line(NULL, 0, 0, text, &look->style) * look->size; }

void draw_words(const char *text, float x, float middle, WordSide side, const WordsLook *look, uint32_t colour, float solid) {
    enum { AROUND = EDGE + 1 };
    if (!renderer_draws() || !*text)
        return;
    const Written *w = written(text, &look->style);
    float size = look->size, width = (float)w->width * size, left = side == WORDS_LEFT ? x : side == WORDS_RIGHT ? x - width : x - width / 2;
    Box where = {left - AROUND * size, middle - ((float)w->height / 2 + AROUND) * size, ((float)w->width + 2 * AROUND) * size, ((float)w->height + 2 * AROUND) * size};
    const float to[2] = {(float)(w->width + 2 * AROUND), (float)(w->height + 2 * AROUND)};
    int32_t contrast = seeing(SEEING_HIGH_CONTRAST);
    if (contrast == CONTRAST_BOX)
        draw_box((Box){left - 4, middle - (float)w->height * size / 2, width + 8, (float)w->height * size}, 0, CONTRAST_BOX_SOLID * solid);
    for (int i = 0; contrast == CONTRAST_EDGE && i < EDGE_PLACES; i++)
        draw_texture(w->texture, (Box){where.x + contrast_edge[i][0], where.y + contrast_edge[i][1], where.width, where.height}, (float[2]){0, 0}, to, 0, solid, false);
    draw_texture(w->texture, where, (float[2]){0, 0}, to, colour, solid, false);
}

void draw_fitted(const char *text, float x, float middle, float room, WordSide side, const WordsLook *look, uint32_t colour) {
    char cut[96];
    size_t length = strlen(text);
    snprintf(cut, sizeof cut, "%s", text);
    while (length && words_width(cut, look) > room) {
        length--;
        if (length && text[length - 1] != ' ')
            snprintf(cut, sizeof cut, "%.*s...", (int)length, text);
    }
    draw_words(cut, x, middle, side, look, colour, 1);
}

void draw_name(const char *text, float x, float middle, float room, int32_t runs_for, const WordsLook *look, uint32_t colour) {
    enum { AROUND = EDGE + 1, WAITS = 30 };
    static const float A_STEP = 0.7f;
    float too_long = words_width(text, look) - room;
    if (too_long <= 0) {
        draw_words(text, x, middle, WORDS_LEFT, look, colour, 1);
        return;
    }
    if (runs_for <= WAITS) {
        draw_fitted(text, x, middle, room, WORDS_LEFT, look, colour);
        return;
    }
    if (!renderer_draws())
        return;
    // To its end, a rest there, and back
    float whole = 2 * too_long / A_STEP + 2 * WAITS, at = fmodf((float)(runs_for - WAITS), whole), there = too_long / A_STEP;
    float moved = at < there ? at * A_STEP : at < there + WAITS ? too_long : at < 2 * there + WAITS ? too_long - (at - there - WAITS) * A_STEP : 0;
    const Written *w = written(text, &look->style);
    float high = (float)(w->height + 2 * AROUND);
    draw_texture(w->texture, (Box){x, middle - high * look->size / 2, room, high * look->size}, (float[2]){AROUND + moved / look->size, 0},
                 (float[2]){AROUND + (moved + room) / look->size, high}, colour, 1, false);
}
