/* A camera behind the character, or in its eyes, which the player turns. The game never learns of it: its fixed cameras go on choosing by the
   character's place, and scripts, lights, enemies and partners go by them as always. Only while a step is drawn does ours stand in their place, and
   the stick is turned, so that forward is where the player looks. Scenes, doors and views that a script asks for stay the game's own. */
#include "char_fire_held_weapon_f2.h"
#include "char_fire_held_weapon_f1_decls.h"
#include "common.h"
#include "options.h"
#include "object.h"
#include "camera.h"
#include "game.h"
#include "effect.h"
#include "room.h"
#include "model.h"
#include "gamedecl.h"
#include "ctrl_bits.h"
#include "room_cameras_externs.h"
#include "port/drawing/renderer.h"
#include "port/play/photo.h"
#include "port/play/play.h"
#include "port/play/view.h"

extern DrawObjFull gPlayers[];
extern RoomCams gRoomCameras;
f32 Angle_Sin16(s32 angle);
f32 Angle_Cos16(s32 angle);
f32 flSqrt(f32 v);
f32 flArcTan2(f32 y, f32 x);
s16 Geom_HeadingTo(const f32 *a, const f32 *b);
s32 Grid_ShortenSegment(f32 *from, f32 *to, f32 *hit, f32 *normal, s32 mask, s32 b, s32 *kind);
void Camera_SendToRenderer(void);

enum { PHASE_PLAYING = 2, NO_CAMERA = 0xFF };
enum { ACTION_MOVE = 1, ACTION_AIM, STEP_STANDS = 0, STEP_QUICK_TURN = 0x15 };       /* Character.act */
enum { STAYS_AT_CAMERA = 0x10 };                    /* a flag of the light effects */
enum { PHOTO_NUMBERS = 0x40000000 };                /* apart from view.number */
enum { MOST_HIDDEN = 64, CORNERS = 8 };              /* effects; of a camera's box */
enum { NECK = 0x14, HEAD = 0x15, MOST_BONES = 96 };
static const f32 BELOW_NECK = 14.0f, BEHIND_NECK = 10.0f, INSIDE = 45.0f;
enum { UP = 0x2800, DOWN = 0x2C00 };                /* how far the player can look up and down: 56 and 62 degrees */
enum { PUSHED = 0x25, BACKWARD = 0x2000 };         /* the game's own least push of a stick; an eighth of a turn to both sides of straight back */
enum { STICK_BUTTONS = CTRL_FORWARD | CTRL_BACK | CTRL_TURN };
enum { STOPS_WALKERS = 0x20FFFF };                  /* the walls that a character cannot pass, for Grid_ShortenSegment */
static const f32 CLOSER = 0.5f, NARROWER = 12.0f, MOVES_IN = 0.25f;      /* while aiming: of the distance; degrees; of the way in a step */
static const f32 KEEPS_OFF = 14.0f, OUT_AGAIN = 0.12f, OVER_HEAD = 45.0f, NEAREST = 3.0f, LOOKS_AT = 500.0f;
static const f32 LEVEL = 0x500, STAYED = 150.0f, SWING = 0x1100;
static const f32 WEAPON_AHEAD = 52.0f, WEAPON_RIGHT = 14.0f, WEAPON_BELOW = 17.0f, STEADY = 0.88f, FROM_THE_HIP = 65.0f, MOST_HIGHER = 8.0f;      /* from the eyes; of the hands' own motion, what is taken away */
static const f32 CALM = 0.15f, EYES = 6.0f, BEFORE_FACE = 9.0f;          /* of the head's motion in a step; from the head's bone */

static struct {
    f32 turn, pitch;                    /* where the player looks: 0x10000 a full turn, as a character's heading; pitch down */
    f32 close;                          /* 1 while the weapon is up: nearer to the character; between on the way */
    f32 reach;                          /* how much of the way behind the character is free, eased: 0 to 1 */
    f32 eye[3];                         /* where the last step was seen from */
    s32 is_set;                         /* turn and pitch are the player's; else the view begins behind the character */
    s32 number;                         /* another one after each break, for the pictures between two steps */
    s32 draws;
    s32 room;                           /* where the character was in the last step, */
    f32 stood[3];
    f32 head[3];                        /* its head from there, eased, for a look from the eyes; */
    s32 head_number;                    /* `number` then */
    f32 moved[3];                       /* how far aside our character is drawn, for a look from the eyes */
    Mat44 seen;                         /* the view matrix of the last step */
    s32 is_inside;                      /* the camera is where the head is */
    s32 was_turning;
    f32 turns_on;                       /* what is left of a swing after the quick turn */
} view;

static DrawObjFull *our_player(void) { return &gPlayers[gGame.playerNo]; }
static f32 *head_of(DrawObjFull *player) { return ((FlBone **)((Slot1468 *)player->model)->blocks)[HEAD]->world[3]; }
static s32 view_in_eyes(void) { return view_setting(VIEW_KIND) == VIEW_FIRST_PERSON; }

/* Whether the player's own camera has the picture. Else a scene, a door or a script has it. */
s32 view_counts(void) {
    if (view_setting(VIEW_KIND) == VIEW_ORIGINAL || !play_runs()) {
        return 0;
    }
    return gGame.state == PHASE_PLAYING && !gGame.msgPlaying && gRoomCameras.ready && gRoomCameras.now != NO_CAMERA && gRoomCameras.forcedTime == 0 &&
           (gRoomCameras.view == 0 || gRoomCameras.view == CAMERA_VIEW_HEIGHT_CURVE) && our_player()->active;
}

s32 view_draws(void) { return view.draws; }

/* The fixed cameras do not have the picture. */
static s32 is_free(void) { return photo_is_on() || view_counts(); }

/* Some parts of a room are props for one fixed camera alone: a log before its lens, a mound that hides the edge of the set. Another camera leaves them out, though
   it looks at the very place where they stand. So what the camera of the present zone sees the place of, near the player, and does not show is not there. */
enum { PARTS = 128 };
static struct { u32 parts[PARTS / 32], of_others[PARTS / 32], props[PARTS / 32]; s32 camera, room, variant; } absent;     /* of_others: some camera left it out so */

Room *room_drawn_last(void);                    /* port/drawing/room.c */

static void find_absent(const Camera *fixed, const DrawObjFull *player) {
    static const f32 NEAR = 700.0f, MOST_OF_IT = 0.5f, TV = 4.0f / 3.0f, MIDDLE = 0.85f, BEFORE_LENS = 800.0f, ALL_ROUND = 1000.0f;
    enum { HALF_TURN = 0x8000, NO_CAMERA_NOW = 0xFF };
    Room *room = room_drawn_last();
    f32 lens[12], *right = &lens[3], *up = &lens[6], *ahead = &lens[9], far, flat, down;
    s16 half = fixed->fov * (HALF_TURN / 360.0f);
    s32 part;

    if (absent.room != gOptions.room || absent.variant != gOptions.roomVariant) {
        memset(&absent, 0, sizeof absent);
    }
    if (absent.camera != gRoomCameras.now || absent.room != gOptions.room || absent.variant != gOptions.roomVariant) {
        memset(absent.parts, 0, sizeof absent.parts);
        memset(absent.props, 0, sizeof absent.props);
        absent.camera = gRoomCameras.now;
        absent.room = gOptions.room;
        absent.variant = gOptions.roomVariant;
    }
    if (room == NULL || gRoomCameras.now == NO_CAMERA_NOW) {
        return;
    }
    lens[0] = fixed->pos.x, lens[1] = fixed->pos.y, lens[2] = fixed->pos.z;
    ahead[0] = fixed->target.x - lens[0], ahead[1] = fixed->target.y - lens[1], ahead[2] = fixed->target.z - lens[2];
    flat = flSqrt(ahead[0] * ahead[0] + ahead[2] * ahead[2]);
    far = flSqrt(flat * flat + ahead[1] * ahead[1]);
    if (flat < 1.0f) {
        return;                                                 /* straight down: none of the disc's does */
    }
    right[0] = -ahead[2] / flat, right[1] = 0.0f, right[2] = ahead[0] / flat;
    ahead[0] /= far, ahead[1] /= far, ahead[2] /= far;
    up[0] = -right[2] * ahead[1], up[1] = right[2] * ahead[0] - right[0] * ahead[2], up[2] = right[0] * ahead[1];
    down = Angle_Sin16(half) / Angle_Cos16(half) * MIDDLE;
    for (part = 0; part < room->nParts && part < PARTS; part++) {
        s32 model = room->parts[part].model;
        Mat44 at;

        if (model == 0 || model == -1 || (absent.parts[part / 32] >> part % 32 & 1) || (absent.props[part / 32] >> part % 32 & 1)) {
            continue;
        }
        at = room->partMtx[part];
        flmatAddTrans2(&at, room->offset);
        if (room->partFlags[part] & 1) {
            /* This camera's own: a prop when it stands right before the lens and another camera knows nothing of it */
            if ((absent.of_others[part / 32] >> part % 32 & 1) && renderer_mesh_in_picture(model, &at, lens, ALL_ROUND, ALL_ROUND, lens, BEFORE_LENS) > 0.0f) {
                absent.props[part / 32] |= 1u << part % 32;
            }
            continue;
        }
        if (renderer_mesh_in_picture(model, &at, lens, down * TV, down, player->pos, NEAR) > MOST_OF_IT) {
            absent.parts[part / 32] |= 1u << part % 32;
            absent.of_others[part / 32] |= 1u << part % 32;
        }
    }
}

/* Of the parts that the game itself shows now */
s32 view_hides_prop(s32 part) { return view.draws && part < PARTS && (absent.props[part / 32] >> part % 32 & 1); }

s32 view_shows_part(s32 part) {
    s32 i;

    if (part < PARTS && (absent.parts[part / 32] >> part % 32 & 1)) {
        return 0;
    }

    for (i = 0; i < gRoomCameras.count; i++) {
        if (gRoomCameras.cams[i].parts[part / 32] & 1 << part % 32) {
            return 1;
        }
    }
    return 0;
}

static void way_of(f32 *way) {
    s32 turn = (s32)view.turn;
    s32 pitch = (s32)view.pitch;

    way[0] = Angle_Sin16(turn) * Angle_Cos16(pitch);
    way[1] = -Angle_Sin16(pitch);
    way[2] = Angle_Cos16(turn) * Angle_Cos16(pitch);
}

/* Who stands and looks round from the eyes turns the body too. */
static void turn_with_eyes(DrawObjFull *player) {
    if (view_in_eyes() && view_counts() && player->act[0] == ACTION_MOVE && player->act[1] == STEP_STANDS && view.turns_on == 0.0f) {
        player->rot[1] = (s32)view.turn;
    }
}

void view_leans_to(const f32 *place, f32 share) {
    static const f32 HALF_TURN = 32768.0f, PI = 3.14159265f;
    f32 x = place[0] - view.eye[0], y = place[1] - view.eye[1], z = place[2] - view.eye[2];
    f32 pitch;

    if (!view.is_set) {
        return;
    }
    pitch = -flArcTan2(y, flSqrt(x * x + z * z)) / PI * HALF_TURN;
    view.turn += (s16)(Geom_HeadingTo(view.eye, place) - (s32)view.turn) * share;
    view.pitch += (pitch - view.pitch) * share;
}

/* The player looks to the right and down by so much. */
void port_turn_view(s32 right, s32 down) {
    view.turn -= right;
    view.pitch += down;
    view.pitch = view.pitch > DOWN ? DOWN : view.pitch < -UP ? -UP : view.pitch;
    if (view.is_set) {
        f32 way[3];

        way_of(way);
        view_aim_step(our_player(), view.eye, way);
        turn_with_eyes(our_player());
    }
}

/* Whether the mouse and the right stick turn the camera now. */
s32 port_view_counts(void) { return view_counts(); }

/* How much of the way from one place to another is free, 0 to 1. The camera has some width: the four lines beside the middle one are its corners. */
static f32 free_way(const f32 *from, const f32 *to, const f32 *right) {
    static const f32 corners[5][2] = {{0.0f, 0.0f}, {1.0f, 1.0f}, {-1.0f, 1.0f}, {1.0f, -1.0f}, {-1.0f, -1.0f}};
    f32 length = flSqrt((to[0] - from[0]) * (to[0] - from[0]) + (to[1] - from[1]) * (to[1] - from[1]) + (to[2] - from[2]) * (to[2] - from[2]));
    f32 least = length;
    s32 i, k;

    if (length < 1.0f) {
        return 1.0f;
    }
    for (i = 0; i < 5; i++) {
        f32 a[3], b[3], hit[3], normal[3];
        f32 way = 0.0f;
        s32 kind;

        for (k = 0; k < 3; k++) {
            f32 beside = right[k] * corners[i][0] * KEEPS_OFF * 0.7f + (k == 1 ? corners[i][1] * KEEPS_OFF * 0.7f : 0.0f);

            a[k] = from[k];
            b[k] = to[k] + beside + (to[k] - from[k]) / length * KEEPS_OFF;
        }
        if (!Grid_ShortenSegment(a, b, hit, normal, STOPS_WALKERS, 0, &kind)) {
            continue;
        }
        for (k = 0; k < 3; k++) {
            way += (hit[k] - from[k]) * (to[k] - from[k]) / length;
        }
        least = way - KEEPS_OFF < least ? way - KEEPS_OFF : least;
    }
    return least < 0.0f ? 0.0f : least / length;
}

/* Behind the character, unless the last picture was seen from close by: after a panel or a map the player looks on where they did. */
static void begin(DrawObjFull *player) {
    f32 x = player->pos[0] - view.stood[0];
    f32 z = player->pos[2] - view.stood[2];

    if (view.room != player->room || x * x + z * z > STAYED * STAYED) {
        view.turn = player->rot[1] & 0xFFFF;
        view.pitch = LEVEL;
        view.room = player->room;
    }
    view.is_set = 1;
    view.reach = 1.0f;
    view.close = 0.0f;
    view.turns_on = 0;
    view.number++;
}

/* The game's quick turn leaves the character with its back to where the player looks. The camera swings round with it. */
static void follow_quick_turn(DrawObjFull *player) {
    s32 turns = player->act[0] == ACTION_MOVE && player->act[1] == STEP_QUICK_TURN;

    if (turns && !view.was_turning) {
        view.turns_on = (s16)(player->rot[1] + 0x8000 - (s32)view.turn);
    }
    view.was_turning = turns;
    view.turn += view.turns_on > SWING ? SWING : view.turns_on < -SWING ? -SWING : view.turns_on;
    view.turns_on = view.turns_on > SWING ? view.turns_on - SWING : view.turns_on < -SWING ? view.turns_on + SWING : 0;
}

/* `at` moves along `way` as far as nothing stands there. */
static void go(f32 *at, const f32 *way, f32 far, const f32 *right) {
    f32 to[3];
    f32 part;
    s32 i;

    for (i = 0; i < 3; i++) {
        to[i] = at[i] + way[i] * far;
    }
    part = free_way(at, to, right);
    for (i = 0; i < 3; i++) {
        at[i] += way[i] * far * part;
    }
}

/* The hands of the game are carried for a camera across the room: seen from the eyes they stand in the way, and a shot throws them up into the middle. So
   the body is drawn where the weapon is low on the right, and little of the shot is left. Only the picture knows of it. */
static void hold_weapon_low(DrawObjFull *player, const f32 *way, const f32 *right) {
    FireModel *weapon = player->handItem != 0 ? D_003967EC[(u8)player->handItem].model : NULL;
    f32 up[3], off[3];
    f32 higher, part;
    s32 i;

    memset(view.moved, 0, sizeof view.moved);
    if (!view_in_eyes() || weapon == NULL || view.close < 0.02f) {
        return;
    }
    up[0] = right[1] * way[2] - right[2] * way[1];
    up[1] = right[2] * way[0] - right[0] * way[2];
    up[2] = right[0] * way[1] - right[1] * way[0];
    if (up[1] < 0.0f) {
        up[0] = -up[0];
        up[1] = -up[1];
        up[2] = -up[2];
    }
    for (i = 0; i < 3; i++) {
        off[i] = view.eye[i] + way[i] * WEAPON_AHEAD + right[i] * WEAPON_RIGHT - up[i] * WEAPON_BELOW - weapon->pos[i];
    }
    /* On its way up from the hip it is left alone, and the shoulders never come up to the eyes. */
    higher = off[0] * up[0] + off[1] * up[1] + off[2] * up[2];
    part = (FROM_THE_HIP - flSqrt(off[0] * off[0] + off[1] * off[1] + off[2] * off[2])) / 20.0f;
    part = (part < 0.0f ? 0.0f : part > 1.0f ? 1.0f : part) * view.close * STEADY;
    for (i = 0; i < 3; i++) {
        view.moved[i] = (off[i] - (higher > MOST_HIGHER ? up[i] * (higher - MOST_HIGHER) : 0.0f)) * part;
    }
}

static void place_camera(void) {
    static const f32 up[3] = {0.0f, 1.0f, 0.0f};
    static const f32 sides[] = {40.0f, -40.0f, 0.0f};            /* the right shoulder, the left one, over the head */
    DrawObjFull *player = our_player();
    f32 way[3], right[3], at[3], eye[3];
    f32 distance, part;
    s32 i;

    if (!view.is_set) {
        begin(player);
    }
    follow_quick_turn(player);
    view.close += ((player->act[0] == ACTION_AIM) - view.close) * MOVES_IN;
    way_of(way);
    right[0] = -Angle_Cos16((s32)view.turn);
    right[1] = 0.0f;
    right[2] = Angle_Sin16((s32)view.turn);
    for (i = 0; i < 3; i++) {
        at[i] = player->pos[i];
        view.stood[i] = player->pos[i];
    }
    if (view_in_eyes()) {
        f32 ahead[3];

        /* The head as the character carries it, but calmer; and before the face, not inside it */
        for (i = 0; i < 3; i++) {
            f32 head = head_of(player)[i] - player->pos[i];

            view.head[i] = view.number != view.head_number ? head : view.head[i] + (head - view.head[i]) * CALM;
        }
        view.head_number = view.number;
        ahead[0] = Angle_Sin16((s32)view.turn);
        ahead[1] = 0.0f;
        ahead[2] = Angle_Cos16((s32)view.turn);
        at[1] += view.head[1] + EYES;
        go(at, right, view.head[0] * right[0] + view.head[2] * right[2], right);
        go(at, ahead, view.head[0] * ahead[0] + view.head[2] * ahead[2] + BEFORE_FACE, right);
        for (i = 0; i < 3; i++) {
            eye[i] = at[i];
        }
    } else {
        distance = view_setting(VIEW_DISTANCE) * (1.0f - CLOSER * view.close);
        at[1] += view_setting(VIEW_HEIGHT);
        go(at, up, OVER_HEAD * (1.0f - view.reach), right);              /* with a wall behind, over the head and not into it */
        go(at, right, sides[view_setting(VIEW_SHOULDER)], right);
        for (i = 0; i < 3; i++) {
            eye[i] = at[i] - way[i] * distance;
        }
        part = free_way(at, eye, right);
        /* A wall is there at once; away from it the camera goes slowly. */
        view.reach = part < view.reach ? part : view.reach + (part - view.reach) * OUT_AGAIN;
        for (i = 0; i < 3; i++) {
            eye[i] = at[i] - way[i] * distance * view.reach;
        }
        view.is_inside = distance * view.reach < INSIDE;
    }
    for (i = 0; i < 3; i++) {
        view.eye[i] = eye[i];
        (&gCamera.pos.x)[i] = eye[i];
        (&gCamera.target.x)[i] = eye[i] + way[i] * LOOKS_AT;
    }
    hold_weapon_low(player, way, right);
    gCamera.fov = view_setting(VIEW_ANGLE) - NARROWER * view.close;
    gCamera.near = NEAREST;
    gCamera.roll = 0;
}

/* Fires and smoke of a room show only from the fixed cameras that have them on their list. Ours shows all that any of them shows. The game's own mark for
   it changes only while the step is drawn. */
static struct { Obj250L *effects[MOST_HIDDEN]; s32 count; } hidden;

/* A camera inside a locker, for who hides there: its box of floor holds one person. What only such a one shows is a mask with slits before its lens, and
   from anywhere else that is a black board on the locker's door. */
static s32 is_inside_locker(const RoomCam *camera) {
    static const f32 ONE_PERSON = 160.0f;
    s32 k;

    for (k = 1; k < CORNERS; k++) {
        f32 across = camera->zone[k][0] - camera->zone[0][0], along = camera->zone[k][2] - camera->zone[0][2];

        if (across > ONE_PERSON || across < -ONE_PERSON || along > ONE_PERSON || along < -ONE_PERSON) {
            return 0;
        }
    }
    return 1;
}

void game_Effect_ShowFromMask(Obj250L *effect);
void Effect_ShowFromMask(Obj250L *effect) {
    s32 i;

    game_Effect_ShowFromMask(effect);
    if (effect->visible || hidden.count == MOST_HIDDEN || !is_free()) {
        return;
    }
    for (i = 0; i < gRoomCameras.count; i++) {
        if ((*(u32 *)gRoomCameras.cams[i].shownEffects & 1 << effect->unk30) && !is_inside_locker(&gRoomCameras.cams[i])) {
            hidden.effects[hidden.count++] = effect;
            return;
        }
    }
}

/* A veil of mist, or a film of rain and grain, can hang before the lens of the fixed camera and just fill its picture. From anywhere else its edges show, so
   it is left out of ours. */
static struct { Obj250L *effects[MOST_HIDDEN]; u8 was_visible[MOST_HIDDEN]; s32 count; } at_lens;

void game_RoomLight_UpdateEffect(Obj250L *effect);
void RoomLight_UpdateEffect(Obj250L *effect) {
    game_RoomLight_UpdateEffect(effect);
    if (effect->active && (effect->unk23A & STAYS_AT_CAMERA) && at_lens.count < MOST_HIDDEN && is_free()) {
        at_lens.effects[at_lens.count++] = effect;
    }
}

static void take_from_lens(void) {
    s32 i;

    for (i = 0; i < at_lens.count; i++) {
        at_lens.was_visible[i] = at_lens.effects[i]->visible;
        at_lens.effects[i]->visible = 0;
    }
}

static void put_back(void) {
    s32 i;

    for (i = 0; i < at_lens.count; i++) {
        at_lens.effects[i]->visible = at_lens.was_visible[i];
    }
}

/* What is heard goes by the camera as well: how loud it is, and from which side. */
s32 game_compute_placed_sound_volume_pan(f32 *place, s32 *table, s32 *volume, s32 *side);
void note_sound_place(const f32 *place);           /* sound_places.c */
s32 compute_placed_sound_volume_pan(f32 *place, s32 *table, s32 *volume, s32 *side) {
    Mat44 kept = gViewMatrix;
    s32 heard;

    if (view.is_set && view_counts()) {
        gViewMatrix = view.seen;
    }
    note_sound_place(place);
    heard = game_compute_placed_sound_volume_pan(place, table, volume, side);
    gViewMatrix = kept;
    return heard;
}

static void show_hidden(s32 show) {
    s32 i;

    for (i = 0; i < hidden.count; i++) {
        if (hidden.effects[i]->visible != show) {
            hidden.effects[i]->visible = show;
        }
    }
}

static void draw_step(void (*of_game)(void)) {
    DrawObjFull *player = our_player();
    FireModel *weapon;
    Camera kept;
    f32 place[3];
    u8 switches[sizeof gWorldState.cameraSwitch];
    s32 i;

    view.draws = is_free();
    if (!view.draws) {
        view.is_set = 0;
        of_game();
        hidden.count = at_lens.count = 0;
        return;
    }
    kept = gCamera;
    find_absent(&kept, player);
    if (view_counts()) {
        place_camera();
    }
    if (photo_is_on()) {                        /* it begins where the picture was seen from */
        photo_place_camera();
        memset(view.moved, 0, sizeof view.moved);
        view.is_inside = 0;
    }
    renderer_camera_goes_on(photo_is_on() ? PHOTO_NUMBERS + photo_number() : view.number);
    show_hidden(1);
    take_from_lens();
    /* Two of a fixed camera's switches hide the characters, because that camera would stand in them */
    memcpy(switches, gWorldState.cameraSwitch, sizeof switches);
    memset(gWorldState.cameraSwitch, 0, 2 * sizeof *gWorldState.cameraSwitch);
    weapon = player->handItem != 0 ? D_003967EC[(u8)player->handItem].model : NULL;
    if (weapon != NULL) {
        memcpy(place, weapon->pos, sizeof place);
        for (i = 0; i < 3; i++) {
            weapon->pos[i] += view.moved[i];
        }
    }
    of_game();
    if (weapon != NULL) {
        memcpy(weapon->pos, place, sizeof place);
    }
    memcpy(gWorldState.cameraSwitch, switches, sizeof switches);
    put_back();
    show_hidden(0);
    hidden.count = at_lens.count = 0;
    if (!photo_is_on()) {
        view.seen = gViewMatrix;
    }
    gCamera = kept;
    Camera_SendToRenderer();
    view.draws = 0;
}

#ifdef VERSION_F2
void game_Ingame_RenderFrameF2(void);
void Ingame_RenderFrameF2(void) { draw_step(game_Ingame_RenderFrameF2); }
#else
void game_Ingame_RenderFrame(void);
void Ingame_RenderFrame(void) { draw_step(game_Ingame_RenderFrame); }
#endif

/* In these the character goes by the stick's own four ways: along a wall, on a ladder, pushing. */
static s32 goes_by_the_stick(DrawObjFull *player) {
    switch (player->motionKind) {
    case 0x1A:
    case 0xB0:
    case 0x80:
    case 0x27:
    case 0x31:
        return 1;
    }
    return player->character == 1 && player->motionKind == 0x41;
}

static void set_stick_buttons(DrawObjFull *player, s32 buttons) {
    player->ctrl.cur = (player->ctrl.cur & ~STICK_BUTTONS) | buttons;
    player->ctrl.pressed = player->ctrl.cur & ~player->ctrl.prev[0];
    player->ctrl.released = player->ctrl.prev[0] & ~player->ctrl.cur;
}

/* The game takes the stick as seen from its own camera. So it gets the stick turned by what lies between that camera and ours. One of the game's cameras
   taking over from another is nothing to our player, who has seen no cut. A script's stick was
   recorded for the game's cameras. */
void game_Player_SetStickButtons(DrawObjFull *player);
void Player_SetStickButtons(DrawObjFull *player) {
    u16 stick = player->ctrl.langle;

    if (player != our_player() || !view.is_set || !view_counts() || type_counts(0) || goes_by_the_stick(player)) {
        game_Player_SetStickButtons(player);
        return;
    }
    gRoomCameras.changed = 0;
    player->keepDirection = 0;
    player->ctrl.langle = stick + (s32)view.turn - Geom_HeadingTo(&gCamera.pos.x, &gCamera.target.x);
    game_Player_SetStickButtons(player);
    player->ctrl.langle = stick;
    if (view_aims()) {                  /* the mouse turns the character then, and lifts the barrel */
        set_stick_buttons(player, 0);
    } else if (view_in_eyes() && player->ctrl.lmag > PUSHED && (u16)(stick - 0x8000 + BACKWARD) < 2 * BACKWARD) {
        /* Who looks from the eyes walks backwards, as with the direction button down, and does not turn round. */
        set_stick_buttons(player, CTRL_BACK);
    }
}

/* The bones from this one on, with all that hang on it, and their places. */
static s32 list_bones(FlBone *bone, FlBone **bones, s32 count) {
    for (; bone != NULL && count < MOST_BONES; bone = bone->next) {
        bones[count++] = bone;
        count = list_bones(bone->child, bones, count);
    }
    return count;
}

/* Who looks from the eyes does not see their own head. It is one skin with the body, so while that is drawn the bones of the head are folded to a point
   behind the neck, and the skin with them. While the weapon is up the whole body is drawn a little aside as well: see hold_weapon_low. */
void game_draw_character_and_held_item(void *drawn);
void draw_character_and_held_item(void *drawn) {
    DrawObjFull *player = drawn;
    FlBone *bones[MOST_BONES], *folds[MOST_BONES], *neck;
    f32 point[3];
    f32 kept[MOST_BONES][4][4];
    s32 count, folded, i, k;

    if (player == our_player() && view.draws && !view_in_eyes() && view.is_inside) {
        return;                             /* back to a wall: the camera is at the head, and would show the inside of it */
    }
    if (!view.draws || !view_in_eyes() || photo_is_on() || player != our_player()) {
        game_draw_character_and_held_item(drawn);
        return;
    }
    count = list_bones(((FlBone **)((Slot1468 *)player->model)->blocks)[0], bones, 0);
    for (i = 0; i < count; i++) {
        memcpy(kept[i], bones[i]->world, sizeof kept[i]);
        for (k = 0; k < 3; k++) {
            bones[i]->world[3][k] += view.moved[k];
        }
    }
    neck = ((FlBone **)((Slot1468 *)player->model)->blocks)[NECK];
    point[0] = neck->world[3][0] - BEHIND_NECK * Angle_Sin16(player->rot[1]);
    point[1] = neck->world[3][1] - BELOW_NECK;
    point[2] = neck->world[3][2] - BEHIND_NECK * Angle_Cos16(player->rot[1]);
    folds[0] = neck;
    folded = list_bones(neck->child, folds, 1);
    for (i = 0; i < folded; i++) {
        memset(folds[i]->world, 0, sizeof kept[i]);
        memcpy(folds[i]->world[3], point, sizeof point);
        folds[i]->world[3][3] = 1.0f;
    }
    game_draw_character_and_held_item(drawn);
    for (i = 0; i < count; i++) {
        memcpy(bones[i]->world, kept[i], sizeof kept[i]);
    }
}
