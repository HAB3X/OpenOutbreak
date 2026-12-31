/* What the two sides of the mesh tests share: draw_mesh.c is compiled as the game's C, meshes_test.c for the PC. */
#ifndef DRAW_MESH_H
#define DRAW_MESH_H

typedef struct TestScene {
    unsigned int work_memory;       /* where the game's loader may work; a game address */
    unsigned int settings;          /* the settings that a mesh without its own is loaded under; each mesh leaves its own behind */
    unsigned int chance;            /* the camera, lights and bones come from this number */
    int inside;                     /* 1: the camera is inside the mesh */
    int program;                    /* answered: the graphics program, or -1 for none */
} TestScene;

#endif
