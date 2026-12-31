// What a step draws of the game's meshes. docs/ROOMS.md describes it for the renderer.
#pragma once

#include "meshes.h"
#include "things.h"

// One draw: these triangles with these constants. How they look (texture, blend, depth) is the renderer's: it has a Draw for each.
typedef struct MeshDraw {
    const Mesh *mesh;                     // null for corners that are ready
    uint32_t first, count;                // in Mesh.triangles, or in MeshList.ready
    uint32_t block;                       // in MeshList.blocks; the material's colours are in there too
    uint32_t bones;                       // in MeshList.bones: the first of 32. Only for a program with bones
    uint32_t lamps;                       // in MeshList.lamps, from 1; 0 when its light is worked out at the corners
} MeshDraw;

// Where a draw's mesh is in the room, before the camera and everything else is multiplied in: what smooth movement needs (between.h).
typedef struct MeshMoves {
    Thing thing;                          // whose it is
    uint32_t mesh;                        // Mesh.made
    uint32_t material, camera;            // camera: in MeshList.cameras
    uint32_t slots;                       // a bit for each matrix the mesh uses; bit 0 alone without bones
    uint32_t places;                      // in MeshList.places: the first of them, without gaps
    float way[3][3], place[3][3];         // of the lights, as in MeshPlace
    uint32_t lamps, lamp_count;           // in MeshList.room_lamps
} MeshMoves;

typedef struct StepCamera {
    float view[4][4], to_screen[4][4], to_clip[4][4];
} StepCamera;

typedef struct MeshList {
    MeshDraw *draws;
    MeshMoves *moves;                     // one for each draw; for corners that are ready it says nothing
    float (*places)[4][4];
    StepCamera *cameras;                  // of this step, in the order of their use
    int32_t players_camera;               // a number while the player turns the camera, the same until it breaks off; 0: the game's own
    int32_t widest;                       // how wide the room's camera may show it (renderer_room); 0 without a room
    MeshBlock *blocks;
    Bone *bones;
    MeshLamps *lamps;
    Lamp *room_lamps;
    MeshVertex *ready;                    // what is left of triangles that were cut, three corners each
    uint32_t draw_count, block_count, bone_count, ready_count, place_count, camera_count, lamps_count, room_lamp_count;
    uint32_t draw_room, move_room, block_room, bone_room, ready_room, place_room, camera_room, lamps_room, room_lamp_room;
} MeshList;

// The parts of a list that the graphics card is given.
Meshes mesh_list_for_card(const MeshList *list);
// What the present step draws of meshes, in order. A mesh in it stays until meshes_picture_drawn, even when the game frees it.
MeshList *mesh_list(void);
// The step before. Its meshes may be gone: only the numbers count.
const MeshList *mesh_list_before(void);
struct View;
// Tells the shaders where the game's picture goes (shapes.h). It can be done again for another target.
void mesh_list_place(MeshList *list, const struct View *view);
// The step is over: its list becomes the one before.
void mesh_list_next(void);
// Empties a list, but keeps its memory.
void mesh_list_empty(MeshList *list);
// The camera with these matrices of the game, addresses, in the present step's list.
uint32_t mesh_list_camera(uint32_t view, uint32_t to_screen, uint32_t to_clip);
// These make room for one more, or for a mesh's 32 bones, and answer where it is. An earlier answer may have moved.
MeshDraw *mesh_list_add_draw(MeshList *list, MeshDraw draw);
MeshBlock *mesh_list_add_block(MeshList *list);
Bone *mesh_list_add_bones(MeshList *list);
MeshLamps *mesh_list_add_lamps(MeshList *list);
// Notes the lamps in the room of the mesh whose moves were noted last.
void mesh_list_note_lamps(MeshList *list, const Lamp *lamps, uint32_t count);
// Notes where the mesh drawn last is.
void mesh_list_note_moves(MeshList *list, const MeshPart *part, const Mesh *mesh);
// The parts inside the drawing box of the triangles that cross its edge; the shader leaves those triangles out. Answers how many corners.
// `lit_later`: they stay as the mesh has its corners, without bones, for a shader that lights each dot.
uint32_t mesh_list_add_cut(MeshList *list, const Mesh *mesh, uint32_t first, uint32_t count, const MeshConstants *constants, const Bone *bones, bool lit_later);
