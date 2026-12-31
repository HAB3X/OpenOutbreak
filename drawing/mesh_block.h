// What the mesh shaders are given for one draw: the block Constants of shaders/mesh_constants.glsl, number for number. The renderer fills
// it; the graphics systems only pass it on.
#pragma once

#include "lamps.h"
#include "mesh_programs.h"

enum { MESH_WITH_BONES = 1, MESH_READY = 2, MESH_BACK_HIDDEN = 4, MESH_WITH_FOG = 8,
       MESH_CUT_BY_DOT = 32,     // no ready corners: the shader for each dot leaves out what is outside
       MESH_IN_STEPS = 16 };     // corners go in the PS2's steps of 1/16 dot; only when a dot of the target is a dot of the game's

static inline uint32_t mesh_rules(const GraphicsProgram *program) {
    return (program->bones ? MESH_WITH_BONES : 0u) | (program->back_hidden ? MESH_BACK_HIDDEN : 0u) | (program->fog ? MESH_WITH_FOG : 0u);
}

// A corner that needs no program any more (MESH_READY), in the form of the others.
static inline MeshVertex ready_corner(const ShadedCorner *c, uint32_t part) {
    return (MeshVertex){.place = {c->screen[0], c->screen[1], c->screen[2]}, .turn = c->turn, .facing = {c->screen[3], c->fog},
                        .colour = {(float)c->colour[0], (float)c->colour[1], (float)c->colour[2], (float)c->colour[3]},
                        .texture = {c->texture[0], c->texture[1]}, .part = part};
}

// How the corners are drawn that a cut has made: they are ready, or each dot of them is still to be lit.
static inline uint32_t mesh_rules_of_cut(uint32_t rules, bool lit_later) {
    return lit_later ? rules | MESH_CUT_BY_DOT : (rules & MESH_WITH_FOG) | MESH_READY;
}

typedef struct MeshBlock {
    MeshConstants constants;
    float target[4];            // from the PS2's drawing area to the target: scale across and down, then what is added
    float fog_colour[4];        // red, green and blue, 0 to 255
    uint32_t lights, rules, effects, unused;
} MeshBlock;

// The block Lamps of shaders/lamps_block.glsl, for a mesh whose light is worked out for each dot. Places as the mesh sees them.
typedef struct MeshLamps {
    uint32_t count, face;
    int32_t throws_shadows;
    float back_from_w, lens[4], flash[4];
    struct {
        float place[3], reach, colour[3], range, ambient[3], number;
    } lamps[LAMPS];
} MeshLamps;
