// What the game's graphics programs do to a mesh, in plain C: place, light, colour and fog its corners, then keep, drop or cut each
// triangle. The shaders (shaders/mesh.*) do the same on the graphics card, and are tested against this. docs/ROOMS.md has the rules.
#pragma once

#include <stdbool.h>
#include <stdint.h>

enum { BONES = 32, MOST_CORNERS = 9 };          // a triangle cut by six edges has nine corners at most

typedef enum {
    LIGHTS_NONE,            // the corner's own colour
    LIGHTS_ONE_COLOUR,      // the material's colour everywhere
    LIGHTS_THREE_FAR,       // three lights that only have a direction
    LIGHTS_ONE_NEAR,        // one light with a place, on top of the corner's own colour
    LIGHTS_FAR_AND_NEAR     // one with a direction, two with a place
} Lights;

typedef struct GraphicsProgram {
    uint8_t number;         // the game's own: port/graphics_programs.tsv
    Lights lights;
    bool bones;
    bool cuts;              // cuts triangles at the edge of the view; the others leave out any that reach past it
    bool back_hidden;       // leaves out triangles that face away
    // Where the game's block of constants has each part, in rows of four numbers; 0 for a part this program does not have.
    uint8_t fade, fog, to_screen, to_clip, viewport, scroll, light;
} GraphicsProgram;

// The constants of one mesh. A matrix is kept as the game has it: place * matrix, so its rows are where x, y, z and 1 go.
typedef struct MeshConstants {
    float to_screen[4][4];          // from the mesh (or, with bones, the camera) to the PS2's picture, before the division by w
    float to_clip[4][4];            // to where the view is -w to w each way
    float viewport[4][4];           // from there to the picture
    float scroll[3][4];             // moves the texture
    float fade[4], ambient[4];
    float fog[4];                   // x: the distance of full fog. y: 1 / the distance over which it thickens
    float light[3][4];              // the x, y and z of all three lights: column n is light n's direction or place
    float reach[4];                 // a near light's strength is this / its distance, at most 1
    float light_colour[3][4];
    float light_ambient[3][4];
    float material[4], material_ambient[4];
} MeshConstants;

typedef struct Bone {
    float place[4][4], facing[3][4];
} Bone;

typedef struct MeshVertex {
    float place[3];
    float turn;                     // 1 or -1: which way round this corner's triangle goes; it changes along a strip
    float facing[3];
    uint8_t bones[4];
    float colour[4];                // 0 to 128, or 0 to 1 where a light is added; alpha is always 0 to 128
    float texture[2];               // 1 is the texture's whole width or height
    uint32_t blended;               // 0: only the first bone counts. 1: all four, by their weights
    uint32_t part;                  // of the texture: texture_parts.h
    float weights[4];               // they add up to 1
} MeshVertex;

// A corner as the program leaves it.
typedef struct ShadedCorner {
    float screen[4];                // in dots of the PS2's drawing area; not yet divided by w
    float clip[4];
    float texture[2];
    int32_t colour[4];              // 0 to 128
    float fog;                      // 255: none. 0: full
    float turn;
    float shares[3];                // of the triangle's three corners in this one; only after a cut
} ShadedCorner;

typedef enum { TRIANGLE_KEPT, TRIANGLE_DROPPED, TRIANGLE_CUT } TriangleFate;

// Null for a number that no mesh of File 1 asks for.
const GraphicsProgram *graphics_program(uint32_t number);
// From the block the game's own C fills (Vu1Pkt_...), starting at its ambient light. `bones` may be null for a program without.
void read_constants(const GraphicsProgram *program, const float block[][4], MeshConstants *constants, Bone bones[BONES]);
void shade_corner(const GraphicsProgram *program, const MeshConstants *constants, const Bone *bones, const MeshVertex *vertex,
                  ShadedCorner *corner);
// 255 where there is none, 0 where it is full; w is the distance from the camera.
float corner_fog(const MeshConstants *constants, float w);
TriangleFate judge_triangle(const GraphicsProgram *program, const ShadedCorner corners[3]);
// The part of a triangle inside the view, as a fan. Answers how many corners it has; 0 when nothing is left.
int32_t cut_triangle(const GraphicsProgram *program, const MeshConstants *constants, const ShadedCorner corners[3],
                     ShadedCorner cut[MOST_CORNERS]);

// The PS2 has no infinity: 1 / 0 gives its largest number.
float one_over(float value);
