/* The engine's flat drawing (sprite2d.c), told to the renderer in place of the PS2's drawing commands. As in the engine, the "Game"
   shapes take the game's own dots, the "Screen" ones 640 by 448. The engine's other setting, half the lines at a time
   (flPs2State.field), is never used: Gs_SetupDisplay always chooses whole pictures. */
#include "system.h"
#include "ps2mem.h"
#include "sprite2d.h"
#include "fltex.h"
#include "engine_memory_decls.h"
#include "engine_drawing_decls.h"
#include "sprite2d_decls.h"
#include "port/drawing/renderer.h"

typedef struct {
    s16 x0, y0;
    s16 x1, y1;
    u32 color[4];
} GradientRect2D;

#define TOP_DEPTH ((u32)flPs2State.zMax)

u32 convert_color_to_half_intensity(u32 c, s32 alphaOnly);
s16 flPS2ConvScreenY(s16 y);
void flPS2CheckUV(s16 *t, u16 *u, u16 *v);
void settings_test_again(void);             /* settings.c */

/* The PS2 takes 1/16 of a dot and drops the rest. The game's picture is narrower than the 640 the menus count in. */
f32 screen_x(s32 x) {
    return (s32)(16.0f * (x * (flPs2State.width / 640.0f))) / 16.0f;
}

static ShapeCorner corner(f32 x, f32 y, u32 z, u32 colour) {
    ShapeCorner c;
    c.x = x;
    c.y = y;
    c.z = z;
    c.s = 0.0f;
    c.t = 0.0f;
    c.colour = colour;
    return c;
}

/* Smoothing takes a dot's colour at its middle, so the menus' pictures start half a dot in. */
static ShapeCorner screen_corner(f32 x, f32 y, u32 z, u32 colour, s32 u, s32 v) {
    ShapeCorner c = corner(x, y, z, colour);
    c.s = u + 0.5f;
    c.t = v + 0.5f;
    return c;
}

static ShapeCorner game_corner(s32 x, s32 y, u32 colour) {
    return corner((s16)flPS2ConvScreenX(x), (s16)flPS2ConvScreenY(y), TOP_DEPTH, colour);
}

static ShapeCorner game_texture_corner(s32 x, s32 y, u32 colour, s32 u, s32 v) {
    ShapeCorner c = game_corner(x, y, colour);
    c.s = u;
    c.t = v;
    return c;
}

/* Whether a corner is inside the PS2's drawing area; a line with an end outside it is not drawn. */
static s32 is_drawable(const ShapeCorner *c) {
    f32 x = c->x + (f32)gScreenOffsetX[0];
    f32 y = c->y + (f32)gScreenOffsetY[0];

    return x >= 0.0f && x <= 4095.0f && y >= 0.0f && y <= 4095.0f;
}

/* The name says rectangle, but the PS2 is told to draw a line between the two corners. */
s32 Sprite2D_DrawRectGame(Rect2D *r) {
    ShapeCorner c[2];
    u32 colour = convert_color_to_half_intensity(r->color, 1);

    if (flPs2State.drawOff != 0) {
        return 1;
    }
    c[0] = game_corner(r->x0, r->y0, colour);
    c[1] = game_corner(r->x1, r->y1, colour);
    if (!is_drawable(&c[0]) || !is_drawable(&c[1])) {
        return 0;
    }
    renderer_shape(SHAPE_LINE, c, 0);
    return 1;
}

s32 Sprite2D_DrawTexRectGame(Sprite2D *s) {
    ShapeCorner c[2];
    u32 colour = convert_color_to_half_intensity(s->color, 0);

    if (flPs2State.drawOff == 0) {
        c[0] = game_texture_corner(s->x, s->y, colour, s->u0, s->v0);
        c[1] = game_texture_corner(s->x + s->w, s->y + s->h, colour, s->u1, s->v1);
        renderer_shape(SHAPE_BOX, c, 1);
    }
    return 1;
}

s32 emit_flat_screen_triangle(FlatTri2D *t) {
    ShapeCorner c[3];
    u32 colour = convert_color_to_half_intensity(t->color, 1);

    if (flPs2State.drawOff == 0) {
        c[0] = game_corner(t->x0, t->y0, colour);
        c[1] = game_corner(t->x1, t->y1, colour);
        c[2] = game_corner(t->x2, t->y2, colour);
        renderer_shape(SHAPE_TRIANGLE, c, 0);
    }
    return 1;
}

s32 Sprite2D_DrawTexTriGame(TexTri2D *t) {
    ShapeCorner c[3];
    s16 *texture = (s16 *)&flTexture[gCurrentTexture - 1];

    if (flPs2State.drawOff == 0) {
        flPS2CheckUV(texture, (u16 *)&t->u0, (u16 *)&t->v0);
        flPS2CheckUV(texture, (u16 *)&t->u1, (u16 *)&t->v1);
        flPS2CheckUV(texture, (u16 *)&t->u2, (u16 *)&t->v2);
        c[0] = game_texture_corner(t->x0, t->y0, 0x80808080, t->u0, t->v0);
        c[1] = game_texture_corner(t->x1, t->y1, 0x80808080, t->u1, t->v1);
        c[2] = game_texture_corner(t->x2, t->y2, 0x80808080, t->u2, t->v2);
        renderer_shape(SHAPE_TRIANGLE, c, 1);
    }
    return 1;
}

s32 Sprite2D_DrawRectScreen(Rect2D *r) {
    ShapeCorner c[2];
    u32 colour = convert_color_to_half_intensity(r->color, 1);

    if (flPs2State.drawOff == 0) {
        c[0] = corner(screen_x(r->x0), r->y0, TOP_DEPTH, colour);
        c[1] = corner(screen_x(r->x1), r->y1, TOP_DEPTH, colour);
        renderer_shape(SHAPE_BOX, c, 0);
    }
    return 1;
}

/* Mode 0 clears only the depth, mode 1 the colour too. Without the last step the turning model of an item, which the menu draws next, had no
   depth test left: its far side showed through its near one. */
s32 Sprite2D_FillScreenRect(u8 mode, u32 c) {
    if (mode <= 1) {
        renderer_clear(mode, c & 0xFFFFFF);
        settings_test_again();
    }
    return 0;
}

/* The headings of the menus and of the map have a line at both sides: a few dots of texture, drawn out as far as the screen's edge. */
static s32 is_line_to_a_side(const Sprite2D *s) {
    enum { MOST_DOTS = 16, AT_LEAST_DRAWN_OUT = 4, WIDTH = 640 };
    s32 dots = s->u1 > s->u0 ? s->u1 - s->u0 + 1 : s->u0 - s->u1 + 1;

    return dots <= MOST_DOTS && s->w >= dots * AT_LEAST_DRAWN_OUT && s->w < WIDTH && (s->x == 0 || s->x + s->w == WIDTH);
}

/* The width and height become 1/16 of a dot by themselves, as in the engine, not with the place added. */
void draw_screen_texture(Sprite2D *s, u32 z) {
    ShapeCorner c[2];
    u32 colour = convert_color_to_half_intensity(s->color, 0);

    if (flPs2State.drawOff == 0) {
        c[0] = screen_corner(screen_x(s->x), s->y, z, colour, s->u0, s->v0);
        c[1] = screen_corner(screen_x(s->x) + screen_x(s->w), s->y + s->h, z, colour, s->u1, s->v1);
        if (is_line_to_a_side(s)) {
            renderer_side(UP_TO_THE_SIDE);
        }
        renderer_shape(SHAPE_BOX, c, 1);
        renderer_side(IN_THE_MIDDLE);
    }
}

s32 Sprite2D_DrawTexRectScreen(Sprite2D *s) {
    draw_screen_texture(s, TOP_DEPTH);
    return 1;
}

s32 Sprite2D_DrawTexTriScreen(Tri2D *t) {
    ShapeCorner c[3];
    u32 colour = convert_color_to_half_intensity(t->color, 0);

    if (flPs2State.drawOff == 0) {
        c[0] = screen_corner(screen_x(t->x0), t->y0, TOP_DEPTH, colour, t->u0, t->v0);
        c[1] = screen_corner(screen_x(t->x1), t->y1, TOP_DEPTH, colour, t->u1, t->v1);
        c[2] = screen_corner(screen_x(t->x2), t->y2, TOP_DEPTH, colour, t->u2, t->v2);
        renderer_shape(SHAPE_TRIANGLE, c, 1);
    }
    return 1;
}

s32 Sprite2D_DrawGradientRect(GradientRect2D *r) {
    ShapeCorner c[4];

    if (flPs2State.drawOff == 0) {
        c[0] = corner(screen_x(r->x0), r->y0, TOP_DEPTH, convert_color_to_half_intensity(r->color[0], 1));
        c[1] = corner(screen_x(r->x1), r->y0, TOP_DEPTH, convert_color_to_half_intensity(r->color[1], 1));
        c[2] = corner(screen_x(r->x0), r->y1, TOP_DEPTH, convert_color_to_half_intensity(r->color[2], 1));
        c[3] = corner(screen_x(r->x1), r->y1, TOP_DEPTH, convert_color_to_half_intensity(r->color[3], 1));
        renderer_shape(SHAPE_STRIP, c, 0);
    }
    return 1;
}

/* A picture whose pattern goes on: from `u` dots in, `across` dots of it. */
void draw_screen_pattern(Sprite2D *s, f32 u, s32 across) {
    ShapeCorner c[2];
    u32 colour = convert_color_to_half_intensity(s->color, 0);

    if (flPs2State.drawOff == 0) {
        c[0] = screen_corner(screen_x(s->x), s->y, TOP_DEPTH, colour, 0, s->v0);
        c[1] = screen_corner(screen_x(s->x) + screen_x(s->w), s->y + s->h, TOP_DEPTH, colour, across, s->v1);
        c[0].s += u;
        c[1].s += u;
        renderer_side(FROM_SIDE_TO_SIDE);
        renderer_shape(SHAPE_BOX, c, 1);
        renderer_side(IN_THE_MIDDLE);
    }
}
