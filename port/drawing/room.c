/* The drawing of a room (draw_room_parts of ingame.c). As in the original, but in a wide picture a camera may show parts that its list leaves out
   (wide_cameras.h). Only the drawing knows of that: the game's own list, which its scripts change and read, stays as it is. */
#include "common.h"
#include "capcom/render_state.h"
#include "ps2mem.h"
#include "room.h"
#include "options.h"
#include "game.h"
#include "message.h"
#include "room_cameras_externs.h"
#include "engine_drawing_decls.h"
#include "gfxstate_decls.h"
#include "port/drawing/renderer.h"
#include "port/drawing/wide_cameras.h"
#include "port/drawing/wide_scenes.h"
#include "port/play/view.h"

void draw_mesh_unknown_to_game(u32 number);     /* meshes.c */

extern u32 flSystemRenderOperation;
s32 flPS2SendRenderState_ALPHA(u32 state, u32 set);
s32 flPS2SendRenderState_TEST(u32 state, u32 set);
s32 flPS2SendRenderState_ZBUF(u32 state, u32 set);
s32 Gs_QueueTexFilter(s32 flags, s32 set);
extern u8 gMaterials[][0x4C];
extern u8 *gPacketCur;                  /* the next free place in the memory for this picture */

enum { SHOWN = 1, HIDDEN = 0x80, NO_MODEL = -1, FIRST_TEXTURE_STAGE = 0x3A, CAMERA_NONE = 0xFF, IN_PLAY = 2, CHANGES_ROOM = 3, PLAYS_A_SCENE = 4, SCENE_IS_THERE = 2, SHOWS_A_FILM = 1, NO_ROOM_YET = 0 };

/* While somebody goes through a door the game looks at them from close by, with none of the room's cameras. Nearly all such views
   of the scenarios played so far fill 21:9 with walls and the door itself, so the picture keeps its width through a door. The others have a row. */
static const WideCamera at_a_door = {.camera = CAMERA_NONE, .widest = AS_WIDE_AS_21_9};

static const WideCamera *present_camera(void) {
    const WideCamera *c;

    for (c = wide_cameras; c < wide_cameras + sizeof wide_cameras / sizeof *wide_cameras; c++) {
        if (c->room == gOptions.room && c->camera == gRoomCameras.now && c->scenario == gOptions.scenario && c->variant == gOptions.roomVariant) {
            return c;
        }
    }
    return gRoomCameras.now == CAMERA_NONE ? &at_a_door : NULL;
}

/* A scene is marked as playing while the room still fades to black before it, for half a second (GamePhase_PlayMessage). Until then the room is seen
   through its own camera, and gMsgWork is left over from the scene before. */
static s32 in_scene(void) {
    return gGame.msgPlaying && gGame.state != IN_PLAY && !(gGame.state == PLAYS_A_SCENE && gGame.step < SCENE_IS_THERE);
}

/* A scene has cameras of its own, which go by its clock; the number of a room's camera is only left over from before. */
static s32 scene_width(void) {
    const WideShot *s;

    for (s = wide_shots; s < wide_shots + sizeof wide_shots / sizeof *wide_shots; s++) {
        if (s->scenario == gOptions.scenario && s->scene == gMsgWork.a && s->part == gMsgWork.b && gMsgWork.frames >= s->from && gMsgWork.frames <= s->to) {
            return s->widest;
        }
    }
    renderer_undecided_scene(gOptions.scenario, gMsgWork.a, gMsgWork.b);
    return AS_ON_A_TV;
}

/* How wide the room may be shown now. */
static s32 widest_now(const WideCamera *camera) {
    static s32 last = AS_ON_A_TV;

    if (view_draws()) {
        return AS_WIDE_AS_21_9;                             /* our own camera shows every part of the set */
    }
    if (in_scene() && (gMsgWork.kind == SHOWS_A_FILM || gMsgWork.frames == 0)) {
        return last;                                        /* a film, or a scene that has not begun: for a step the room is still there */
    }
    if (in_scene()) {
        last = scene_width();
    } else if (camera != NULL) {
        last = camera->widest;
    } else if (gGame.state != CHANGES_ROOM) {               /* for a step the new room still has the old one's camera number: the width stays */
        last = AS_ON_A_TV;
        if (gOptions.room != NO_ROOM_YET) {
            renderer_undecided_view(gOptions.scenario << 24 | gOptions.room << 16 | gOptions.roomVariant << 8 | gRoomCameras.now);
        }
    }
    return last;
}

static s32 opens(const WideCamera *camera, s32 part) {
    s32 i;

    if (renderer_every_part()) {
        return 1;
    }
    if (view_draws()) {
        return view_shows_part(part);
    }
    if (camera != NULL) {
        for (i = 1; i <= camera->opened[0]; i++) {
            if (camera->opened[i] == part) {
                return 1;
            }
        }
    }
    return 0;
}

static void draw_part(Room *room, s32 number, s32 is_opened) {
    RoomPart *part = &room->parts[number];
    Mat44 place;
    s32 i;

    if (part->model == 0 || part->model == NO_MODEL) {
        return;
    }
    /* What moves, such as a door, has a place of its own. */
    if ((room->mtxOverride[number / 32] & 1 << number % 32) && room->partMtxPtr[number] != NULL) {
        place = *room->partMtxPtr[number];
    } else {
        place = room->partMtx[number];
    }
    flmatAddTrans2(&place, room->offset);
    flSetRenderState(RS_MTX_SLOT(0), (u32)&place);
    /* Mist and beams of light are often painted on upright cards, right for one camera of the game. From any other side they are pale boxes. */
    if (view_draws() && renderer_mesh_is_mist(part->model)) {
        return;
    }
    if (part->unk88 != 0) {
        apply_part_render_state(part, &room->unk920[number]);
    }
    for (i = 0; i < part->nTex; i++) {
        flSetRenderState((u8)(FIRST_TEXTURE_STAGE + i), (u32)gMaterials[room->texId[part->tex[i]]]);
    }
    if (is_opened) {
        draw_mesh_unknown_to_game(part->model);
    } else {
        flExecuteClay(part->model, 0);
    }
}

/* What the engine writes when it draws: the settings of the drawing, and in the memory for this picture the matrices and lights of each part. The renderer has
   taken all it needs when a part is drawn, so for an opened part everything is put back: the game must not be able to tell a wide picture from another. */
enum { FIRST_SET = 0 };
enum {
    SETTINGS_SIZE = 0x5C,           /* flTextureStage to gCurrentTexture */
    RECORDS_SIZE = 0xBA24,          /* gRsMaterials to gPacketCur */
    MOST_FOR_A_PART = 0x4000
};

static void draw_without_a_trace(Room *room, s32 number) {
    static u8 settings[SETTINGS_SIZE], records[RECORDS_SIZE], picture_memory[MOST_FOR_A_PART];
    u8 *next = gPacketCur;

    memcpy(settings, &flTextureStage, sizeof settings);
    memcpy(records, gRsMaterials, sizeof records);
    memcpy(picture_memory, next, sizeof picture_memory);
    draw_part(room, number, 1);
    if (gPacketCur - next > MOST_FOR_A_PART) {
        renderer_missing("an opened part that needs more of the picture's memory than is put back");
    }
    memcpy(next, picture_memory, sizeof picture_memory);
    memcpy(gRsMaterials, records, sizeof records);
    memcpy(&flTextureStage, settings, sizeof settings);
    /* The renderer has to hear of it too: a character drawn next would be as see-through as this part. */
    flPS2SendRenderState_ALPHA(flSystemRenderOperation, FIRST_SET);
    flPS2SendRenderState_TEST(flSystemRenderOperation, FIRST_SET);
    flPS2SendRenderState_ZBUF(flSystemRenderOperation, FIRST_SET);
    Gs_QueueTexFilter(flSystemRenderOperation, FIRST_SET);
}

static Room *drawn_last;
Room *room_drawn_last(void) { return drawn_last; }

void draw_room_parts(void *drawn) {
    Room *room = drawn;
    const WideCamera *camera = in_scene() ? NULL : present_camera();
    s32 widest, group, i;

    drawn_last = room;
    if (room->visible == 0) {
        return;
    }
    widest = widest_now(camera);
    if (!renderer_is_wide()) {
        camera = NULL;                      /* no opened parts */
    }
    renderer_room(widest);
    reset_texture_matrix();
    for (group = 0; group < room->nGroups; group++) {
        scan_sixty_four_auxiliary_lights((f32 *)&room->groupPos[group], room->groupArg[group]);
        for (i = 0; i < room->groupCount[group]; i++) {
            s32 part = room->groupFirst[group] + i;
            s32 flags = room->partFlags[part];

            if ((flags & HIDDEN) || view_hides_prop(part)) {
                continue;
            }
            if (flags & SHOWN) {
                draw_part(room, part, 0);
            } else if (opens(camera, part)) {
                draw_without_a_trace(room, part);
            }
        }
    }
}
