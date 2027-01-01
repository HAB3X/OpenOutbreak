/* What the game's side tells the renderer (drawing/, compiled for the PC). Shared by both: only numbers and addresses. */
#ifndef RENDERER_H
#define RENDERER_H

/* A corner of a shape. x and y are dots of the game's picture (512 by 448), from its top left corner. */
typedef struct ShapeCorner {
    float x, y;
    unsigned int z;         /* the PS2's depth: larger is nearer */
    float s, t;             /* the place in the texture, in its dots */
    unsigned int colour;    /* 0xAARRGGBB; for alpha, and for colours that a texture is multiplied by, 0x80 is full */
} ShapeCorner;

enum ShapeKind {
    SHAPE_LINE,             /* 2 corners, one dot thick */
    SHAPE_BOX,              /* 2 corners opposite each other; the second gives the colour and the depth */
    SHAPE_TRIANGLE,         /* 3 corners */
    SHAPE_STRIP             /* 4 corners: upper left, upper right, lower left, lower right */
};

/* Where a shape lies in a picture that is wider than the game's own. */
enum PictureSide {
    IN_THE_MIDDLE,
    FROM_SIDE_TO_SIDE,      /* a box with a texture whose pattern goes on, at the same size. One without a texture does so by itself */
    AT_THE_LEFT, AT_THE_RIGHT,
    UP_TO_THE_SIDE          /* a line that ends at a side of the game's picture: it is drawn out to the same side of the wider one */
};

/* The engine numbers its textures, and its palettes, from 1; the in-game menu's own come after them (menu_pictures.c). */
enum { ENGINE_TEXTURES = 256, MENU_TEXTURES = 160 };

/* A texture as the engine keeps it in the game's memory. `dots` and `palette` are game addresses. */
typedef struct TextureSource {
    unsigned int handle;    /* the engine's number: the texture's in the lower half, the palette's in the upper */
    int format, width, height;
    unsigned int dots;
    int palette_format;
    unsigned int palette;
} TextureSource;

/* A font: `count` letters of `size` by `size` dots with 4 bits each, or 2 when it is `packed`. */
typedef struct LetterSheet {
    int number, palette_number;     /* tell the sheets apart */
    int size, count, bytes_a_letter, packed;
    int turned;                     /* a quarter to the right, for lines written down the screen */
    unsigned int letters, palette;  /* game addresses; 16 colours */
} LetterSheet;

#ifdef GAME_SIDE        /* the game's side; drawing/renderer.c and textures.c have the other */
void renderer_blend(u32 number);                            /* the engine's own number for it: flSystemRenderOperation */
void renderer_alpha_test(s32 test, s32 level);              /* RS_CMP_ numbers; the level in the PS2's scale, 0x80 full */
void renderer_depth_test(s32 test);                         /* DEPTH_ numbers of drawing/graphics.h */
void renderer_depth_write(s32 on);
void renderer_scissor(s32 x, s32 y, s32 width, s32 height);
void renderer_texture(const TextureSource *source, s32 clamp);
void renderer_texture_sharp(s32 on);
void renderer_texture_sent(u32 texture);                    /* its dots are new; the engine's number, from 1 */
void renderer_palette_sent(u32 palette);
s32 renderer_dot_is_solid(u32 texture, s32 x, s32 y);       /* half solid or more; a texture that was drawn */
s32 renderer_has_sides(void);                               /* the picture is wider than the TV's: never in original mode */
s32 renderer_is_wide(void);                                 /* the same, but not for the tools that show every side: wide_cameras.h counts */
s32 renderer_every_part(void);                              /* for tests: whatever a camera's list says */
void renderer_room(s32 widest);                             /* a room is drawn, in this picture, and shown as wide as this: thousandths of the height */
f32 renderer_mesh_in_picture(u32 mesh, const Mat44 *at, const f32 *camera, f32 across, f32 down, const f32 *who, f32 near);  /* drawing/meshes.c */
s32 renderer_mesh_is_mist(u32 mesh);                        /* large, flat, upright and see-through all over */
void renderer_camera_goes_on(s32 number);                   /* the player turns the camera: no way between two steps with the same number is a cut; 0: the game's own */
void renderer_side(s32 side);                               /* PictureSide, for the shapes from here on */
void renderer_shape(s32 kind, const ShapeCorner *corners, s32 textured);
void renderer_clear(s32 colours, u32 colour);
/* A letter that waits, with its place in it from its own upper left corner, and the drawing of all that wait. */
void renderer_letter(const LetterSheet *sheet, s32 letter, const ShapeCorner *corners);
void renderer_letters_drawn(void);
void renderer_undecided_scene(s32 scenario, s32 scene, s32 part);
void renderer_undecided_view(s32 view);                    /* says once in a row that nobody has decided how wide this may be */
void renderer_missing(const char *what);                    /* says once that this has no version for the PC yet */
void renderer_movie(s32 x, s32 y, s32 width, s32 height, u32 z);
/* SCREEN ADJUST: how far the TV shows the picture to the right and down, in 640ths and 448ths of it. */
void renderer_screen_place(s32 right, s32 down);
void renderer_next_picture(s32 width, s32 height, u32 colour);
#endif

#endif
