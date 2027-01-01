// The thin layer over the graphics card's own system: Metal or Vulkan now, DirectX and OpenGL later. It has only the calls our
// renderer uses, and each system answers all of them. Nothing here knows of the game.
//
// Everything is drawn as triangles into a texture or the window: flat shapes with one shader pair (shaders/shape.vert, shape.frag), meshes
// with another (mesh.vert, mesh.frag).
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "picture_settings.h"

typedef struct GraphicsTexture GraphicsTexture;     // each system has its own record
struct MeshVertex;

typedef enum { FACTOR_ZERO, FACTOR_ONE, FACTOR_SOURCE_ALPHA, FACTOR_REST_OF_SOURCE_ALPHA, FACTOR_TARGET_ALPHA,
               FACTOR_REST_OF_TARGET_ALPHA } Factor;                       // "rest of": 1 less that alpha
typedef enum { BLEND_ADD, BLEND_SOURCE_LESS_TARGET, BLEND_TARGET_LESS_SOURCE } BlendWay;
typedef enum { DEPTH_NEVER, DEPTH_ALWAYS, DEPTH_AT_LEAST, DEPTH_ABOVE } DepthTest;     // new against what is there; larger is nearer

// The colour drawn = new colour * source factor, joined with the target's colour * target factor. The new alpha replaces the old.
typedef struct Blend {
    uint8_t way, source, target;
} Blend;

typedef struct DrawSettings {
    Blend blend;
    uint8_t depth_test;
    bool depth_write, colour_write;
} DrawSettings;

typedef struct Rectangle {
    int32_t x, y, width, height;
} Rectangle;

// What the shader reads for each corner. Places are -1 to 1 across and up, depth is 0 to 1.
typedef struct Vertex {
    float x, y, depth;
    float s, t;                // place in the texture, in its dots
    uint8_t colour[4];         // red, green, blue, alpha, 0x80 is full for a texture's colour and for alpha
    uint32_t effects;          // EFFECT_ numbers: the same in shaders/shape.frag
} Vertex;

enum {
    EFFECT_TEXTURE = 1 << 0,        // the colour is multiplied by the texture's
    EFFECT_SHARP = 1 << 1,          // the nearest dot, not a mix of four
    EFFECT_CLAMP = 1 << 2,          // past its edge a texture repeats its last dot, not itself
    EFFECT_EVEN_RED = 1 << 3,       // drops red's lowest bit
    EFFECT_ALPHA_TEST_SHIFT = 4,    // 3 bits, AlphaTest
    EFFECT_ALPHA_LEVEL_SHIFT = 8,   // 8 bits: what the alpha is compared with
    EFFECT_BLEND_SUM_SHIFT = 16,    // 2 bits, BlendSum
    EFFECT_SMOOTH = 1 << 18,        // the card's own smoothing (Draw.sampling), not the PS2's
    EFFECT_SOFT = 1 << 19,          // a mix of the dots around, for the edges of shadows
    EFFECT_MOD = 1 << 20,           // a picture of a mod: its makers count every alpha from 128 up as solid
};
// The PS2 drops what is left over of a blend, a graphics card rounds to the nearest colour. The shader makes the new colour as much
// smaller as turns the one into the other. It has to know what the blend multiplies that colour by.
typedef enum { SUM_WHOLE, SUM_TIMES_ALPHA, SUM_TIMES_ONE, SUM_TAKEN_AWAY } BlendSum;
typedef enum { ALPHA_NEVER, ALPHA_LESS, ALPHA_EQUAL, ALPHA_AT_MOST, ALPHA_ABOVE, ALPHA_NOT_EQUAL, ALPHA_AT_LEAST, ALPHA_ALWAYS } AlphaTest;

// How EFFECT_SMOOTH reads past a texture's edge: the texture again, or its last dot.
typedef enum { SAMPLING_REPEATS, SAMPLING_CLAMPS } Sampling;

// The corners of one mesh in the card's memory: MeshVertex of mesh_programs.h.
typedef struct GraphicsMesh GraphicsMesh;

// Shadows in the light of a flash are drawn in three goes (flash_shadows.h), all with the lamps' data: the distances that the flash sees, then for the camera the
// depth of what is solid, then how much of the flash reaches it.
typedef enum { NO_PART_OF_SHADOWS, SEEN_BY_FLASH, SOLID, SHADOWS_OF_FLASH } PartOfShadows;

typedef struct Draw {
    DrawSettings settings;
    GraphicsTexture *texture;       // null for none
    Rectangle scissor;              // in the target's dots, inside it; an empty one lets nothing through
    uint32_t first, count;          // vertices, three for each triangle; of `mesh` when there is one
    GraphicsMesh *mesh;             // drawn with the mesh shaders
    bool ready;                     // so are these, but the vertices are Meshes.ready
    bool into_second;               // into the second picture, with the first one's depth
    uint8_t side;                   // PictureSide of port/drawing/renderer.h, for shapes_place only
    uint8_t sampling;               // Sampling
    bool each_sample;               // of a target with samples: the texture's holes are smoothed too, not only the triangle's edges
    uint32_t block, bones;          // for both: which of Meshes.blocks, and which 32 of Meshes.bones
    uint32_t lamps;                 // which of Meshes.lamps, from 1: drawn with the shaders that light each dot (mesh_lamps.*). 0: the plain ones
    bool stops_light;               // something solid: no effect, no glass, no glow
    uint8_t part_of_shadows;        // PartOfShadows, for a draw with lamps
} Draw;

// What the draws with a mesh use.
struct MeshBlock;
struct MeshLamps;
struct Bone;
typedef struct Meshes {
    const struct MeshBlock *blocks;
    const struct Bone *bones;
    const struct MeshLamps *lamps;
    const struct MeshVertex *ready;     // corners that are worked out already: ready_corner of mesh_block.h
    uint32_t block_count, bone_count, ready_count, lamps_count;
} Meshes;

// Draws made together. `target` starts with depth 0. `meshes` may be null when no draw has one. `second` is a target like the first that some
// draws go into and later ones may use as their texture; null when none does. It starts with what it had.
typedef struct DrawList {
    GraphicsTexture *target, *second;
    GraphicsTexture *shadows;           // what the shaders with lamps look shadows up in (flash_shadows.h); null for none
    bool goes_on;                       // over what the target has; else it starts from black
    const Vertex *vertices;
    uint32_t vertex_count;
    const Meshes *meshes;
    const Draw *draws;
    uint32_t draw_count;
} DrawList;

// Work on a whole picture (shaders/filter_*.frag). SCALE: to another size. The other three are SMAA's, in turn: from the picture to where its
// edges are, from there to how much of its neighbours each dot takes, and the mix of the picture with that. LIGHT, ALLOWED and
// CALM: calm.c. FINISH: finish.c.
typedef enum { FILTER_SCALE, FILTER_EDGES, FILTER_WEIGHTS, FILTER_MIX, FILTER_LIGHT, FILTER_ALLOWED, FILTER_CALM, FILTER_FINISH, FILTERS } Filter;
enum { FILTER_SOURCES = 3, FILTER_NUMBERS = 16 };

// Forms in which a card keeps a texture: plain, or blocks of 4 by 4 dots in 8 bytes (BC1, DXT1) or 16 (BC3, DXT5).
typedef enum { PACKED_NOT, PACKED_BC1, PACKED_BC3 } PackedForm;

typedef struct Graphics {
    const char *name;
    // With a window (platform/window.h) or without one. False, with the reason in the log, when this system cannot be used.
    bool (*start)(bool with_window);
    // Four bytes a dot: red, green, blue, alpha.
    // `levels` above 1: smaller copies follow, each half as wide and high, at least 1.
    GraphicsTexture *(*make_texture)(int32_t width, int32_t height, int32_t levels, const void *dots);
    // The same from packed data, where the card reads it; both null in a system that has not got them.
    bool (*reads_packed)(void);
    GraphicsTexture *(*make_packed_texture)(PackedForm form, int32_t width, int32_t height, int32_t levels, const void *data);
    // A texture that can be drawn into and read back. `samples` for each dot: 1, or 2, 4 or 8 that are mixed when it is used. 0: for filters only,
    // without a depth.
    GraphicsTexture *(*make_target)(int32_t width, int32_t height, int32_t samples);
    // The most samples the card has, at most this many.
    int32_t (*samples)(int32_t wanted);
    // The window's next picture, and its size; null when the window cannot be drawn into now.
    GraphicsTexture *(*window_target)(int32_t *width, int32_t *height);
    // Waits for the card where it must, so any texture may be freed at any time.
    void (*free_texture)(GraphicsTexture *texture);
    // `corners` are numbers of vertices, three for each triangle. A triangle's front is where they go round against the clock.
    GraphicsMesh *(*make_mesh)(const struct MeshVertex *vertices, uint32_t vertex_count, const uint32_t *corners, uint32_t corner_count);
    void (*free_mesh)(GraphicsMesh *mesh);
    void (*draw)(const DrawList *list);
    // Fills the target. Sources that a filter has no use for are null.
    void (*filter)(Filter filter, GraphicsTexture *target, GraphicsTexture *const sources[FILTER_SOURCES], const float constants[FILTER_NUMBERS]);
    // How the window's next pictures are shown, asked before window_target. `late`: this one missed its refresh; with VSYNC_ADAPTIVE it is shown at once.
    void (*set_vsync)(VSync way, bool late);
    // Shows what was drawn into window_target. Waits while the screen has enough pictures queued.
    void (*show)(void);
    // After everything of one picture. And whether the card has not yet finished the two before: another one would have to wait for it.
    void (*end_picture)(void);
    bool (*is_busy)(void);
    bool busy_while_it_waits;   // is_busy also when the card only waits for the screen to take a picture: that alone does not make it slow
    // Waits for the card to finish, then gives the target's dots, four bytes each.
    void (*read)(GraphicsTexture *target, void *dots);
    // Waits for the card to finish, then answers how long it has worked in this run. Null where that is not measured.
    double (*card_seconds)(void);
} Graphics;

#ifdef __APPLE__
extern const Graphics metal_graphics;
#else
extern const Graphics vulkan_graphics;
#endif
// By name, or this system's first choice for null. Null when there is none of that name here.
const Graphics *graphics_named(const char *name);
