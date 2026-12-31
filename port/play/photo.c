/* The free camera of PHOTO MODE. It starts where the picture was seen from, flies through walls, and stays in and round the room. Nothing of the game
   learns of it: only while a step is drawn does it stand in the place of the game's camera (view.c). */
#include "common.h"
#include "camera.h"
#include "room_cameras_externs.h"
#include "port/play/photo.h"

extern RoomCams gRoomCameras;
f32 Angle_Sin16(s32 angle);
f32 Angle_Cos16(s32 angle);
f32 flSqrt(f32 v);
s16 Geom_HeadingTo(const f32 *a, const f32 *b);

enum { MOST_PITCH = 0x3C00, CORNERS = 8 };                               /* 84 degrees */
static const f32 A_STEP = 14.0f, FAST = 3.0f, ZOOM_STEP = 1.5f, NARROWEST = 15.0f, WIDEST = 100.0f, ROLL_STEP = 0x100, LOOKS_AT = 500.0f, NEAREST = 3.0f;
static const f32 ROUND_ROOM = 300.0f, OVER_ROOM = 500.0f, ROUND_START = 100.0f;

static struct {
    s32 is_on, begins, number;
    f32 eye[3], turn, pitch, roll, fov;         /* angles: 0x10000 a full turn; pitch down */
    f32 least[3], most[3];                      /* the camera stays between them */
} photo;

s32 photo_is_on(void) { return photo.is_on; }
s32 photo_number(void) { return photo.number; }

static void take_in(const f32 *place, f32 round, f32 over) {
    s32 i;

    for (i = 0; i < 3; i++) {
        f32 above = i == 1 ? over : round;

        photo.least[i] = place[i] - round < photo.least[i] ? place[i] - round : photo.least[i];
        photo.most[i] = place[i] + above > photo.most[i] ? place[i] + above : photo.most[i];
    }
}

/* Every fixed camera of a room has a box of floor that it is for. All of them together are the room. */
static void find_bounds(void) {
    s32 i, k;

    for (i = 0; i < 3; i++) {
        photo.least[i] = photo.most[i] = photo.eye[i];
    }
    take_in(photo.eye, ROUND_START, ROUND_START);
    for (i = 0; i < gRoomCameras.count; i++) {
        for (k = 0; k < CORNERS; k++) {
            f32 corner[3];

            corner[0] = gRoomCameras.cams[i].zone[k][0];
            corner[1] = photo.eye[1];
            corner[2] = gRoomCameras.cams[i].zone[k][2];
            take_in(corner, ROUND_ROOM, OVER_ROOM);
        }
    }
}

static void begin(void) {
    f32 across, down = gCamera.pos.y - gCamera.target.y;
    f32 x = gCamera.target.x - gCamera.pos.x, z = gCamera.target.z - gCamera.pos.z;
    f32 flat[3], level[3];

    photo.eye[0] = gCamera.pos.x;
    photo.eye[1] = gCamera.pos.y;
    photo.eye[2] = gCamera.pos.z;
    photo.turn = (u16)Geom_HeadingTo(&gCamera.pos.x, &gCamera.target.x);
    across = flSqrt(x * x + z * z);
    level[0] = level[1] = level[2] = 0.0f;
    flat[0] = down;                             /* the same sum for the way down: how far across and how far down */
    flat[1] = 0.0f;
    flat[2] = across;
    photo.pitch = Geom_HeadingTo(level, flat);
    photo.roll = (s16)gCamera.roll;
    photo.fov = gCamera.fov;
    photo.begins = 0;
    photo.number++;
    find_bounds();
}

static f32 between(f32 v, f32 least, f32 most) { return v < least ? least : v > most ? most : v; }

void port_photo(s32 on) { photo.is_on = photo.begins = on; }
void port_photo_reset(void) { photo.begins = 1; }

/* Once a step, what the player asks for: `ahead`, `right`, `up` in thousandths of a full push; angles to the right and down; `zoom` and `roll` -1, 0 or 1. */
void port_photo_fly(s32 ahead, s32 right, s32 up, s32 fast, s32 turn, s32 down, s32 zoom, s32 roll) {
    f32 way[3], move[3];
    f32 far = A_STEP * (fast ? FAST : 1.0f) / 1000.0f, push;
    s32 i;

    if (!photo.is_on || photo.begins) {
        return;
    }
    photo.turn -= turn;
    photo.pitch = between(photo.pitch + down, -MOST_PITCH, MOST_PITCH);
    photo.roll = photo.roll + roll * ROLL_STEP;
    photo.fov = between(photo.fov - zoom * ZOOM_STEP, NARROWEST, WIDEST);
    way[0] = Angle_Sin16((s32)photo.turn) * Angle_Cos16((s32)photo.pitch);
    way[1] = -Angle_Sin16((s32)photo.pitch);
    way[2] = Angle_Cos16((s32)photo.turn) * Angle_Cos16((s32)photo.pitch);
    move[0] = way[0] * ahead - Angle_Cos16((s32)photo.turn) * right;
    move[1] = way[1] * ahead + up;
    move[2] = way[2] * ahead + Angle_Sin16((s32)photo.turn) * right;
    push = flSqrt(move[0] * move[0] + move[1] * move[1] + move[2] * move[2]);
    if (push > 1000.0f) {                       /* two keys together are no faster than one */
        far *= 1000.0f / push;
    }
    for (i = 0; i < 3; i++) {
        photo.eye[i] = between(photo.eye[i] + move[i] * far, photo.least[i], photo.most[i]);
    }
}

void photo_place_camera(void) {
    f32 way[3];
    s32 i;

    if (photo.begins) {
        begin();
    }
    way[0] = Angle_Sin16((s32)photo.turn) * Angle_Cos16((s32)photo.pitch);
    way[1] = -Angle_Sin16((s32)photo.pitch);
    way[2] = Angle_Cos16((s32)photo.turn) * Angle_Cos16((s32)photo.pitch);
    for (i = 0; i < 3; i++) {
        (&gCamera.pos.x)[i] = photo.eye[i];
        (&gCamera.target.x)[i] = photo.eye[i] + way[i] * LOOKS_AT;
    }
    gCamera.fov = photo.fov;
    gCamera.roll = (s32)photo.roll;
    gCamera.near = NEAREST;
}
