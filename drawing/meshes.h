// The game's meshes on the PC's side. What a step draws of them is in mesh_list.h.
#pragma once

#include "../port/drawing/meshes.h"
#include "graphics.h"
#include "mesh_block.h"

typedef struct MeshRange {
    uint32_t material;                    // the game's number for it
    uint32_t first, count;                // in Mesh.triangles
} MeshRange;

typedef struct Mesh {
    const GraphicsProgram *program;
    MeshVertex *vertices;
    // Three numbers of vertices for each triangle, in the order that the program judges them. The third corner's `turn` counts.
    uint32_t *triangles;
    MeshRange *ranges;                    // one for each material
    uint32_t vertex_count, triangle_numbers, range_count;
    GraphicsMesh *on_card;                // null until it is first drawn
    uint32_t made;                        // which one it is of all that were ever made: the game uses its own numbers again
    uint32_t bones;                       // a bit for each that it uses
    float middle[3];                      // of its corners
    float across[3];                      // all of it lies in one plane, which faces this way; 0, 0, 0: it does not
} Mesh;

// Frees what the game let go of while a picture could still show it. `graphics` may be null when nothing was drawn.
void meshes_picture_drawn(const Graphics *graphics);
// The mesh in the card's memory, put there when it is first asked for.
GraphicsMesh *mesh_on_card(const Graphics *graphics, Mesh *mesh);
