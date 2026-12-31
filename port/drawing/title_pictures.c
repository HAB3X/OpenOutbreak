/* The drawing functions of the title program that wrote the PS2's commands themselves (title.c, own2_f2.c). */
#include "sprite2d.h"

void draw_screen_texture(Sprite2D *s, u32 z);       /* sprites.c */

/* The pictures of the select screens, which lie over each other. */
void Sprite2D_DrawTexRectAtDepth(Sprite2D *s, s32 z) {
    draw_screen_texture(s, z);
}

#ifdef VERSION_F2
#include "system.h"
#include "collection.h"
#include "capcom/render_state.h"
#include "sprite2d_decls.h"
#include "port/drawing/renderer.h"

u32 convert_color_to_half_intensity(u32 c, s32 alphaOnly);
f32 screen_x(s32 x);
void draw_screen_pattern(Sprite2D *s, f32 u, s32 across);

/* One of the two layers of clouds that move behind OPTIONS and other pages. */
void Sprite_DrawScrollStrip(f32 u, Sprite2D *s) {
    enum { ACROSS = 511 };

    draw_screen_pattern(s, u, ACROSS);
}

/* A plain box at a depth of its own. */
void draw_filled_rectangle(Rect2D *r, s32 z) {
    ShapeCorner c[2] = {{0}};

    if (flPs2State.drawOff == 0) {
        c[0].x = screen_x(r->x0);
        c[0].y = r->y0;
        c[1].x = screen_x(r->x1);
        c[1].y = r->y1;
        c[0].z = c[1].z = z;
        c[0].colour = c[1].colour = convert_color_to_half_intensity(r->color, 1);
        renderer_shape(SHAPE_BOX, c, 0);
    }
}

/* A picture of the collection at full size, on ground of its own. The menu keeps its dots, one number each, and the 256 colours they stand for. The in-game
   menu, whose numbers for textures these are, is not there at the same time. */
enum { PICTURE_TEXTURE = ENGINE_TEXTURES + 1, DOTS_8_BIT = 0x13, COLOURS_32_BIT = 0 };

void game_CollectionPicture_BuildPackets(void);

void CollectionPicture_BuildPackets(void) {
    game_CollectionPicture_BuildPackets();      /* finds the dots and the colours; the commands it also writes go nowhere */
    renderer_texture_sent(PICTURE_TEXTURE);
    renderer_palette_sent(PICTURE_TEXTURE);
}

void CollectionPicture_DrawPackets(void) {
    CollectionWork *w = gCollectionWork;
    TextureSource source;
    ShapeCorner c[2] = {{0}};
    f32 width = w->w[w->unk54];
    f32 height = w->h[w->unk54];
    f32 across = screen_x(640) / 640.0f;

    if (w->unk2240 == 0 || flPs2State.drawOff != 0) {
        return;
    }
    begin_render_pass_once();
    flSetRenderState(RS_ALPHA_TEST, 5);
    flSetRenderState(RS_ALPHA_REF, 0);
    flSetRenderState(RS_ZWRITE, 0);
    set_blend_mode(4, 5);
    source.handle = PICTURE_TEXTURE | PICTURE_TEXTURE << 16;
    source.format = DOTS_8_BIT;
    source.width = width;
    source.height = height;
    source.dots = (u32)w->pixels;
    source.palette_format = COLOURS_32_BIT;
    source.palette = (u32)w->clut;
    renderer_texture(&source, 1);
    renderer_texture_sharp(0);
    c[0].x = across * w->x;
    c[0].y = w->y;
    c[1].x = c[0].x + across * width * w->shown;
    c[1].y = c[0].y + 0.9f * height * w->shown;                 /* its dots are a little lower than wide */
    c[0].z = c[1].z = 0xFFFFFFFF;
    c[1].s = width - 0.5f;
    c[1].t = height - 0.5f;
    c[0].colour = c[1].colour = w->tint;
    renderer_shape(SHAPE_BOX, c, 1);
    flSetRenderState(RS_ZWRITE, 1);
}
#endif
