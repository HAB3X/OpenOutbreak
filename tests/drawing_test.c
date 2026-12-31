// Tests of the renderer's sums, without a graphics card or the game's code. What is right comes from the PS2's manuals and from the
// engine's C; the pictures themselves are compared with the original's by tools/pictures.py.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../drawing/blend.h"
#include "../drawing/decode.h"
#include "../drawing/depth.h"
#include "../drawing/movie_colours.h"
#include "../drawing/pack_picture.h"
#include "../drawing/packed_picture.h"
#include "../drawing/picture_settings.h"
#include "../drawing/picture_watch.h"
#include "../drawing/films.h"
#include "../drawing/shapes.h"
#include "../drawing/smaller_copies.h"
#include "../drawing/texture_name.h"
#include "../drawing/texture_parts.h"
#include "../platform/port.h"

static int passed, failed;

void log_line(const char *format, ...) { (void)format; }
void stop_program(const char *format, ...) {
    printf("stopped: %s\n", format);
    exit(1);
}

static void check(bool good, const char *what) {
    passed += good;
    failed += !good;
    if (!good)
        printf("FAIL: %s\n", what);
}

static bool is(const uint8_t *dot, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    return dot[0] == r && dot[1] == g && dot[2] == b && dot[3] == a;
}

static void test_textures(void) {
    uint8_t out[4 * 4], palette[256 * 4];
    decode_texture(FORMAT_16, (const uint8_t[]){0x1F, 0x80, 0xE0, 0x03}, 2, 0, NULL, out);
    check(is(out, 0xF8, 0, 0, 0x80) && is(out + 4, 0, 0xF8, 0, 0), "16 bits: red comes first, and the top bit is the alpha");
    decode_texture(FORMAT_24, (const uint8_t[]){1, 2, 3}, 1, 0, NULL, out);
    check(is(out, 1, 2, 3, 0x80), "24 bits are always solid");
    for (int i = 0; i < 256; i++)
        memset(palette + i * 4, i, 4);
    decode_texture(FORMAT_8, (const uint8_t[]){7, 8, 16, 0xF8}, 4, FORMAT_32, palette, out);
    check(out[0] == 7 && out[4] == 16 && out[8] == 8 && out[12] == 0xF8, "256 colours: the second and third row of eight change places");
    decode_texture(FORMAT_4, (const uint8_t[]){0x98}, 2, FORMAT_32, palette, out);
    check(out[0] == 8 && out[4] == 9, "16 colours: the left dot is in the lower half, and the palette is in order");
}

static bool blends_to(uint32_t number, BlendWay way, Factor source, Factor target) {
    Blend b;
    return blend_from_engine(number, &b) && b.way == way && b.source == source && b.target == target;
}

static void test_blends(void) {
    const uint32_t ON = 1 << 24;
    Blend untouched = {9, 9, 9};
    check(blends_to(ON | 0x32, BLEND_ADD, FACTOR_SOURCE_ALPHA, FACTOR_REST_OF_SOURCE_ALPHA), "the usual blend");
    check(blends_to(ON | 0x12, BLEND_ADD, FACTOR_SOURCE_ALPHA, FACTOR_ONE), "adding light");
    check(blends_to(ON | 0x822, BLEND_TARGET_LESS_SOURCE, FACTOR_SOURCE_ALPHA, FACTOR_SOURCE_ALPHA), "taking away");
    check(blends_to(ON | 0x31, BLEND_SOURCE_LESS_TARGET, FACTOR_ONE, FACTOR_SOURCE_ALPHA), "one that does not do what its number says");
    check(blends_to(0x32, BLEND_ADD, FACTOR_ONE, FACTOR_ZERO), "blending off");
    check(!blend_from_engine(ON | 0x28, &untouched) && untouched.way == 9, "a blend the engine has not got changes nothing");
}

static void test_depth(void) {
    check(depth_from_ps2(0) == 0 && depth_from_ps2(1) > 0, "the farthest depth is 0");
    check(depth_from_ps2(16777000) > depth_from_ps2(16776999), "every step of a scene's depth stays apart");
    check(depth_from_ps2((uint32_t)-0x10) > depth_from_ps2((uint32_t)-0x18) && depth_from_ps2((uint32_t)-0x20) > depth_from_ps2(16777000),
          "the menus' depths are in order, in front of the scene");
    check(depth_from_ps2(0xFFFFFFFF) <= 1, "the nearest depth is not past 1");
}

static bool near(float a, float b) { return fabsf(a - b) < 1e-5f; }

static void test_shapes(void) {
    ShapeList list = {0};
    ShapeLook look = {.scissor = {0, 0, 512, 448}, .effects = 5};
    ShapeCorner box[2] = {{.x = 0, .y = 0, .colour = 1}, {.x = 256, .y = 448, .colour = 0x80112233}};
    shapes_add(&list, &look, SHAPE_BOX, box);
    shapes_add(&list, &look, SHAPE_BOX, box);
    check(list.draw_count == 1 && list.vertex_count == 12, "shapes that look the same are one draw");
    look.scissor = (Rectangle){10, 10, 1, 1};
    shapes_add(&list, &look, SHAPE_LINE, box);
    check(list.draw_count == 2 && list.draws[1].first == 12, "another look begins another draw");
    check(is(list.vertices[0].colour, 0x11, 0x22, 0x33, 0x80), "a box has its second corner's colour");
    ShapeList placed = {0};
    shapes_place(&list, 0, 2, &(View){512, 448, 1024, 896, 1024, 1024}, &placed);
    check(near(placed.vertices[1].x, 1.0f / 1024), "half a dot of the target is added");
    check(placed.vertices[0].x < -1 && placed.vertices[0].y > 1, "a high box reaches past every border it touches");
    check(placed.draws[1].scissor.x == 20 && placed.draws[1].scissor.width == 2, "the scissor grows with the picture");
    check(list.draws[1].scissor.x == 10 && list.vertices[0].x == 0, "a list stays as it was, to be placed again");
    box[1].x = 512;
    look.scissor = (Rectangle){0, 0, 512, 448};
    shapes_add(&list, &look, SHAPE_BOX, box);
    shapes_place(&list, 1, 3, &(View){512, 448, 1200, 600, 800, 1200}, &placed);
    check(placed.draw_count == 2 && placed.draws[1].first == 6, "a part of a list can be placed alone");
    check(placed.vertices[6].x < -1 && placed.vertices[7].x > 1, "a plain box over the whole width fills a wider picture");
    check(near(placed.vertices[0].x, -1 + (200 + 0.5f) / 600), "anything else stays in the middle of it");

    // A backdrop with a texture of 1 dot for each dot of the picture, and the frame's two sides. 200 dots of the target, 128 of the picture, lie beside it on
    // each side.
    static char texture;
    const View wide = {512, 448, 1200, 600, 800, 1200};
    shapes_clear(&list);
    look.texture = (GraphicsTexture *)&texture;
    look.side = FROM_SIDE_TO_SIDE;
    box[1].s = 512;
    shapes_add(&list, &look, SHAPE_BOX, box);
    look.texture = NULL;
    look.side = AT_THE_LEFT;
    shapes_add(&list, &look, SHAPE_BOX, (ShapeCorner[]){{.x = 0, .y = 0}, {.x = 16, .y = 448}});
    look.side = AT_THE_RIGHT;
    shapes_add(&list, &look, SHAPE_BOX, (ShapeCorner[]){{.x = 496, .y = 0}, {.x = 512, .y = 448}});
    shapes_place(&list, 0, 3, &wide, &placed);
    const Vertex *v = placed.vertices;
    float dots_each = (v[1].s - v[0].s) / (v[1].x - v[0].x);
    check(v[0].x < -1 && v[1].x > 1 && near(dots_each / 384, 1) && fabsf(v[0].s + 128) < 1, "a backdrop's pattern goes on at both sides, at its size");
    check(placed.draw_count == 3 && v[6].x < -1 && near(v[7].x, -1 + (25 + 0.5f) / 600), "a left side lies at the picture's left edge");
    check(near(v[12].x, 1 - (25 - 0.5f) / 600) && v[13].x > 1, "a right side at its right edge");
    shapes_place(&list, 0, 3, &(View){512, 448, 512, 448, 512, 512}, &placed);
    check(near(placed.vertices[0].x, -1 + 0.5f / 256) && placed.vertices[0].s == 0 && placed.vertices[1].s == 512, "in the TV's shape nothing moves");
    shapes_place(&list, 0, 3, &(View){512, 448, 1200, 600, 800, 800}, &placed);
    check(placed.draws[0].scissor.x == 200 && placed.draws[0].scissor.width == 800 && placed.vertices[0].s == 0, "where a page is shown as on a TV, its sides stay black");
    shapes_place(&list, 0, 3, &(View){512, 448, 1200, 600, 800, 1000}, &placed);
    check(placed.draws[0].scissor.x == 100 && near(placed.vertices[7].x, -1 + (100 + 25 + 0.5f) / 600), "a narrower camera has the frame at its own edge");
    shapes_clear(&list);
    look.side = IN_THE_MIDDLE;
    shapes_add(&list, &look, SHAPE_BOX, (ShapeCorner[]){{.x = 0, .y = 0}, {.x = 512, .y = 16}});
    shapes_add(&list, &look, SHAPE_BOX, (ShapeCorner[]){{.x = 0, .y = 0}, {.x = 100, .y = 448}});
    look.side = UP_TO_THE_SIDE;
    look.texture = (GraphicsTexture *)&texture;
    shapes_add(&list, &look, SHAPE_BOX, (ShapeCorner[]){{.x = 0, .y = 30, .s = 1}, {.x = 100, .y = 40, .s = 16}});
    shapes_place(&list, 1, 2, &wide, &placed);
    check(placed.vertices[0].x < -1 && placed.vertices[0].s == 1 && near(placed.vertices[1].x, -1 + (200 + 156.25f + 0.5f) / 600),
          "a line up to the side is drawn out as far as the wider picture's");
    shapes_place(&list, 0, 1, &wide, &placed);
    check(placed.vertices[0].y > 1 && placed.vertices[2].y < 1 && placed.vertices[2].y > 0, "a bar over the whole width covers the picture's first dots");
    check(near(placed.vertices[6].x, -1 + (200 + 0.5f) / 600), "a high box that is of the middle does not move to the side");
    free(placed.vertices);
    free(placed.draws);
    free(list.vertices);
    free(list.draws);
}

enum { WATCHED_ACROSS = 200, WATCHED_DOWN = 20 };
static uint8_t watched[5][WATCHED_ACROSS * WATCHED_DOWN * 4];

// In these pictures of a grey wall: a line over it, this long.
static void draw_line(int first, int last, int across, uint8_t light) {
    memset(watched, 100, sizeof watched);
    for (int i = first; i <= last; i++)
        for (int x = 0; x < across; x++)
            memset(&watched[i][(10 * WATCHED_ACROSS + x) * 4], light, 4);
}

static bool finds(int steps, Flash *flash) {
    uint8_t *pictures[] = {watched[0], watched[1], watched[2], watched[3], watched[4]};
    return find_flash(pictures, steps, WATCHED_ACROSS, WATCHED_DOWN, flash);
}

static void test_watch(void) {
    Flash flash;
    draw_line(1, 1, 180, 0);
    check(finds(1, &flash) && flash.is_dark && flash.dots == 180 && flash.top == 10 && flash.bottom == 10, "a dark line for one step is found");
    draw_line(1, 3, 180, 255);
    check(!finds(1, &flash) && !finds(2, &flash) && finds(3, &flash) && !flash.is_dark, "a bright one for three steps, and only as such");
    draw_line(1, 4, 180, 0);
    check(!finds(3, &flash), "what stays is no flash");
    draw_line(1, 1, 100, 0);
    check(!finds(1, &flash), "neither is what is short");
    draw_line(1, 1, 180, 0);
    memset(watched[2], 0, sizeof watched[2]);
    check(!finds(1, &flash), "nor a cut to another picture");
}

static void test_films(void) {
    const float tv = 4.0f / 3, wide = 16.0f / 9, widest = 21.0f / 9;
    check(film_growth(320, tv) == 1 && film_growth(448, wide) == 1 && film_growth(416, wide) == 1, "a film stays in a TV's picture, and one that fills it or lies behind a menu in any");
    check(near(film_growth(320, wide), wide / tv) && near(film_growth(320, widest), 1.4f) && near(film_growth(368, wide), 448.0f / 368),
          "it grows to the sides of the picture, or until its black is used up");
    static ShapeList list;
    char film, letters;
    ShapeLook look = {.texture = (GraphicsTexture *)&film};
    shapes_clear(&list);
    shapes_add(&list, &look, SHAPE_BOX, (ShapeCorner[]){{.x = 0, .y = 64}, {.x = 640, .y = 384}});
    look.texture = (GraphicsTexture *)&letters;
    shapes_add(&list, &look, SHAPE_BOX, (ShapeCorner[]){{.x = 300, .y = 340}, {.x = 310, .y = 360}});
    shapes_add(&list, &look, SHAPE_BOX, (ShapeCorner[]){{.x = 300, .y = 362}, {.x = 310, .y = 382}});
    shapes_add(&list, &look, SHAPE_BOX, (ShapeCorner[]){{.x = 300, .y = 70}, {.x = 310, .y = 90}});
    shapes_add(&list, &look, SHAPE_BOX, (ShapeCorner[]){{.x = 300, .y = 210}, {.x = 310, .y = 230}});
    look.texture = NULL;
    shapes_add(&list, &look, SHAPE_BOX, (ShapeCorner[]){{.x = 0, .y = 384}, {.x = 640, .y = 448}});
    shapes_add(&list, &look, SHAPE_BOX, (ShapeCorner[]){{.x = 0, .y = 0}, {.x = 640, .y = 64}});
    shapes_add(&list, &look, SHAPE_BOX, (ShapeCorner[]){{.x = 0, .y = 0}, {.x = 640, .y = 448}});
    film_captions_follow(&list, 320, 1.25f, (GraphicsTexture *)&film, 640);
    const Vertex *v = list.vertices;
    check(v[0].y == 64 && v[5].y == 384, "the film itself is not moved");
    check(v[6].y == 380 && v[11].y == 400 && v[12].y == 402 && v[17].y == 422, "a caption goes down as far as the film's edge, and keeps its size");
    check(v[18].y == 30 && v[24].y == 210, "what is at the top goes up; the middle stays");
    check(v[30].y == 424 && v[35].y == 448 && v[36].y == 0 && v[41].y == 24, "the game's own bars draw back with the film");
    check(v[42].y == 0 && v[47].y == 448, "a fade stays");
    shapes_clear(&list);
    look.texture = (GraphicsTexture *)&letters;
    shapes_add(&list, &look, SHAPE_BOX, (ShapeCorner[]){{.x = 300, .y = 340}, {.x = 310, .y = 360}});
    shapes_add(&list, &look, SHAPE_BOX, (ShapeCorner[]){{.x = 300, .y = 400}, {.x = 310, .y = 420}});
    film_captions_follow(&list, 320, 1.4f, (GraphicsTexture *)&film, 640);
    check(list.vertices[11].y == 448 && list.vertices[0].y == 368, "never off the screen, and lines stay as far apart as they were");
}

static bool is_original(PictureSettings s) {
    return !s.resolution.across && !s.sharp_textures && s.edges == EDGES_OFF && s.shadows == SHADOWS_ORIGINAL && s.shape == SHAPE_OF_TV && !s.fill_films &&
           s.frame_rate == RATE_30;
}

static void test_settings(void) {
    check(!is_original(picture_settings()) && picture_settings().edges == EDGES_MSAA_4 && !picture_settings_were_chosen(), "without a word the look is clean, and nobody has chosen it");
    check(picture_setting("look", "original") && is_original(picture_settings()) && picture_settings_were_chosen(), "the original's look");
    check(picture_setting("edges", "msaa4") && picture_settings().edges == EDGES_MSAA_4, "a setting changes at once");
    check(!picture_setting("edges", "fxaa") && picture_settings().edges == EDGES_MSAA_4, "a value that does not exist changes nothing");
    check(!picture_setting("resolution", "150") && !picture_setting("resolution", "1920x") && !picture_setting("resolution", "1920x1080p") &&
          !picture_setting("resolution", "8000x1080") && !picture_setting("resolution", "1920x100") && 
          picture_setting("resolution", "1920X1080") && picture_settings().resolution.down == 1080, "a size in dots, within bounds");
    check(strcmp(picture_setting_now("resolution"), "1920x1080") == 0 && picture_setting("resolution", "native") && !picture_settings().resolution.across, "and the screen's own");
    check(picture_setting("shape", "16:10") && picture_shape_width(picture_settings().shape) == 1.6f, "the shapes have their widths");
    check(picture_setting("films", "fill") && picture_settings().fill_films && !picture_setting("films", "stretch"), "films");
    check(picture_setting("frame_rate", "120") && picture_settings().frame_rate == RATE_120 && !picture_setting("frame_rate", "90"), "the rates there are");
    check(picture_setting("vsync", "adaptive") && picture_settings().vsync == VSYNC_ADAPTIVE, "the ways to wait for the screen");
    check(!picture_setting("colour", "on"), "a name that does not exist");
    picture_settings_original_mode(true);
    check(is_original(picture_settings()), "original mode has none of them");
    picture_settings_original_mode(false);
    check(picture_setting_values("shape") && !picture_setting_values("colour"), "the names that there are");
    picture_setting("look", "original");
}

static void test_smaller_copies(void) {
    const uint8_t dots[4][4] = {{200, 0, 0, 0x80}, {0, 0, 0, 0}, {200, 0, 0, 0x80}, {0, 0, 0, 0}};
    check(copies_of(8, 2) == 4 && copies_of(1, 1) == 1, "copies go down to one dot");
    uint8_t *all = with_smaller_copies(dots[0], 2, 2, 2);
    check(is(all + 4, 200, 0, 0, 0), "a clear dot takes the colour beside it and stays clear");
    check(is(all + 16, 200, 0, 0, 0x40), "half of a copy's dots are clear: its colour stays, its alpha is half");
    free(all);
    uint8_t fence[256 * 4] = {0};
    check(!has_holes(fence, 16, 16), "a texture that is all clear has no holes");
    for (int i = 0; i < 128; i++)
        fence[i * 4 + 3] = 0x80;
    check(has_holes(fence, 16, 16), "one that is half clear has");
}

static void test_texture_parts(void) {
    MeshVertex v[9] = {0};
    const float places[9][2] = {{0, 0}, {0.5f, 0}, {0, 0.5f}, {0.5f, 0}, {0.5f, 0.5f}, {0, 0.5f}, {0.6f, 0.6f}, {1, 0.6f}, {1, 1}};
    const uint32_t corners[9] = {10, 11, 12, 13, 14, 15, 16, 17, 18};
    for (int i = 0; i < 9; i++)
        memcpy(v[i].texture, places[i], sizeof places[i]);
    MeshVertex all[19] = {0};
    memcpy(all + 10, v, sizeof v);
    find_texture_parts(all, 10, 9, corners, 9);
    check(all[10].part == all[14].part && all[10].part == 0x80800000u, "triangles that share a place are one part");
    check(all[16].part == 0xFFFF9999u, "others are another");
    all[18].texture[0] = 3;
    find_texture_parts(all, 10, 9, corners, 9);
    check(all[16].part == WHOLE_TEXTURE && all[10].part == 0x80800000u, "a part that repeats has no edge");
}

static void test_movie_colours(void) {
    const uint8_t bright[4] = {16, 235, 81, 0}, blue[1] = {128}, red[1] = {128}, for_red_blue[1] = {90}, for_red_red[1] = {240};
    uint8_t out[16];
    movie_colours(&(MoviePicture){2, 2, {bright, blue, red}, {2, 1, 1}, 0}, out);
    check(is(out, 0, 0, 0, 0x80) && is(out + 4, 255, 255, 255, 0x80) && out[12] == 0, "a movie's black and white");
    movie_colours(&(MoviePicture){2, 2, {bright, for_red_blue, for_red_red}, {2, 1, 1}, 0}, out);
    check(out[8] >= 253 && out[9] <= 2 && out[10] <= 2, "a movie's red");
}

static void test_texture_names(void) {
    TextureName name;
    check(texture_name_read("142144552c852d89-7523386adf5529bb-00005dd4.dds", &name) && name.dots == 0x142144552c852d89 && name.form == 0x5dd4, "a pack's file name is read");
    check(texture_name_read("97f7187d1612229-1-5dd3", &name) && name.dots == 0x97f7187d1612229 && name.colours == 1, "so is one without its first zeros");
    check(!texture_name_read("wall.dds", &name) && !texture_name_read("12-34", &name) && !texture_name_read("1-2-3-4", &name) && !texture_name_read("", &name),
          "other names are none");
    static uint8_t dots[128 * 128], palette[1024];
    TextureName plain, other;
    check(texture_name(FORMAT_4, 128, 128, dots, palette, &plain) && plain.form == 0x5dd4, "4 bits, 128 by 128: 5dd4");
    check(texture_name(FORMAT_8, 64, 64, dots, palette, &plain) && plain.form == 0x5993, "8 bits, 64 by 64: 5993");
    bool all_differ = true;
    for (int i = 0; i < 64 * 64; i++) {
        dots[i] = 1;
        all_differ &= texture_name(FORMAT_8, 64, 64, dots, palette, &other) && other.dots != plain.dots && other.colours == plain.colours;
        dots[i] = 0;
    }
    check(all_differ, "every dot counts");
    texture_name(FORMAT_8, 64, 64, dots, palette, &plain);
    palette[4 * 8] = 1;                                 // number 16 stands in place 8
    texture_name(FORMAT_8, 64, 64, dots, palette, &other);
    uint8_t in_order[1024] = {[4 * 16] = 1};
    check(other.colours != plain.colours && other.colours == texture_sum(in_order, sizeof in_order), "colours count in the order of their numbers");
    check(!texture_name(FORMAT_8, 48, 64, dots, palette, &name) && !texture_name(FORMAT_32, 64, 64, dots, palette, &name), "odd sizes and other forms have no name");
}

// The picture's file, with `size` bytes after the head
static const char *dds_file(const char *letters, uint8_t width, uint8_t height, uint8_t levels, const uint8_t *data, size_t size) {
    static const char path[] = "test-picture.dds";
    uint8_t head[128] = {'D', 'D', 'S', ' ', 124, [12] = height, [16] = width, [28] = levels, [76] = 32, [80] = 4};
    memcpy(head + 84, letters, 4);
    FILE *file = fopen(path, "wb");
    check(file && fwrite(head, 1, sizeof head, file) == sizeof head && fwrite(data, 1, size, file) == size && fclose(file) == 0, "a file for the test");
    return path;
}

static uint8_t on_card[4 * 4 * 4 + 2 * 2 * 4 + 4];
static int32_t card_levels;
static GraphicsTexture *keep_dots(int32_t width, int32_t height, int32_t levels, const void *dots) {
    card_levels = levels;
    memcpy(on_card, dots, (size_t)(width * height * 4));
    return NULL;
}

static void test_packed_pictures(void) {
    // Alpha 255 and 0 by turns, colours red and blue by turns
    const uint8_t block[16] = {255, 0, 0x08, 0x82, 0x20, 0x08, 0x82, 0x20, 0x00, 0xF8, 0x1F, 0x00, 0x44, 0x44, 0x44, 0x44};
    uint8_t three[48];
    for (int i = 0; i < 3; i++)
        memcpy(three + 16 * i, block, 16);
    const char *fault = NULL;
    PackedPicture picture = packed_picture_read(dds_file("DXT5", 4, 4, 3, three, 48), &fault);
    check(!fault && picture.form == PACKED_BC3 && picture.width == 4 && picture.levels == 3, "a packed picture with its smaller copies is read");
    uint64_t bytes;
    const Graphics without = {.make_texture = keep_dots};
    packed_picture_to_card(&without, &picture, &bytes);
    check(card_levels == 3 && bytes == 84 && is(on_card, 255, 0, 0, 255) && is(on_card + 4, 0, 0, 255, 0), "a card that cannot read it gets plain dots");
    packed_picture_drop_largest(&picture);
    check(picture.width == 2 && picture.levels == 2, "without its largest copy");
    packed_picture_free(&picture);
    packed_picture_read(dds_file("DXT5", 4, 4, 3, three, 47), &fault);
    check(fault != NULL, "a file that is cut off is refused");
    fault = NULL;
    packed_picture_read(dds_file("DXT3", 4, 4, 1, three, 48), &fault);
    check(fault != NULL, "so is another form");
    fault = NULL;
    packed_picture_read(dds_file("DXT5", 0, 4, 1, three, 48), &fault);
    check(fault != NULL, "and a picture without a width");
    remove("test-picture.dds");
}

static void test_packing(void) {
    enum { WIDE = 64, HIGH = 32 };
    static uint8_t dots[WIDE * HIGH * 4], out[WIDE * HIGH * 4];
    for (int i = 0; i < WIDE * HIGH; i++) {
        int x = i % WIDE, y = i / WIDE;
        dots[4 * i] = (uint8_t)(x * 4);
        dots[4 * i + 1] = (uint8_t)(y * 8);
        dots[4 * i + 2] = 90;
        dots[4 * i + 3] = (uint8_t)(y < 8 ? 255 : y < 16 ? 0 : x * 2);
    }
    uint32_t size = 0;
    uint8_t *file = pack_picture(dots, WIDE, HIGH, &size);
    FILE *to = fopen("test-picture.dds", "wb");
    check(file && to && fwrite(file, 1, size, to) == size && fclose(to) == 0, "a picture is packed");
    free(file);
    const char *fault = NULL;
    PackedPicture picture = packed_picture_read("test-picture.dds", &fault);
    check(!fault && picture.width == WIDE && picture.height == HIGH && picture.levels == 7, "and read again, with every smaller copy");
    packed_picture_dots(&picture, out);
    int off = 0, alpha_off = 0;
    for (int i = 0; i < WIDE * HIGH; i++) {
        int alpha = dots[4 * i + 3] > 128 ? 128 : dots[4 * i + 3];
        alpha_off = abs(out[4 * i + 3] - alpha) > alpha_off ? abs(out[4 * i + 3] - alpha) : alpha_off;
        for (int c = 0; alpha && c < 3; c++)
            off = abs(out[4 * i + c] - dots[4 * i + c]) > off ? abs(out[4 * i + c] - dots[4 * i + c]) : off;
    }
    check(alpha_off <= 1 && out[3] == 128 && out[4 * 10 * WIDE + 3] == 0, "solid stays wholly solid and clear wholly clear");
    check(off <= 14, "colours that run both ways stay near");
    packed_picture_free(&picture);
    remove("test-picture.dds");
    check(!pack_picture(dots, 62, 32, &size), "a size that has no whole blocks is refused");
}

// Somebody close to the camera throws a shadow whose faces reach across the whole picture and past it.
static void test_large_face(void) {
    static ShapeList list, placed;
    ShapeLook look = {.settings = {{BLEND_ADD, FACTOR_ONE, FACTOR_ONE}, DEPTH_ABOVE, false, true}, .scissor = {0, 0, 512, 448}};
    const ShapeCorner corners[3] = {{.x = -100, .y = 460}, {.x = 300, .y = -40}, {.x = 620, .y = 200}};
    shapes_clear(&list);
    shapes_add(&list, &look, SHAPE_TRIANGLE, corners);
    shapes_place(&list, 0, 1, &(View){512, 448, 1024, 896, 1024, 1024}, &placed);
    bool stays = true;
    for (int i = 0; i < 3; i++)
        stays &= fabsf(placed.vertices[i].x - ((corners[i].x * 2 + 0.5f) / 512 - 1)) < 1e-4f && fabsf(placed.vertices[i].y - (1 - (corners[i].y * 2 + 0.5f) / 448)) < 1e-4f;
    check(stays, "a slanting face over the whole picture keeps its corners at every size");
}

int main(void) {
    test_packing();
    test_texture_names();
    test_packed_pictures();
    test_textures();
    test_blends();
    test_depth();
    test_shapes();
    test_films();
    test_watch();
    test_large_face();
    test_settings();
    test_smaller_copies();
    test_texture_parts();
    test_movie_colours();
    printf("drawing: %d passed, %d failed\n", passed, failed);
    return failed != 0;
}
