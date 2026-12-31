// The shapes of the picture being made: the list the game's calls fill and the graphics layer draws.
#pragma once

#include "../port/drawing/renderer.h"
#include "graphics.h"

// One shape as the game asked for it, so that it can be known again in the next step (flat_between.h).
typedef struct Piece {
    uint64_t key;                         // from its texture and its look; not from where it is
    uint32_t first, count;                // of its vertices
    float texture_size[2];                // in dots, for one that repeats; else 0
    float went[4], brighter;              // since the step before: its left, upper, right and lower side, and its colour
    bool fixed;                           // never mixed: it belongs to the shadows, which are worked out anew
} Piece;

typedef struct ShapeList {
    Vertex *vertices;                     // x and y are in dots of the game's picture, in what shapes_place makes -1 to 1
    Draw *draws;                          // scissor too
    Piece *pieces;                        // in order of their vertices
    uint32_t vertex_count, vertex_room, draw_count, draw_room, piece_count, piece_room;
} ShapeList;

typedef struct ShapeLook {
    DrawSettings settings;
    GraphicsTexture *texture;
    Rectangle scissor;
    uint32_t effects;
    bool into_second;                     // Draw.into_second
    uint8_t side;                         // PictureSide
    uint32_t picture;                     // the texture by a number that stays when its dots change; 0 for none
    int32_t picture_size[2];              // in dots
    float larger_across, larger_down;     // so many times is the texture larger than the game's, which counts places in dots of its own; 0 for no difference
} ShapeLook;

// As a look's texture: the second picture (Graphics.draw), which is not made yet while the shapes are written down. Its places count in dots
// of the game's picture.
extern GraphicsTexture *const SECOND_PICTURE;

void shapes_add(ShapeList *list, const ShapeLook *look, enum ShapeKind kind, const ShapeCorner *corners);
// A draw of its own, in its turn among the shapes. The rest of the record is the caller's to fill.
Draw *shapes_add_mesh(ShapeList *list, const ShapeLook *look);
// Where the game's picture goes in a target. A target wider than the TV's shape has it in the middle, and room beside it.
typedef struct View {
    float width, height;                  // the game's picture, in its dots
    int32_t across, down;                 // the target's
    int32_t tv_across;                    // of these, how many the game's picture takes
    int32_t shown_across;                 // and how many show anything, in the middle too; the rest stays black
} View;
// Draws `from` to `to` of a list as the graphics layer takes them, into `placed`, whose old content goes. The list stays as it is, so that a step can
// be drawn more than once. Boxes over the whole width fill all that is shown of a wider target as well when they are plain (a fade, a tint) or their side says so.
void shapes_place(const ShapeList *list, uint32_t from, uint32_t to, const View *view, ShapeList *placed);
// Puts the second picture where the shapes ask for it. Answers whether any draw goes into it.
bool shapes_use_second(ShapeList *list, GraphicsTexture *second);
void shapes_clear(ShapeList *list);
