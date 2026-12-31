/* The pictures of the in-game menu: item icons, the files' pictures, the map's rooms and the menu's background. On the PS2 the menu writes each
   one as a list of the graphics chip's commands into one of two lists, and sends the list when the page is complete. The lists stay
   where the menu keeps them, but what stands in them is ours: one MenuPicture for each. */
#include "common.h"
#include "capcom/render_state.h"
#include "map_state.h"
#include "sprite2d.h"
#include "files_background.h"
#include "item_msg_bg.h"
#include "port/drawing/renderer.h"

/* The engine's numbers for blends (blend.c turns them into factors) */
enum {
    BLEND_NORMAL = 0x1000032,
    BLEND_KEEP = 0x1000811,             /* what is there less the new colour. The menu's new colour is black: only the alpha changes */
    BLEND_ADD = 0x1000011,
    BLEND_ADD_BY_ALPHA_THERE = 0x1000014,
    BLEND_MIX_BY_ALPHA_THERE = 0x1000054
};
enum { DOTS_8_BIT = 0x13, DOTS_4_BIT = 0x14, COLOURS_32_BIT = 0 };
enum { DEPTH_ALWAYS = 1, DEPTH_AT_LEAST = 2 };              /* drawing/graphics.h */
enum { NOT_EQUAL = 5, ALWAYS = 7 };                         /* RS_CMP_ numbers */

/* The renderer's numbers for these textures and palettes come after the engine's own. */
enum {
    BACKGROUND_PARTS = 7, BACKGROUND_PALETTES = 16, ICON_ROWS = 0x75, ICON_PALETTES = 2, FILE_PICTURES = 7, MAP_PALETTES = 3,
    BACKGROUND_TEXTURE = ENGINE_TEXTURES + 1,
    ICON_TEXTURE = BACKGROUND_TEXTURE + BACKGROUND_PARTS,
    FILE_TEXTURE = ICON_TEXTURE + ICON_ROWS,
    MAP_TEXTURE = FILE_TEXTURE + FILE_PICTURES,
    BACKGROUND_PALETTE = ENGINE_TEXTURES + 1,
    ICON_PALETTE = BACKGROUND_PALETTE + BACKGROUND_PALETTES,
    FILE_PALETTE = ICON_PALETTE + ICON_PALETTES,
    MAP_PALETTE = FILE_PALETTE + FILE_PICTURES,
    PALETTES = MAP_PALETTE + MAP_PALETTES - BACKGROUND_PALETTE
};

typedef struct MenuPicture {
    u64 texture_places[3];      /* the first and the last are a corner each, in 1/16 of a dot: v in the upper half. The menu writes there
                                   itself for what slides (write_background_scroll_uv, queue_menu_background) */
    TextureSource texture;
    f32 x0, y0, x1, y1;
    u32 z, colour, blend;
    s8 clamp, sharp;
    s8 side;                    /* PictureSide */
    s8 alpha_test, depth_test;
    s32 depth_write;
} MenuPicture __attribute__((aligned(16)));

extern MapState gMapScreen;
extern u32 flSystemRenderOperation;
extern FilesBackground *gFilesBackground;
extern FileBgPart D_006FF7C0[];
extern FileBgSprite D_006FFB70[];       /* the virus: its square, its disc, a spark, its square again */
f32 screen_x(s32 x);                    /* sprites.c */
u32 red_and_blue_swapped(u32 colour);   /* letters.c */

static u64 texture_place(u32 u, u32 v) {
    return u | (u64)v << 16;
}

static void place(MenuPicture *p, s32 x, s32 y, s32 width, s32 height, u32 z, u32 colour) {
    p->x0 = screen_x(x);
    p->y0 = y;
    p->x1 = p->x0 + screen_x(width);
    p->y1 = y + height;
    p->z = z;
    p->colour = red_and_blue_swapped(colour);
}

/* The item page draws some of its boxes smaller (port/play/crowd_page_f1.c): the dot `from` of the page then lies at `to`, and the icons follow. */
static struct { s32 from_x, from_y, to_x, to_y, percent; } smaller = {0, 0, 0, 0, 100};
void icons_are_smaller(s32 from_x, s32 from_y, s32 to_x, s32 to_y, s32 percent) {
    smaller.from_x = from_x;
    smaller.from_y = from_y;
    smaller.to_x = to_x;
    smaller.to_y = to_y;
    smaller.percent = percent;
}

static void make_smaller(MenuPicture *p) {
    f32 part = smaller.percent / 100.0f, from = screen_x(smaller.from_x), to = screen_x(smaller.to_x);

    if (smaller.percent != 100) {
        p->x0 = to + (p->x0 - from) * part;
        p->x1 = to + (p->x1 - from) * part;
        p->y0 = smaller.to_y + (p->y0 - smaller.from_y) * part;
        p->y1 = smaller.to_y + (p->y1 - smaller.from_y) * part;
    }
}

static void set_drawing(MenuPicture *p, u32 blend, s32 clamp, s32 sharp) {
    p->blend = blend;
    p->clamp = clamp;
    p->side = IN_THE_MIDDLE;
    p->sharp = sharp;
    p->alpha_test = NOT_EQUAL;
    p->depth_test = DEPTH_ALWAYS;
    p->depth_write = 0;
}

/* `palette` is one of ours above. The menu changes the colours of some as it goes. */
static void set_texture(MenuPicture *p, s32 texture, s32 format, s32 width, s32 height, u32 dots, s32 palette, const u32 *colours) {
    static u32 sums[PALETTES];
    u32 sum = 1;
    s32 i;

    for (i = 0; i < (format == DOTS_8_BIT ? 256 : 16); i++) {
        sum = sum * 31 + colours[i];
    }
    if (sums[palette - BACKGROUND_PALETTE] != sum) {
        sums[palette - BACKGROUND_PALETTE] = sum;
        renderer_palette_sent(palette);
    }
    p->texture.handle = texture | palette << 16;
    p->texture.format = format;
    p->texture.width = width;
    p->texture.height = height;
    p->texture.dots = dots;
    p->texture.palette_format = COLOURS_32_BIT;
    p->texture.palette = (u32)colours;
}

static void set_whole_texture(MenuPicture *p) {
    p->texture_places[0] = texture_place(0, 0);
    p->texture_places[2] = texture_place(p->texture.width * 16 - 8, p->texture.height * 16 - 8);
}

/* The pictures were loaded anew. */
static void textures_sent(s32 first, s32 count) {
    while (count-- > 0) {
        renderer_texture_sent(first++);
    }
}

/* ---- What the menu adds to its lists. Each answers where the next one goes. ---- */

u32 *append_item_icon_clut_upload_reference(u8 *icons, u32 *end) {
    textures_sent(ICON_TEXTURE, ICON_ROWS);
    return end;
}

u32 *append_file_clut_upload_reference(u8 *files, u32 *end) {
    textures_sent(FILE_TEXTURE, FILE_PICTURES);
    return end;
}

u8 *append_map_psm4_texture_upload_reference(MapState *map, u8 *end) {
    textures_sent(MAP_TEXTURE, 1);
    return end;
}

u32 *append_item_icon_sprite(MapState *icons, u32 *end, u32 dots, s32 narrower) {
    MenuPicture *p = (MenuPicture *)end;
    s32 row = (dots - (u32)icons->pixels) / icons->stride;

    set_texture(p, ICON_TEXTURE + row, DOTS_8_BIT, icons->width, icons->width, dots, ICON_PALETTE + icons->palette,
                (u32 *)icons->clut + icons->palette * 256);
    set_whole_texture(p);
    place(p, icons->spriteX, icons->spriteY, icons->spriteW >> narrower, icons->spriteW, icons->spriteZ, icons->rgba);
    make_smaller(p);
    set_drawing(p, BLEND_NORMAL, 1, 0);
    return (u32 *)(p + 1);
}

u32 *build_file_icon_packet(MapState *files, u32 *end, u32 dots, s32 palette) {
    enum { SIZE = 128, LEFT = 256, TOP = 184 };
    MenuPicture *p = (MenuPicture *)end;
    s32 row = (dots - (u32)files->filePixels) / files->fileStride;

    set_texture(p, FILE_TEXTURE + row, DOTS_8_BIT, SIZE, SIZE, dots, FILE_PALETTE + palette, (u32 *)files->fileClut + palette * 256);
    set_whole_texture(p);
    place(p, LEFT, TOP, SIZE, SIZE, -16, 0x80404040);
    set_drawing(p, BLEND_NORMAL, 1, 0);
    return (u32 *)(p + 1);
}

/* A room of the map */
u8 *Map_AddRoomSprite(MapState *map, u8 *end) {
    MenuPicture *p = (MenuPicture *)end;

    set_texture(p, MAP_TEXTURE, DOTS_4_BIT, map->width, map->height, (u32)map->pixels, MAP_PALETTE + map->palette,
                (u32 *)map->clut + map->palette * 16);
    p->texture_places[0] = texture_place(map->u ? map->u * 16 : 8, map->v ? map->v * 16 : 8);
    p->texture_places[2] = texture_place((map->u + map->uw) * 16, (map->v + map->vh) * 16);
    place(p, map->spriteX, map->spriteY, map->spriteW, map->spriteH, map->spriteZ, map->rgba);
    set_drawing(p, BLEND_ADD, 1, 0);
    return (u8 *)(p + 1);
}

/* ---- The background ---- */

/* The PS2 draws three of the pieces only where the alpha that is there is below 0x80, which a graphics card cannot be told. Each comes
   out the same in another way:
   - The clouds lie between the lines of a grid, which have an alpha of 0x80. We give the lines 0, and the clouds are multiplied by it. The next
     piece sets it to 0x80 everywhere.
   - The bright dot runs along the heart's curve. Around the curve its picture has alpha 0, which is not drawn and leaves 0x80. We
     draw it, and the dot is multiplied by it. Outside the picture we cut the dot off.
   - The virus' sparks show inside a disc. We keep them there by depth: the square around it lies nearer than the sparks, the disc does not. */
enum { GRID_PALETTE = 6, DISC_PART = 2, SPARK_PART = 3, CURVE_PART = 5, DOT_PART = 6, DOT_PALETTE = 15, CURVE_LEFT = 116, CURVE_RIGHT = 116 + 408 };
#define NEARER_THAN_SPARKS 0xFFFFFFFF

u8 *append_palette_uploads(MapState *list, u8 *end) {
    if ((void *)list == gFilesBackground) {
        u32 *grid = (u32 *)list->clut + GRID_PALETTE * 16;
        s32 i;

        for (i = 1; i < 16; i++) {
            grid[i] &= 0xFFFFFF;
        }
        textures_sent(BACKGROUND_TEXTURE, BACKGROUND_PARTS);
    }
    return end;
}

static void keep_over_curve(MenuPicture *p, s32 width) {
    f32 left = screen_x(CURVE_LEFT), right = screen_x(CURVE_RIGHT);
    f32 dots_a_dot = width * 16 / (p->x1 - p->x0);
    s32 u0 = 8, u1 = width * 16 - 8;

    if (p->x0 < left) {
        u0 += (left - p->x0) * dots_a_dot;
        p->x0 = p->x1 < left ? p->x1 : left;
    }
    if (p->x1 > right) {
        u1 -= (p->x1 - right) * dots_a_dot;
        p->x1 = p->x0 > right ? p->x0 : right;
    }
    p->texture_places[0] = (p->texture_places[0] & ~0xFFFFULL) | u0;
    p->texture_places[2] = (p->texture_places[2] & ~0xFFFFULL) | u1;
}

static void stand_in_for_alpha_mask(MenuPicture *p, const FileBgSprite *piece) {
    if (piece->clut == GRID_PALETTE || piece->part == CURVE_PART) {
        p->alpha_test = ALWAYS;
    } else if (piece->part == DOT_PART && piece->clut == DOT_PALETTE) {
        keep_over_curve(p, piece->tw);
    } else if (piece == &D_006FFB70[0]) {
        p->depth_write = 1;
        p->z = NEARER_THAN_SPARKS;
    } else if (piece == &D_006FFB70[3] || (piece->part == DISC_PART && piece->x == D_006FFB70[1].x)) {
        p->depth_write = 1;
    } else if (piece->part == SPARK_PART) {
        p->depth_test = DEPTH_AT_LEAST;
    }
}

void append_background_sprite(FileBgSprite *piece) {
    static const u32 blends[] = {BLEND_KEEP, BLEND_ADD, BLEND_ADD_BY_ALPHA_THERE, BLEND_NORMAL, BLEND_MIX_BY_ALPHA_THERE,
                                 BLEND_MIX_BY_ALPHA_THERE};
    FilesBackground *all = gFilesBackground;
    FileBgPart *part = &D_006FF7C0[piece->part];
    MenuPicture *p = (MenuPicture *)all->cursor;
    s32 left = piece->u * 16 + 8, right = (piece->u + piece->tw - 1) * 16 + 8;

    set_texture(p, BACKGROUND_TEXTURE + piece->part, DOTS_4_BIT, part->w, part->h, (u32)all->src + part->ofs,
                BACKGROUND_PALETTE + piece->clut, all->clut + piece->clut * 16);
    p->texture_places[0] = texture_place(piece->flipU ? right : left, piece->v * 16 + 8);
    p->texture_places[2] = texture_place(piece->flipU ? left : right, (piece->v + piece->th) * 16 + 8);
    place(p, piece->x, piece->y, piece->w, piece->h, piece->depth, piece->color);
    set_drawing(p, blends[piece->blend], 0, all->spriteCount == 0);
    /* The backdrop's layers, and the band behind the heartbeat */
    if (piece->x <= 0 && piece->x + piece->w >= 640) {
        p->side = FROM_SIDE_TO_SIDE;
    }
    stand_in_for_alpha_mask(p, piece);
    if (piece->uvSlots != NULL) {
        piece->uvSlots[all->uvSlot] = p->texture_places;
    }
    all->cursor = (u8 *)(p + 1);
    all->spriteCount++;
}

/* ---- A finished list ---- */

static void draw(const MenuPicture *p) {
    ShapeCorner c[2];

    c[0].x = p->x0;
    c[0].y = p->y0;
    c[1].x = p->x1;
    c[1].y = p->y1;
    c[0].z = c[1].z = p->z;
    c[0].colour = c[1].colour = p->colour;
    c[0].s = (u32)(p->texture_places[0] & 0xFFFF) / 16.0f;
    c[0].t = (u32)(p->texture_places[0] >> 16 & 0xFFFF) / 16.0f;
    c[1].s = (u32)(p->texture_places[2] & 0xFFFF) / 16.0f;
    c[1].t = (u32)(p->texture_places[2] >> 16 & 0xFFFF) / 16.0f;
    renderer_alpha_test(p->alpha_test, 0);
    renderer_depth_test(p->depth_test);
    renderer_depth_write(p->depth_write);
    renderer_blend(p->blend);
    renderer_texture(&p->texture, p->clamp);
    renderer_texture_sharp(p->sharp);
    renderer_side(p->side);
    renderer_shape(SHAPE_BOX, c, 1);
}

/* An item's picture by itself, outside the inventory and its lists: `row` and `palette` are the item's own (ItemPictureRef). */
void draw_item_picture(s32 row, s32 palette, s32 x, s32 y, s32 size, s32 side) {
    MapState *icons = &gMapScreen;
    MenuPicture p;

    set_texture(&p, ICON_TEXTURE + row, DOTS_8_BIT, icons->width, icons->width, (u32)icons->pixels + icons->stride * row, ICON_PALETTE + palette,
                (u32 *)icons->clut + palette * 256);
    set_whole_texture(&p);
    place(&p, x, y, size, size, -2, 0x80808080);
    set_drawing(&p, BLEND_NORMAL, 1, 0);
    p.side = side;
    draw(&p);
    renderer_depth_write((flSystemRenderOperation & RF_ZWRITE) != 0);
}

/* As on the PS2, the settings of the last picture stay, though the engine does not know of them. */
static void draw_list(const u8 *first, const u8 *end) {
    const MenuPicture *p;

    for (p = (const MenuPicture *)first; p < (const MenuPicture *)end; p++) {
        draw(p);
    }
    renderer_side(IN_THE_MIDDLE);
    renderer_depth_write((flSystemRenderOperation & RF_ZWRITE) != 0);
}

/* ---- The black frame round every page. In a wider picture it goes round that. ---- */

/* The black frame round the inventory, the files and the map hides what a TV cuts off. A wide picture is for a screen that shows everything, so it has none. */
static void draw_bar(s32 x0, s32 y0, s32 x1, s32 y1) {
    Rect2D bar;

    bar.x0 = x0;
    bar.y0 = y0;
    bar.x1 = x1;
    bar.y1 = y1;
    bar.color = 0xFF000000;
    Sprite2D_DrawRectScreen(&bar);
}

void draw_menu_border(void) {
    enum { THICK = 16, WIDTH = 640, HEIGHT = 448 };

    if (renderer_has_sides()) {
        return;
    }
    flSetRenderState(RS_ZWRITE, 0);
    set_blend_mode(4, 5);
    draw_bar(0, 0, WIDTH, THICK);
    draw_bar(0, HEIGHT - THICK, WIDTH, HEIGHT);
    draw_bar(0, 0, THICK, HEIGHT);
    draw_bar(WIDTH - THICK, 0, WIDTH, HEIGHT);
    flSetRenderState(RS_ZWRITE, 1);
}

s32 flPS2DmaAddQueue(u32 list, DmaQueue *queue) {
    MapState *menu = &gMapScreen;
    FilesBackground *all = gFilesBackground;

    if (list == (u32)menu->pkt[menu->side]) {
        draw_list(menu->pktEnd[menu->side], menu->cursor);
    } else if (list == (u32)menu->filePkt[menu->fileSide]) {
        draw_list(menu->filePktEnd[menu->fileSide], (u8 *)menu->fileCursor);
    } else if (all != NULL && list == (u32)all->pkt[all->uvSlot]) {
        draw_list(all->pktEnd[all->uvSlot], all->cursor);
    } else {
        renderer_missing("something drawn with a list of the PS2's own commands");
    }
    return 0;
}
