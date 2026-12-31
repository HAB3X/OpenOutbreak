#include "lamps.h"

#include <math.h>
#include <string.h>

#include "../platform/port.h"
#include "game_addresses.h"
#include "picture_settings.h"

// RoomLight of the game's room_lights.h
typedef struct RoomLamp {
    uint8_t on, group, kind, unused;
    float colour[4], ambient[4], place[3];
    float weakening;                      // 1 / Lamp.reach
    float farthest;                       // from a body that it can be chosen for
} RoomLamp;
enum { KIND_POINT, KIND_OFF = 2, KIND_AS_IT_IS, KIND_EVERYWHERE };
// The decompilation's names: D_007123A0, D_007131A0, and nearLightOffset in gSceneLights
static const uint32_t LAMPS_FOR_BODIES = ADDRESS_D_007123A0, LIGHTS_FOR_ROOM = ADDRESS_D_007131A0,
                      NEAR_LIGHTS_MORE = ADDRESS_gSceneLights + OFFSET_Scene__nearLightOffset;

static const float FULL = 128;            // of a light on everything, as the game gives it to its graphics programs
static const float QUARTER_TURN = 1.5707964f;
// A lamp comes and goes over the last steps of its distance, not at once. More than these would take light from bodies that stand there.
static const float FULL_UNTIL = 0.97f;

static bool flashes_are_dark;             // for tests

static Lamp lamps[LAMPS];
static uint32_t count;
static bool has_flash;                    // among them

static float brightest(const float *colour) { return fmaxf(fmaxf(colour[0], colour[1]), colour[2]); }

// evaluate_cosine_radial_light_weight of the game's lights.c
static float strength_at(const RoomLamp *lamp, float away) {
    return lamp->farthest == 0 || !(away <= lamp->farthest) ? 0 : cosf(QUARTER_TURN * (away / lamp->farthest)) * brightest(lamp->colour);
}

static float coming_and_going(const RoomLamp *lamp, float away) {
    float left = (lamp->farthest - away) / (lamp->farthest * (1 - FULL_UNTIL));
    return lamp->kind == KIND_EVERYWHERE ? 1 : fminf(fmaxf(left, 0), 1);
}

static float within_one(float value) { return fminf(fmaxf(value, 0), 1); }

static bool is_in_group(const RoomLamp *lamp, uint32_t group) { return !(group & 0xFF) || !lamp->group || (group & 0xFF) == lamp->group; }

static void add_lamp(uint32_t number, const RoomLamp *from, float away) {
    float share = coming_and_going(from, away);
    if (share <= 0)
        return;
    Lamp *lamp = &lamps[count++];
    *lamp = (Lamp){.number = number, .reach = 1 / from->weakening};
    memcpy(lamp->place, from->place, sizeof lamp->place);
    // The game makes the other kinds as bright as they are strong here, and adds what a scene's coloured lights add.
    bool as_it_is = from->kind == KIND_POINT || from->kind == KIND_AS_IT_IS || from->kind == KIND_EVERYWHERE;
    float brightness = as_it_is ? 1 : strength_at(from, away) / brightest(from->colour);
    const float *more = game_pointer(NEAR_LIGHTS_MORE);
    for (int i = 0; i < 3; i++) {
        float colour = from->colour[i] * brightness, ambient = from->ambient[i] * brightness;
        lamp->colour[i] = share * (as_it_is ? colour : within_one(colour + more[i]));
        lamp->ambient[i] = FULL * share * (as_it_is ? ambient : within_one(ambient + more[i]));
    }
}

// Whether this light of the bodies' list is a flash, and which of the room's list is the same one, or -1.
static bool is_flash(const RoomLamp *lamp) { return lamp->on && lamp->kind == KIND_POINT && lamp->weakening > 0; }

static int same_for_room(const RoomLamp *flash) {
    const RoomLamp *for_room = game_pointer(LIGHTS_FOR_ROOM);
    for (int i = 0; i < LAMPS; i++)
        if (for_room[i].on && memcmp(for_room[i].place, flash->place, sizeof flash->place) == 0)
            return i;
    return -1;
}

// A flash that the game has put out since the step before stays one step longer, without any strength. So this step looks as the game has it, and in the pictures on the
// way here the flash fades.
static struct { RoomLamp record; uint32_t number; } burning[2][LAMPS];
static uint32_t burning_count[2];
static unsigned present;

static void note_burning(uint32_t number, const RoomLamp *flash) {
    if (burning_count[present] == LAMPS)
        return;
    burning[present][burning_count[present]].record = *flash;
    burning[present][burning_count[present]++].number = number;
}

static void look_at_flashes(void) {
    static uint32_t step;
    if (step == game_step())
        return;
    if (step + 1 != game_step())
        burning_count[present] = 0;                     // some steps ago
    step = game_step();
    present = !present;
    burning_count[present] = 0;
    const RoomLamp *for_bodies = game_pointer(LAMPS_FOR_BODIES), *for_room = game_pointer(LIGHTS_FOR_ROOM);
    for (uint32_t i = 0; i < LAMPS; i++)                // most flashes are in both of the game's lists, some flames are not
        if (is_flash(&for_bodies[i]) && same_for_room(&for_bodies[i]) < 0)
            note_burning(i, &for_bodies[i]);
    for (uint32_t i = 0; i < LAMPS; i++)
        if (for_room[i].on && for_room[i].weakening > 0 && brightest(for_room[i].colour) + brightest(for_room[i].ambient) > 0)
            note_burning(LAMPS + i, &for_room[i]);
}

static bool burns(uint32_t number) {
    for (uint32_t i = 0; i < burning_count[present]; i++)
        if (burning[present][i].number == number)
            return true;
    return false;
}

// Adds what has just gone out in this part of the room. `at` is where a body is, or null for the room.
static void add_gone(Lamp *to, uint32_t *so_far, uint32_t group, const float *at) {
    for (uint32_t i = 0; i < burning_count[!present] && *so_far < LAMPS; i++) {
        const RoomLamp *gone = &burning[!present][i].record;
        float x = at ? gone->place[0] - at[0] : 0, y = at ? gone->place[1] - at[1] : 0, z = at ? gone->place[2] - at[2] : 0;
        if (burns(burning[!present][i].number) || !is_in_group(gone, group) || (at && sqrtf(x * x + y * y + z * z) > gone->farthest))
            continue;
        Lamp *lamp = &to[(*so_far)++];
        *lamp = (Lamp){.number = burning[!present][i].number, .reach = 1 / gone->weakening, .range = gone->farthest};
        memcpy(lamp->place, gone->place, sizeof lamp->place);
    }
}

static void put_out(Lamp *lamp) {
    memset(lamp->colour, 0, sizeof lamp->colour);
    memset(lamp->ambient, 0, sizeof lamp->ambient);
}

void lamps_choose(uint32_t point, uint32_t group) {
    bool with_flashes = picture_settings().dynamic_lights != DYNAMIC_LIGHTS_OFF;
    count = 0;
    has_flash = false;
    if (!(picture_settings().lighting || with_flashes) || !point)
        return;
    const float *at = game_pointer(point);
    const RoomLamp *all = game_pointer(LAMPS_FOR_BODIES);
    for (uint32_t i = 0; i < LAMPS; i++) {
        const RoomLamp *lamp = &all[i];
        if (!lamp->on || !(lamp->weakening > 0) || lamp->kind == KIND_OFF || !is_in_group(lamp, group))
            continue;
        float x = lamp->place[0] - at[0], y = lamp->place[1] - at[1], z = lamp->place[2] - at[2];
        uint32_t before = count;
        add_lamp(i, lamp, sqrtf(x * x + y * y + z * z));
        if (count == before || !with_flashes || !is_flash(lamp))
            continue;
        int same = same_for_room(lamp);
        if (flashes_are_dark)
            put_out(&lamps[before]);
        lamps[before].range = lamp->farthest;
        lamps[before].number = same < 0 ? i : LAMPS + (uint32_t)same;       // one flash has one number, on bodies and on the room
        has_flash = true;
    }
    if (with_flashes) {
        uint32_t burning_lamps = count;
        look_at_flashes();
        add_gone(lamps, &count, group, at);
        has_flash |= count > burning_lamps;
    }
}

bool lamps_have_flash(void) { return has_flash; }

static bool is_dark(const MeshConstants *constants, int light) {
    return brightest(constants->light_colour[light]) <= 0 && brightest(constants->light_ambient[light]) <= 0;
}

static bool is_a_lamp(const float place[3]) {
    for (uint32_t i = 0; i < count; i++)
        if (memcmp(lamps[i].place, place, sizeof lamps[i].place) == 0)
            return true;
    return false;
}

bool lamps_on(const MeshPlace *lights, const MeshConstants *constants, const Lamp **on, uint32_t *how_many) {
    bool first = is_dark(constants, 1), second = is_dark(constants, 2);
    if ((first && second) || !(first || is_a_lamp(lights->place[1])) || !(second || is_a_lamp(lights->place[2])))
        return false;
    *on = lamps;
    *how_many = count;
    return true;
}

static Lamp flashes[LAMPS];
static uint32_t flash_count;

void flashes_keep_dark(void) { flashes_are_dark = true; }

static void add_flash(uint32_t number, const RoomLamp *from) {
    Lamp *flash = &flashes[flash_count++];
    *flash = (Lamp){.number = number, .reach = 1 / from->weakening, .range = from->farthest};
    memcpy(flash->place, from->place, sizeof flash->place);
    for (int i = 0; i < 3; i++) {
        flash->colour[i] = from->colour[i];
        flash->ambient[i] = FULL * from->ambient[i];
    }
    if (flashes_are_dark)
        put_out(flash);
}

void flashes_choose(uint32_t group) {
    flash_count = 0;
    if (picture_settings().dynamic_lights == DYNAMIC_LIGHTS_OFF)
        return;
    look_at_flashes();
    for (uint32_t i = 0; i < burning_count[present]; i++)
        if (is_in_group(&burning[present][i].record, group))
            add_flash(burning[present][i].number, &burning[present][i].record);
    add_gone(flashes, &flash_count, group, NULL);
}

uint32_t flashes_on_room(const Lamp **on) {
    if (on)
        *on = flashes;
    return flash_count;
}
