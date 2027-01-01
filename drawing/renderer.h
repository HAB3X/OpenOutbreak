// Draws what the game asks for. The game's side (port/drawing/) calls the functions of port/drawing/renderer.h during a step; they
// are written down here and drawn together when the step is done, at whatever size the window has.
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

// Without this the game runs as before and nothing is drawn. `system` is a name for graphics_named, or null for the first choice.
void renderer_start(const char *system, bool with_window);
void renderer_fit_window(bool at_start);         // a window, not the whole screen: takes the size that was set, or the shape
// Puts the newest finished picture into the window, as wide as a TV would show it. Waits for the screen's refresh, if the setting vsync says so.
// `late`: it missed the one it was meant for.
void renderer_show(bool late);
// The game has asked for all of a step, and now waits until the step's time is over. Until it asks for the next picture, others can be drawn that show the
// way there.
void renderer_step_drawn(void);
// Called once in each step after everything of the game, to draw over it.
void renderer_draw_last(void (*draw)(void));
bool renderer_has_step(void);
uint32_t renderer_steps(void);              // how many so far
// Whether the graphics card still has as many pictures as it may: another one would make the game wait.
bool renderer_is_busy(void);
bool renderer_busy_while_it_waits(void);            // graphics.h
// Asked in the time after renderer_step_drawn: the step's own picture is not drawn any more if it was not yet. For a computer that is too slow, and when
// the pictures between have shown the step already.
void renderer_leave_out(bool leave);
// Makes such a picture the newest: `part` of the way from the step before to this one, at most 1. Nothing when one so far on is there.
void renderer_draw_between(float part);
// Adds the newest picture to a file of one PPM after another.
void renderer_film(FILE *film);
// A place in a window of this size, in the picture the game draws its menus in, 640 by 448. Beside the picture it lies outside of that.
void renderer_place_in_picture(int32_t width, int32_t height, float x, float y, float *picture_x, float *picture_y);
// Prints what --time asked for (picture_times.h).
void renderer_print_times(void);
// For the tool that looks for the ends of the sets: a picture is shown as wide as it is, and wide_cameras.h does not count.
void renderer_show_every_side(void);
// For tests: every part of a room is drawn, also those in front of the camera.
void renderer_show_every_part(void);
// Whether the game shows only the room and words in the step that begins: platform/player.c knows.
void renderer_step_has_messages(bool messages);
// How many of the window's dots this many of the game's picture take.
int32_t renderer_size_in_window(int32_t width, int32_t height, int32_t size);
// For tests: the original on the old port's runtime plays its movies too slowly to be compared.
void renderer_hide_movies(void);
// Writes the next picture that is finished to a file (PPM), 512 by 448 dots when there is no window.
void renderer_save_next(const char *file);
// The same for the picture finished last.
void renderer_save_finished(const char *file);
// Its dots as the player sees them, without the pointer: red, green, blue. The caller frees them. Null before the first picture.
uint8_t *renderer_finished_dots(int32_t *width, int32_t *height);
// Adds a flat shape with a look of its own; nothing when nothing is drawn.
struct ShapeLook;
struct ShapeCorner;
enum ShapeKind;
void renderer_add_shape(const struct ShapeLook *look, enum ShapeKind kind, const struct ShapeCorner *corners);
// The picture that is being made fills a wide window, though it shows no room: a page of our own with a backdrop for it.
void renderer_page_is_wide(void);
// Until renderer_group_ends the game's flat pictures are moved together: the dot `from` of its picture, 640 by 448, goes to `to`, and all round it is `scale` times as
// large and `solid`, 0 to 1, times as solid.
void renderer_group(float from_x, float from_y, float to_x, float to_y, float scale, float solid);
void renderer_group_ends(void);
// Where the last picture began at the left, in the menus' dots: 0 as on a TV, less than 0 in a wider one.
float renderer_left_edge(void);
// Whether anything is drawn at all, and a texture for such a shape. drawing/textures.h frees it.
bool renderer_draws(void);
struct GraphicsTexture;
struct GraphicsTexture *renderer_make_texture(int32_t width, int32_t height, const uint8_t *dots);
int32_t renderer_most_samples(void);         // for each dot, that the graphics card can take
void renderer_game_size(int32_t *width, int32_t *height);
// Adds a mesh to the picture (null for corners that are ready), in its turn among the shapes and with their present look. Answers its EFFECT_ numbers for the shader.
struct Mesh;
struct MeshDraw;
uint32_t renderer_mesh(struct Mesh *mesh, const struct MeshDraw *draw, bool textured);
