#include "renderer.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../platform/movie_picture.h"
#include "../platform/port.h"
#include "../platform/arrow.h"
#include "../platform/window.h"
#include "between.h"
#include "between_check.h"
#include "blend.h"
#include "calm.h"
#include "contrast.h"
#include "drawn_places.h"
#include "larger.h"
#include "layers.h"
#include "letters.h"
#include "meshes.h"
#include "films.h"
#include "finish.h"
#include "movie_colours.h"
#include "picture_rate.h"
#include "picture_times.h"
#include "picture_watch.h"
#include "shapes.h"
#include "signs.h"
#include "textures.h"

enum { FULL_ALPHA = 0x80, MENU_WIDTH = 640, LETTERS = 0x7FFF0000 };    // LETTERS: sheets of letters among the pictures' numbers
enum { MOVIE_LINES = 448 };                        // a movie with more shows its middle ones
static const Blend REPLACE = {BLEND_ADD, FACTOR_ONE, FACTOR_ZERO};

static const Graphics *graphics;
static int32_t game_width, game_height;            // of the game's picture, in dots; 0 before the first is begun
static ShapeList steps[2];                          // the shapes of the picture the game is making, and of the one before
static unsigned present;
static bool step_drawn;                            // the game has asked for all of this step
static uint32_t drawn_steps;                       // so far
static bool left_out;                              // nobody waits for this step's own picture
static float shown_part;                           // of the way to this step, in `finished`; 1 is the step's own picture
static ShapeLook look = {.settings.colour_write = true};     // how its next shape is drawn
static TextureSource texture_now;                  // handle 0: the game has chosen none yet
static uint32_t alpha_effects, texture_effects;
static FinishedPicture finished;                   // the newest
static GraphicsTexture *movie_texture;
static uint64_t movie_number;
static int32_t moved_right, moved_down;            // of the whole picture on the screen, in 640ths and 448ths
static struct { int32_t lines; float growth; bool captions_follow; } film;     // drawn in this step, larger than on a TV; growth 0: none
static bool has_messages;                          // renderer_step_has_messages
static void (*draw_last)(void);
static bool hides_movies;                          // for tests
static const char *save_file;

const Graphics *graphics_named(const char *name) {
    static const Graphics *const all[] = {
#ifdef __APPLE__
        &metal_graphics,
#else
        &vulkan_graphics,
#endif
    };
    for (unsigned i = 0; i < COUNT(all); i++)
        if (!name || strcmp(name, all[i]->name) == 0)
            return all[i];
    return NULL;
}

void renderer_fit_window(bool at_start) {
    PictureSettings now = picture_settings();
    float shape = picture_shape_width(now.shape);
    int32_t across, down;
    if (!window_is_open() || window_mode() != WINDOW_WINDOWED)
        return;
    window_size(&across, &down);
    if (now.resolution.across)
        window_fit(now.resolution.across, now.resolution.down);
    else if (shape > 0 || at_start)
        window_fit((int32_t)lroundf((float)down * (shape > 0 ? shape : 16.0f / 9)), down);
}

void renderer_start(const char *system, bool with_window) {
    const Graphics *chosen = graphics_named(system);
    if (!chosen)
        stop_program("there is no graphics system named %s here", system);
    if (with_window)
        window_open(strcmp(chosen->name, "metal") == 0 ? WINDOW_FOR_METAL : WINDOW_FOR_VULKAN);
    if (with_window)
        renderer_fit_window(true);
    if (!chosen->start(with_window))
        window_stop_for_player(strcmp(chosen->name, "metal") == 0 ? "OpenOutbreak cannot draw: this Mac has no Metal."
                                                           : "OpenOutbreak needs a graphics driver with Vulkan, and found none it can use.");
    graphics = chosen;
}

// ---- What the game's side calls during a step (port/drawing/) -------------------------------------------------------------------

void GAME_CALL g_renderer_blend(uint32_t number) { blend_from_engine(number, &look.settings.blend); }
void GAME_CALL g_renderer_depth_test(int32_t test) { look.settings.depth_test = (uint8_t)test; }
void GAME_CALL g_renderer_depth_write(int32_t on) { look.settings.depth_write = on != 0; }
void GAME_CALL g_renderer_side(int32_t side) { look.side = (uint8_t)side; }
void GAME_CALL g_renderer_scissor(int32_t x, int32_t y, int32_t width, int32_t height) { look.scissor = (Rectangle){x, y, width, height}; }

void GAME_CALL g_renderer_alpha_test(int32_t test, int32_t level) {
    alpha_effects = (uint32_t)test << EFFECT_ALPHA_TEST_SHIFT | (uint32_t)level << EFFECT_ALPHA_LEVEL_SHIFT;
}

void GAME_CALL g_renderer_texture_sharp(int32_t on) { texture_effects = (texture_effects & ~(uint32_t)EFFECT_SHARP) | (on ? EFFECT_SHARP : 0); }

void GAME_CALL g_renderer_texture(uint32_t source, int32_t clamp) {
    memcpy(&texture_now, game_pointer(source), sizeof texture_now);
    texture_effects = (texture_effects & ~(uint32_t)EFFECT_CLAMP) | (clamp ? EFFECT_CLAMP : 0);
}

// How the next shape or mesh is drawn.
static ShapeLook present_look(bool textured, bool with_copies, bool *holes) {
    ShapeLook now = look;
    now.effects = alpha_effects | (uint32_t)blend_sum(look.settings.blend) << EFFECT_BLEND_SUM_SHIFT;
    if (textured) {
        if (!texture_now.handle)
            stop_program("the game drew a texture before it chose one");
        TextureUse use = texture_get(graphics, &texture_now, with_copies);
        now.texture = use.texture;
        now.picture = texture_now.handle;
        now.picture_size[0] = texture_now.width;
        now.picture_size[1] = texture_now.height;
        *holes = use.holes;
        now.effects |= EFFECT_TEXTURE | texture_effects;
        now.larger_across = use.larger_across;
        now.larger_down = use.larger_down;
        if (use.larger_across > 0)                        // so much larger, it would sparkle without the card's smoothing
            now.effects = (now.effects & ~(uint32_t)EFFECT_SHARP) | EFFECT_MOD | EFFECT_SMOOTH;
    }
    return now;
}

void renderer_add_shape(const ShapeLook *how, enum ShapeKind kind, const ShapeCorner *corners) {
    if (graphics)
        shapes_add(&steps[present], how, kind, corners);
}

static float left_edge;
float renderer_left_edge(void) { return left_edge; }
bool renderer_draws(void) { return graphics != NULL; }
GraphicsTexture *renderer_make_texture(int32_t width, int32_t height, const uint8_t *dots) { return graphics->make_texture(width, height, 1, dots); }

int32_t renderer_most_samples(void) { return graphics ? graphics->samples(8) : 1; }

void renderer_game_size(int32_t *width, int32_t *height) {
    *width = game_width;
    *height = game_height;
}

void renderer_print_times(void) { picture_times_print(graphics); }

uint32_t renderer_mesh(Mesh *mesh, const MeshDraw *part, bool textured) {
    if (!graphics)
        return 0;
    // Wires, gratings and fences are drawn only where the texture is fully solid. In a smaller copy a thin wire is mixed with the gap beside it: it would be
    // that nowhere, and vanish. So these are read from the texture itself, as on the PS2, and at each sample of a dot, which calms them.
    bool only_solid = (alpha_effects >> EFFECT_ALPHA_TEST_SHIFT & 7) == ALPHA_EQUAL;
    bool sharp = textured && picture_settings().sharp_textures && !only_solid, holes = false;
    ShapeLook now = present_look(textured, sharp, &holes);
    now.effects = only_solid ? now.effects & ~(uint32_t)EFFECT_SMOOTH : sharp ? now.effects | EFFECT_SMOOTH : now.effects;
    Draw *draw = shapes_add_mesh(&steps[present], &now);
    draw->sampling = now.effects & EFFECT_CLAMP ? SAMPLING_CLAMPS : SAMPLING_REPEATS;
    draw->each_sample = holes || only_solid;
    draw->mesh = mesh ? mesh_on_card(graphics, mesh) : NULL;
    draw->ready = !mesh;
    draw->first = part->first;
    draw->count = part->count;
    draw->block = part->block;
    draw->bones = part->bones;
    draw->lamps = part->lamps;
    draw->stops_light = !thing_is_effect(thing_now()) && draw->settings.depth_write && draw->settings.blend.way == BLEND_ADD;       // a glow writes no depth
    return now.effects;
}

// A part of a picture, in the menus' dots. `edge` is how much of it on each side is only the soft edge of letters.
static DrawnPlace place_of(const ShapeCorner c[2], int32_t edge) {
    float scale = (float)game_width / MENU_WIDTH;
    return (DrawnPlace){(int16_t)lroundf(c[0].x / scale + (float)edge), (int16_t)lroundf(c[0].y + (float)edge),
                        (int16_t)lroundf(c[1].x / scale - (float)edge), (int16_t)lroundf(c[1].y - (float)edge)};
}

static struct { bool on; float from_x, from_y, to_x, to_y, scale, solid; } group;
void renderer_group(float from_x, float from_y, float to_x, float to_y, float scale, float solid) {
    group.on = true;
    group.from_x = from_x, group.from_y = from_y, group.to_x = to_x, group.to_y = to_y, group.scale = scale, group.solid = solid;
}
void renderer_group_ends(void) { group.on = false; }
void GAME_CALL g_group_begins(int32_t from_x, int32_t from_y, int32_t to_x, int32_t to_y, int32_t percent) {
    renderer_group((float)from_x, (float)from_y, (float)to_x, (float)to_y, (float)percent / 100, 1);
}
void GAME_CALL g_group_ends(void) { renderer_group_ends(); }

static void place_in_group(ShapeCorner *c, int count) {
    float dot = (float)game_width / MENU_WIDTH;
    for (int i = 0; i < count; i++) {
        c[i].x = (group.to_x + (c[i].x / dot - group.from_x) * group.scale) * dot;
        c[i].y = group.to_y + (c[i].y - group.from_y) * group.scale;
        c[i].colour = (c[i].colour & 0xFFFFFF) | (uint32_t)((float)(c[i].colour >> 24) * group.solid + 0.5f) << 24;
    }
}

void GAME_CALL g_renderer_shape(int32_t kind, uint32_t corners, int32_t textured) {
    static const uint8_t counts[] = {[SHAPE_LINE] = 2, [SHAPE_BOX] = 2, [SHAPE_TRIANGLE] = 3, [SHAPE_STRIP] = 4};
    if (!graphics)
        return;
    ShapeCorner c[4];
    memcpy(c, game_pointer(corners), counts[kind] * sizeof *c);
    static bool said;
    for (int i = 0; i < counts[kind] && !said; i++)
        if (c[i].colour >> 24 > FULL_ALPHA) {
            said = true;
            log_line("a shape has alpha %X: on the PS2 it is brighter than full, here it is full", c[i].colour >> 24);
        }
    bool holes;
    ShapeLook now = present_look(textured != 0, false, &holes);
    const EnglishPicture *english = textured && kind == SHAPE_BOX ? texture_english(&texture_now) : NULL;
    ShapeCorner corners_of_part[2] = {c[0], c[1]};
    bool is_sign = false;
    if (english) {
        ShapeLook part = now;
        GraphicsTexture *whole = now.texture;
        bool added = false;
        now.texture = sign_texture(graphics, english, c, (float)game_width / MENU_WIDTH, whole, &added);
        if (added)
            shapes_add(&steps[present], &part, SHAPE_BOX, corners_of_part);
        is_sign = now.texture != whole;
        if (is_sign)
            now.effects &= ~(uint32_t)EFFECT_SHARP;       // letters one dot wide would lose whole columns: 640 dots are drawn on 512
    }
    if (group.on) {
        now.side = IN_THE_MIDDLE;
        place_in_group(c, counts[kind]);
        shapes_add(&steps[present], &now, (enum ShapeKind)kind, c);
        return;
    }
    if (textured && kind == SHAPE_BOX && c[1].colour >> 24)
        place_drawn(place_of(corners_of_part, 0), place_of(c, is_sign ? SIGN_EDGE : 0));
    if (!textured && kind == SHAPE_BOX && c[0].x <= 0 && c[0].y <= 0 && c[1].x >= (float)game_width && c[1].y >= (float)game_height)
        c[1].colour = calm_colour(c[1].colour);
    if (kind != SHAPE_LINE)
        larger_corners(c, counts[kind], (float)game_width, !textured ? FLAT_BOX : FLAT_PICTURE);
    shapes_add(&steps[present], &now, (enum ShapeKind)kind, c);
}

static void fill(const ShapeLook *how, uint32_t colour) {
    ShapeCorner corners[2] = {{0}, {.x = (float)game_width, .y = (float)game_height, .colour = colour}};
    shapes_add(&steps[present], how, SHAPE_BOX, corners);
}

// Makes every depth the farthest, and with `colours` every colour this one, inside the scissor.
void GAME_CALL g_renderer_clear(int32_t colours, uint32_t colour) {
    if (!graphics)
        return;
    ShapeLook how = {{REPLACE, DEPTH_ALWAYS, look.settings.depth_write, colours != 0}, NULL, look.scissor,
                     ALPHA_ALWAYS << EFFECT_ALPHA_TEST_SHIFT, false, IN_THE_MIDDLE, 0, {0, 0}, 0, 0};
    fill(&how, colour);
}

static GraphicsTexture *present_movie_picture(MoviePicture *picture) {
    uint64_t number;
    if (!movie_picture_get(picture, &number))
        return NULL;
    if (movie_texture && number == movie_number)
        return movie_texture;
    uint8_t *colours = malloc((size_t)picture->width * (size_t)picture->height * 4);
    if (!colours)
        stop_program("no memory for a movie picture of %d by %d dots", picture->width, picture->height);
    movie_colours(picture, colours);
    if (movie_texture)
        texture_free_later(movie_texture);
    movie_texture = graphics->make_texture(picture->width, picture->height, 1, colours);
    movie_number = number;
    free(colours);
    return movie_texture;
}

void GAME_CALL g_renderer_letter(uint32_t sheet, int32_t letter, uint32_t corners) {
    if (graphics)
        letters_add(graphics, game_pointer(sheet), (uint32_t)letter, game_pointer(corners));
}

// The engine sets the blend for letters itself, behind the back of its own records, and it stays for what is drawn next.
void GAME_CALL g_renderer_letters_drawn(void) {
    static const Blend THROUGH_ALPHA = {BLEND_ADD, FACTOR_SOURCE_ALPHA, FACTOR_REST_OF_SOURCE_ALPHA};
    uint32_t count;
    Letter *letters = letters_waiting(&count);
    look.settings.blend = THROUGH_ALPHA;
    texture_effects &= ~(uint32_t)EFFECT_SHARP;
    ShapeLook now = look;
    now.effects = alpha_effects | EFFECT_TEXTURE | EFFECT_CLAMP;
    for (uint32_t i = 0; i < count; i++)
        larger_corners(letters[i].corners, 2, (float)game_width, FLAT_LETTER);
    contrast_behind_letters(&steps[present], &now, letters, count, (float)game_width / MENU_WIDTH);
    for (uint32_t i = 0; i < count; i++) {
        now.texture = letters[i].texture;
        now.picture = LETTERS + letters[i].sheet;
        shapes_add(&steps[present], &now, SHAPE_BOX, letters[i].corners);
    }
    letters_forget();
}

// The tests of whole scenarios look for these two lines.
void GAME_CALL g_renderer_undecided_scene(int32_t scenario, int32_t scene, int32_t part) {
    static int32_t last;
    int32_t now = scenario << 16 | scene << 8 | part;
    if (now != last)
        log_line("no width decided for scenario %d, scene %d-%d", scenario, scene, part);
    last = now;
}

// The four numbers of a camera, a byte each.
void GAME_CALL g_renderer_undecided_view(int32_t view) {
    static int32_t last;
    if (view != last)
        log_line("no width decided for scenario %d, room %d, variant %d, camera %d", view >> 24 & 255, view >> 16 & 255, view >> 8 & 255, view & 255);
    last = view;
}

void GAME_CALL g_renderer_missing(uint32_t what) {
    static uint32_t said[16];
    static unsigned count;
    for (unsigned i = 0; i < count; i++)
        if (said[i] == what)
            return;
    if (count < COUNT(said))
        said[count++] = what;
    log_line("not drawn yet: %s", game_text(what));
}

static const float TV = 4.0f / 3;
// How wide what is drawn in this step may be shown: a page of the menus as wide as the TV, a room as far as its camera shows no end of the set.
static float widest = 4.0f / 3;
static float growth_of_film(int32_t lines);

// The present movie picture over this part of the game's picture; nothing when there is none.
void GAME_CALL g_renderer_movie(int32_t x, int32_t y, int32_t width, int32_t height, uint32_t z) {
    MoviePicture picture;
    GraphicsTexture *texture = graphics && !hides_movies ? present_movie_picture(&picture) : NULL;
    if (!texture)
        return;
    ShapeLook how = look;
    how.settings.blend = REPLACE;
    how.texture = texture;
    how.effects = EFFECT_TEXTURE | EFFECT_SHARP | EFFECT_CLAMP | alpha_effects;
    float skipped = picture.height > MOVIE_LINES ? (float)(picture.height - MOVIE_LINES) / 2 : 0;
    ShapeCorner corners[2] = {
        {.x = (float)x, .y = (float)y, .t = skipped},
        {.x = (float)(x + width), .y = (float)(y + height), .z = z, .s = (float)picture.width, .t = (float)picture.height - skipped,
         .colour = 0x80808080},
    };
    float growth = width == game_width ? growth_of_film(height) : 1;
    if (growth > 1) {
        // One dot more all round, with the colours of the film's edge: rounding would leave a black column at the side of some windows.
        float across = (float)width / 2 * growth, down = (float)height / 2 * growth, x_middle = (float)width / 2, y_middle = (float)game_height / 2;
        float dot_across = (float)picture.width / (2 * across), dot_down = (float)picture.height / (2 * down);
        float more_down = y_middle - down < 0.5f ? 1 : 0;           // not where black is left above and below
        corners[0].x = x_middle - across - 1, corners[1].x = x_middle + across + 1;
        corners[0].y = y_middle - down - more_down, corners[1].y = y_middle + down + more_down;
        corners[0].s -= dot_across, corners[1].s += dot_across;
        corners[0].t -= dot_down * more_down, corners[1].t += dot_down * more_down;
        film.lines = height;
        film.growth = growth;
    }
    shapes_add(&steps[present], &how, SHAPE_BOX, corners);
}

// ---- Between steps --------------------------------------------------------------------------------------------------------------

static const float WIDEST = 21.0f / 9;
static bool every_side, every_part;

void GAME_CALL g_renderer_room(int32_t thousandths) {
    widest = fmaxf(TV, (float)thousandths / 1000);
    mesh_list()->widest = thousandths;
}
void GAME_CALL g_renderer_camera_goes_on(int32_t number) { mesh_list()->players_camera = number; }
void renderer_page_is_wide(void) {
    widest = WIDEST;
    mesh_list()->widest = (int32_t)lroundf(WIDEST * 1000);
}
void renderer_show_every_side(void) { every_side = true; }
int32_t GAME_CALL g_renderer_every_part(void) { return every_part; }
void renderer_show_every_part(void) { every_part = true; }

// The shape of the picture, as its width for a height of 1. The TV the game was made for stretches the game's dots to 4 by 3.
static float shape_of_picture(int32_t width, int32_t height) {
    PictureShape shape = picture_settings().shape;
    float window = height > 0 ? (float)width / (float)height : TV;
    float wide = shape == SHAPE_OF_WINDOW ? fminf(window, WIDEST) : picture_shape_width(shape);
    return wide > TV ? wide : TV;
}

// The largest part of the window with the picture's shape.
static Rectangle part_of_window(int32_t width, int32_t height) {
    if (picture_settings().shape == SHAPE_OF_TV) {
        int32_t across = width < height * 4 / 3 ? width : height * 4 / 3, down = across * 3 / 4;
        return (Rectangle){(width - across) / 2, (height - down) / 2, across, down};
    }
    float shape = shape_of_picture(width, height);
    int32_t across = (int32_t)lroundf(fminf((float)width, (float)height * shape)), down = (int32_t)lroundf(fminf((float)height, (float)width / shape));
    return (Rectangle){(width - across) / 2, (height - down) / 2, across, down};
}

static float growth_of_film(int32_t lines) {
    int32_t across = 0, down = 0;
    window_size(&across, &down);
    return picture_settings().fill_films && across > 0 && down > 0 ? film_growth(lines, shape_of_picture(across, down)) : 1;
}

int32_t GAME_CALL g_renderer_has_sides(void) {
    int32_t across = 0, down = 0;
    window_size(&across, &down);
    return shape_of_picture(across, down) > TV;
}

int32_t GAME_CALL g_renderer_is_wide(void) { return !every_side && g_renderer_has_sides(); }

// Of a picture, how many dots across the game's own part has. It lies in the middle.
static int32_t tv_part(int32_t across, int32_t down) {
    int32_t tv = (down * 4 + 1) / 3;
    return picture_settings().shape == SHAPE_OF_TV || tv > across ? across : tv;
}

void GAME_CALL g_renderer_screen_place(int32_t right, int32_t down) {
    moved_right = right;
    moved_down = down;
}

// The same part, moved as the player has set it. What leaves the TV's edge is cut off, and the other side stays black.
static Rectangle moved_part(Rectangle part) {
    return (Rectangle){part.x + moved_right * tv_part(part.width, part.height) / 640, part.y + moved_down * part.height / 448, part.width, part.height};
}

static Rectangle overlap(Rectangle a, Rectangle b) {
    int32_t x = a.x > b.x ? a.x : b.x, y = a.y > b.y ? a.y : b.y;
    int32_t right = a.x + a.width < b.x + b.width ? a.x + a.width : b.x + b.width;
    int32_t bottom = a.y + a.height < b.y + b.height ? a.y + a.height : b.y + b.height;
    return (Rectangle){x, y, right > x ? right - x : 0, bottom > y ? bottom - y : 0};
}

void renderer_place_in_picture(int32_t width, int32_t height, float x, float y, float *picture_x, float *picture_y) {
    Rectangle part = moved_part(part_of_window(width, height));
    int32_t tv = tv_part(part.width, part.height);
    if (part.width > 0 && part.height > 0) {
        float across = (x - (float)part.x) / (float)part.width, down = (y - (float)part.y) / (float)part.height;
        finish_place(&across, &down);
        x = (float)part.x + across * (float)part.width;
        y = (float)part.y + down * (float)part.height;
    }
    *picture_x = tv > 0 ? (x - (float)part.x - (float)(part.width - tv) / 2) * 640 / (float)tv : -1;
    *picture_y = part.height > 0 ? (y - (float)part.y) * 448 / (float)part.height : -1;
    larger_back(picture_x, picture_y);
}

int32_t renderer_size_in_window(int32_t width, int32_t height, int32_t size) {
    Rectangle part = part_of_window(width, height);
    return (size * tv_part(part.width, part.height) + 320) / 640;
}

static void choose_size(int32_t *width, int32_t *height, int32_t *tv_across) {
    *width = game_width;
    *height = game_height;
    *tv_across = game_width;
    int32_t across, down;
    window_size(&across, &down);
    Rectangle part = part_of_window(across, down);
    if (part.width > 0 && part.height > 0) {
        *width = part.width;
        *height = part.height;
        *tv_across = tv_part(part.width, part.height);
    }
}

// The finished picture onto another target. This is also where red loses its lowest bit: the game never lets the PS2 store it.
static void copy_finished(GraphicsTexture *target, int32_t width, int32_t height, Rectangle part, Rectangle seen) {
    static ShapeList copy, placed;
    ShapeLook how = {{REPLACE, DEPTH_ALWAYS, false, true}, finished.texture, seen,
                     EFFECT_TEXTURE | EFFECT_CLAMP | EFFECT_EVEN_RED | ALPHA_ALWAYS << EFFECT_ALPHA_TEST_SHIFT, false, IN_THE_MIDDLE, 0, {0, 0}, 0, 0};
    bool same_size = part.width == finished.width && part.height == finished.height;
    float half = 0;
    if (same_size)
        how.effects |= EFFECT_SHARP;
    else
        half = 0.5f;           // the smoothing counts from the middle of a dot
    ShapeCorner corners[2] = {
        {.x = (float)part.x, .y = (float)part.y, .s = half, .t = half},
        {.x = (float)(part.x + part.width), .y = (float)(part.y + part.height), .s = (float)finished.width + half,
         .t = (float)finished.height + half, .colour = 0x80808080},
    };
    shapes_clear(&copy);
    shapes_add(&copy, &how, SHAPE_BOX, corners);
    shapes_place(&copy, 0, copy.draw_count, &(View){(float)width, (float)height, width, height, width, width}, &placed);
    graphics->draw(&(DrawList){.target = target, .vertices = placed.vertices, .vertex_count = placed.vertex_count, .draws = placed.draws,
                               .draw_count = placed.draw_count});
}

// The system draws the pointer over the window, so a picture of the window gets it here.
static void draw_pointer(uint8_t *colours, int32_t width, int32_t height) {
    int32_t size;
    float x, y;
    const uint8_t *arrow = window_arrow(&size);
    if (!arrow || !window_pointer(&x, &y))
        return;
    int32_t left = (int32_t)x - size * ARROW_POINT / ARROW_SIZE, top = (int32_t)y - size * ARROW_POINT / ARROW_SIZE;
    for (int32_t i = 0; i < size * size; i++) {
        int32_t at_x = left + i % size, at_y = top + i / size;
        const uint8_t *from = arrow + i * 4;
        uint8_t *to = colours + ((size_t)at_y * (size_t)width + (size_t)at_x) * 4;
        for (int part = 0; at_x >= 0 && at_y >= 0 && at_x < width && at_y < height && part < 3; part++)
            to[part] = (uint8_t)((from[part] * from[3] + to[part] * (255 - from[3])) / 255);
    }
}

// The whole window, or without one the picture alone, three bytes a dot.
static uint8_t *finished_dots(int32_t *across, int32_t *down, bool pointer) {
    int32_t width = finished.width, height = finished.height;
    if (window_is_open())
        window_size(&width, &height);
    Rectangle tv = window_is_open() ? part_of_window(width, height) : (Rectangle){0, 0, width, height};
    Rectangle part = window_is_open() ? moved_part(tv) : tv, seen = overlap(part, tv);
    size_t dots = (size_t)width * (size_t)height;
    uint8_t *colours = malloc(dots * 4);
    if (!colours)
        stop_program("no memory to save a picture");
    GraphicsTexture *copy = graphics->make_target(width, height, 1);
    copy_finished(copy, width, height, part, seen);
    graphics->read(copy, colours);
    for (int32_t i = 0; i < width * height; i++)           // nothing is drawn beside the picture
        if (i % width < seen.x || i % width >= seen.x + seen.width || i / width < seen.y || i / width >= seen.y + seen.height)
            memset(colours + (size_t)i * 4, 0, 3);
    if (pointer)
        draw_pointer(colours, width, height);
    graphics->free_texture(copy);
    for (size_t i = 0; i < dots; i++)
        memmove(colours + i * 3, colours + i * 4, 3);
    *across = width;
    *down = height;
    return colours;
}

uint8_t *renderer_finished_dots(int32_t *width, int32_t *height) { return graphics && finished.texture ? finished_dots(width, height, false) : NULL; }

static bool write_finished(FILE *file) {
    int32_t width, height;
    uint8_t *colours = finished_dots(&width, &height, true);
    size_t dots = (size_t)width * (size_t)height;
    bool good = fprintf(file, "P6\n%d %d\n255\n", width, height) > 0;
    good &= fwrite(colours, 3, dots, file) == dots;
    free(colours);
    return good;
}

static void save_picture(const char *to) {
    FILE *file = fopen(to, "wb");
    bool good = file && write_finished(file);
    if (!file || fclose(file) != 0 || !good)
        stop_program("the picture could not be written to %s", to);
    log_line("the picture is in %s", to);
}

void renderer_film(FILE *into) {
    if (finished.texture && !write_finished(into))
        stop_program("the film could not be written");
}

// `part` of the way from the step before, as shown_part.
static void draw_lists(PictureLists lists, float part) {
    picture_times_begin();
    calm_time_passes(part - shown_part);
    int32_t across, down, tv_across;
    choose_size(&across, &down, &tv_across);
    float times_tv = fmaxf(widest / TV, film.growth);       // the game can draw a room behind a film
    int32_t shown = every_side ? across : (int32_t)lroundf((float)tv_across * times_tv);
    shown += (across - shown) % 2;                          // as much black at the left as at the right
    left_edge = -320 * ((float)(shown < across ? shown : across) / (float)tv_across - 1);
    finished = layers_draw(graphics, lists.shapes, lists.meshes, picture_settings(), game_width, game_height, across, down, tv_across,
                           shown < across ? shown : across);
    finished = finish_picture(graphics, finished);
    graphics->end_picture();
    picture_times_end(graphics, across, down);
    picture_rate_note();
}

static void draw_own_picture(void) {
    draw_lists((PictureLists){&steps[present], mesh_list()}, 1);
    shown_part = 1;
}

// Once for each step, and before the first picture that shows anything of it: pictures between two steps take the captions from where the step has them.
static void let_captions_follow(void) {
    if (film.growth > 1 && !film.captions_follow)
        film_captions_follow(&steps[present], film.lines, film.growth, movie_texture, (float)game_width);
    film.captions_follow = true;
}

void renderer_draw_last(void (*draw)(void)) { draw_last = draw; }

void renderer_step_drawn(void) {
    if (graphics && game_width && !step_drawn && draw_last)
        draw_last();
    let_captions_follow();
    step_drawn = graphics && game_width;
    drawn_steps += step_drawn;
}

bool renderer_is_busy(void) { return graphics && graphics->is_busy(); }
bool renderer_busy_while_it_waits(void) { return graphics && graphics->busy_while_it_waits; }
void renderer_leave_out(bool leave) { left_out = leave; }
uint32_t renderer_steps(void) { return drawn_steps; }
bool renderer_has_step(void) { return step_drawn; }

void renderer_draw_between(float part) {
    if (!step_drawn || part <= shown_part)
        return;
    if (part >= 1) {
        draw_own_picture();
        return;
    }
    draw_lists(between_at(&steps[!present], &steps[present], part), part);
    shown_part = part;
}

// The step has asked for everything: draws it, if that was not done yet, and starts the next picture with this colour.
void GAME_CALL g_renderer_next_picture(int32_t width, int32_t height, uint32_t colour) {
    if (graphics && game_width) {
        let_captions_follow();
        between_check_step(&steps[!present], &steps[present]);
        if (shown_part < 1 && (!left_out || save_file))
            draw_own_picture();
        if (shown_part >= 1)
            picture_watch(graphics, finished.texture, finished.width, finished.height, game_step());
        textures_picture_drawn(graphics);
        if (save_file)
            save_picture(save_file);
        save_file = NULL;
    }
    meshes_picture_drawn(graphics);
    widest = TV;
    film.growth = 0;
    film.captions_follow = false;
    places_new_step();
    larger_new_step(has_messages, MENU_WIDTH - 2 * left_edge);
    present = !present;
    shapes_clear(&steps[present]);
    mesh_list_next();
    between_next();
    step_drawn = left_out = false;
    shown_part = 0;
    if (!graphics)
        return;
    game_width = width;
    game_height = height;
    ShapeLook how = {{REPLACE, DEPTH_ALWAYS, true, true}, NULL, {0, 0, width, height}, ALPHA_ALWAYS << EFFECT_ALPHA_TEST_SHIFT, false, IN_THE_MIDDLE, 0, {0, 0}, 0, 0};
    fill(&how, colour);
}

void renderer_show(bool late) {
    int32_t width, height;
    if (graphics && window_can_be_seen())
        graphics->set_vsync(picture_settings().vsync, late);
    GraphicsTexture *target = graphics && finished.texture && window_can_be_seen() ? graphics->window_target(&width, &height) : NULL;
    if (!target)
        return;
    Rectangle tv = part_of_window(width, height), part = moved_part(tv);
    copy_finished(target, width, height, part, overlap(part, tv));
    graphics->show();
}

void renderer_step_has_messages(bool messages) { has_messages = messages; }

void renderer_hide_movies(void) { hides_movies = true; }

void renderer_save_finished(const char *file) {
    if (!finished.texture)
        stop_program("no picture is finished yet for %s", file);
    save_picture(file);
}

void renderer_save_next(const char *file) {
    if (save_file)
        stop_program("two pictures asked for in one step: %s and %s", save_file, file);
    save_file = file;
}
