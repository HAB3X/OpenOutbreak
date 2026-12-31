/* What the game's side tells the renderer about the shadows characters throw, beside renderer.h. Shared by both sides. */
#ifndef SHADOWS_H
#define SHADOWS_H

/* x and y are in 1/16 dots of the PS2's drawing area, whose middle (2048 dots) is the picture's. */
typedef struct ShadowCorner {
    int x, y;
    unsigned int z;
    float exact_x, exact_y;     /* the same before it is cut off to 1/16 dots, still in 1/16 dots */
    int point;                  /* which of the solid's points it is; the same dropped onto the floor is SHADOW_DROPPED more */
} ShadowCorner;

enum { SHADOW_POINTS = 8, SHADOW_DROPPED = SHADOW_POINTS };

/* What the faces that follow are made from: a box of eight points on a bone, and the same box dropped onto the floor. Matrices are game addresses. */
typedef struct ShadowSolid {
    unsigned int body;          /* the record of whoever throws it */
    int number;                 /* of this body's solids */
    float points[SHADOW_POINTS][3];
    float bone[4][4], onto_floor[4][4];
    unsigned int view, to_screen, to_clip;
} ShadowSolid;

#ifdef GAME_SIDE        /* the game's side; drawing/shadows.c has the other */
void renderer_shadows_begin(void);
void renderer_shadow_solid(const ShadowSolid *solid);
void renderer_shadow_face(const ShadowCorner *corners, s32 count, s32 front);    /* 3 corners, or 4 as a strip */
void renderer_shadows_end(u32 darkness);                                         /* 0x80: a shadow takes away all it can */
#endif

#endif
