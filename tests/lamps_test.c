// Which of a room's lamps are on a body when each dot is lit by itself (drawing/lamps.c), and that nothing of it is there otherwise.
#include "../drawing/lamps.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../drawing/picture_settings.h"
#include "../platform/port.h"
#include "game_addresses.h"

static int passed, failed;
static void check(bool good, const char *what) {
    good ? passed++ : failed++;
    if (!good)
        printf("FAIL: %s\n", what);
}

void stop_program(const char *format, ...) {
    va_list values;
    va_start(values, format);
    vfprintf(stderr, format, values);
    va_end(values);
    exit(2);
}

static uint32_t step = 1;
uint32_t game_step(void) { return step; }

enum { ROOM_LAMPS = ADDRESS_D_007123A0, SIZE = 0x38, POINT = 0x00500000, BRIGHTER = ADDRESS_gSceneLights + OFFSET_Scene__nearLightOffset };

static void put_lamp(int number, uint8_t group, uint8_t kind, float x, float farthest) {
    const float numbers[] = {0.5f, 0.25f, 0.1f, 1, 0.1f, 0.1f, 0.1f, 1, x, 0, 0, 0.01f, farthest};
    uint8_t *at = game_pointer(ROOM_LAMPS + (uint32_t)number * SIZE);
    at[0] = 1;
    at[1] = group;
    at[2] = kind;
    memcpy(at + 4, numbers, sizeof numbers);
}

static const Lamp *lamps;
static uint32_t count;

// What a mesh has whose two near lights are at these places.
static bool ask(float first, float second) {
    const MeshPlace lights = {.place = {{0}, {first, 0, 0}, {second, 0, 0}}};
    const MeshConstants constants = {.light_colour = {{0}, {1, 1, 1, 1}, {1, 1, 1, 1}}};
    lamps = NULL;
    count = 0;
    return lamps_on(&lights, &constants, &lamps, &count);
}

static bool near(float a, float b) { return fabsf(a - b) < 1e-5f; }

static void put_light(uint32_t list, int number, uint8_t group, uint8_t kind, float x) {
    put_lamp(number, group, kind, x, 700);
    if (list != ROOM_LAMPS) {
        memcpy(game_pointer(list + (uint32_t)number * SIZE), game_pointer(ROOM_LAMPS + (uint32_t)number * SIZE), SIZE);
        memset(game_pointer(ROOM_LAMPS + (uint32_t)number * SIZE), 0, SIZE);
    }
}

static void test_flashes(void) {
    enum { FLASHES = ADDRESS_D_007131A0, PAINTED = 1, FLASH = 0 };
    const Lamp *flashes;
    memset(game_pointer(ROOM_LAMPS), 0, 64 * SIZE);
    put_light(FLASHES, 0, 3, FLASH, 100);
    put_light(ROOM_LAMPS, 0, 3, FLASH, 100);    // the same flash, for bodies
    put_light(ROOM_LAMPS, 1, 0, PAINTED, 200);
    put_light(ROOM_LAMPS, 2, 0, FLASH, 300);    // a flame that the game lets shine on bodies only
    flashes_choose(3);
    check(flashes_on_room(NULL) == 0, "without the setting no flash is ours");
    check(picture_setting("dynamic_lights", "low"), "the setting is known");
    flashes_choose(3);
    check(flashes_on_room(&flashes) == 2 && flashes[0].number == 2 && flashes[1].number == LAMPS, "each flash and flame shines on the room once, a painted lamp never");
    flashes_choose(4);
    check(flashes_on_room(&flashes) == 1 && flashes[0].number == 2, "a flash behind the wall, in another part of the room, does not");
    memset(game_pointer(FLASHES), 0, SIZE);
    memset(game_pointer(ROOM_LAMPS), 0, SIZE);
    step++;
    flashes_choose(3);
    check(flashes_on_room(&flashes) == 2 && flashes[1].number == LAMPS && flashes[1].colour[0] == 0 && flashes[1].range == 700, "a flash that has gone stays a step without strength, to fade");
    lamps_choose(POINT, 3);
    check(lamps_have_flash() && ask(200, 300) && lamps[count - 1].number == LAMPS && lamps[count - 1].colour[0] == 0, "on a body too");
    step++;
    flashes_choose(3);
    check(flashes_on_room(&flashes) == 1 && flashes[0].number == 2, "and then it is gone");
}

int main(void) {
    game_memory_start();
    enum { LAMP = 0, OTHER_KIND = 1 };
    put_lamp(0, 0, LAMP, 100, 1000);
    put_lamp(1, 1, LAMP, 200, 1000);
    put_lamp(2, 2, LAMP, 250, 1000);        // in another part of the room
    put_lamp(3, 0, 2, 50, 1000);            // out
    put_lamp(4, 0, LAMP, 2000, 1000);       // too far
    put_lamp(5, 1, LAMP, 300, 1000);
    put_lamp(6, 1, LAMP, 985, 1000);        // half way through the last part of its distance
    lamps_choose(POINT, 1);
    check(!ask(100, 200), "with the original's lighting there are no lamps of ours");
    check(picture_setting("lighting", "enhanced"), "the setting is known");
    lamps_choose(POINT, 1);
    check(ask(100, 200) && count == 4, "a body has every lamp that the game would choose from, not two");
    check(count == 4 && lamps[0].number == 0 && lamps[1].number == 1 && lamps[2].number == 5 && lamps[3].number == 6, "and no other");
    check(count == 4 && near(lamps[0].reach, 100) && near(lamps[0].colour[0], 0.5f) && near(lamps[0].ambient[2], 0.1f * 128), "as bright as the game has it");
    check(count == 4 && fabsf(lamps[3].colour[0] - 0.25f) < 1e-3f, "a lamp fades out before the distance at which the game drops it");
    check(ask(200, 300), "whichever two the game has chosen");
    check(!ask(100, 777), "a mesh with another light keeps its own");
    memset(game_pointer(ROOM_LAMPS), 0, 64 * SIZE);
    put_lamp(9, 0, OTHER_KIND, 500, 1000);
    const float more[3] = {0.1f, 0, 0};
    memcpy(game_pointer(BRIGHTER), more, sizeof more);
    lamps_choose(POINT, 0);
    check(ask(500, 500) && count == 1 && near(lamps[0].colour[0], cosf(1.5707964f / 2) * 0.5f + 0.1f), "the other kinds are as bright as they are strong at the body");
    test_flashes();
    picture_settings_original_mode(true);
    flashes_choose(0);
    check(flashes_on_room(NULL) == 0, "original mode has no flash of ours");
    lamps_choose(POINT, 0);
    check(!ask(500, 500), "original mode has none, whatever was chosen");
    printf("%d passed, %d failed\n", passed, failed);
    return failed != 0;
}
