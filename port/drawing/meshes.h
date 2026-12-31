/* What the game's side tells the renderer about meshes, beside renderer.h. A mesh is one drawable piece of a model. Shared by both sides:
   only numbers and addresses. */
#ifndef MESHES_H
#define MESHES_H

/* A mesh as the loader hands it over. The engine clears its own copy afterwards, so all of it is read at once. */
typedef struct MeshSource {
    unsigned int mesh;              /* the engine's number for it, from 1 */
    unsigned int program;           /* the graphics program: port/graphics_programs.tsv */
    unsigned int flags, form;       /* MESH_ bits: what comes with each strip, and what each corner has */
    unsigned int strips;            /* address: for each its length, material, kind of bones, then its corners' numbers, 2 bytes each */
    int strip_count;
    unsigned int corners;           /* address */
    int corner_count;
    int light_on_colours;           /* a light multiplies the corners' colours, so they count from 0 to 1, not to 128 */
} MeshSource;

typedef struct MaterialColours {
    float colour[4], ambient[4];    /* colour's alpha is 0 to 128; the rest count from 0 to 1 */
} MaterialColours;

/* Where a mesh, the camera and the lights are in the room. `constants` below has the same, but multiplied together: from that nobody could tell
   what moved since the step before. Matrices are game addresses. */
typedef struct MeshPlace {
    unsigned int slots;             /* 32 matrices: the mesh's own is the first; with bones there is one for each */
    unsigned int view;              /* from the room to the camera */
    unsigned int to_screen, to_clip;    /* from the camera to MeshConstants' two */
    float way[3][3], place[3][3];   /* of each light: the way to it, and where it is */
} MeshPlace;

/* One material of a mesh, to be drawn now. */
typedef struct MeshPart {
    unsigned int mesh;
    unsigned int material;          /* the strips' number for it */
    int textured;                   /* with the texture last chosen (renderer_texture) */
    MaterialColours colours;
    unsigned int constants;         /* address of the block that the engine fills for the mesh's program */
    unsigned int fog_colour;        /* 0xAARRGGBB */
    MeshPlace place;
} MeshPart;

#ifdef GAME_SIDE        /* the game's side; drawing/meshes.c has the other */
u32 renderer_mesh_made(const MeshSource *source);           /* answers which bones it uses, a bit for each */
void renderer_mesh_part(const MeshPart *part);
void renderer_mesh_freed(u32 mesh);
#endif

#endif
