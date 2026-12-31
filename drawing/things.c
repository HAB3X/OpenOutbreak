#include "things.h"

#include <string.h>

#include "../platform/port.h"
#include "lamps.h"
#include "renderer.h"

// What such a function is given: the thing's record; an entry of the game's list of what is drawn late, which points to the record; or such an
// entry for a part of a body, which points to a note of the part, which begins with the owner's record. Or a point that lamps are chosen for.
typedef enum { GIVEN_RECORD, GIVEN_ENTRY, GIVEN_ENTRY_OF_PART, GIVEN_LET_GO, GIVEN_ALL_LET_GO, GIVEN_ALL_DRAWN, GIVEN_POINT, GIVEN_POINT_OF_ROOM } Given;
enum { ENTRY_POINTS_TO = 0x18 };                    // DrawCb.arg of the game's drawcb.h

static const struct { const char *function; uint8_t given; bool effect; } functions[] = {
    {"Model_DrawParts", GIVEN_RECORD, false},
    {"draw_sorted_part", GIVEN_ENTRY_OF_PART, false},
    {"draw_sorted_skinned_part", GIVEN_ENTRY_OF_PART, false},
    {"draw_object_model", GIVEN_RECORD, false},
    {"RoomItem_Draw", GIVEN_RECORD, false},
    {"draw_room_parts", GIVEN_RECORD, false},
    {"CrowdProp_DrawSwayGroup", GIVEN_RECORD, false},
    {"LowZombie_DrawCrowd", GIVEN_RECORD, false},
    {"Character_DrawBlobShadow", GIVEN_ENTRY, false},
    {"Effect_DrawQueuedPart", GIVEN_ENTRY, true},
    {"Effect_Draw", GIVEN_RECORD, true},
    {"Effect_Free", GIVEN_LET_GO, false},
    {"Effect_FreePart", GIVEN_LET_GO, false},
    {"Effect_ResetPool", GIVEN_ALL_LET_GO, false},
    {"flmwFlip", GIVEN_ALL_DRAWN, false},
    {"select_top_two_eligible_lights", GIVEN_POINT, false},
    {"scan_sixty_four_auxiliary_lights", GIVEN_POINT_OF_ROOM, false},
};

// How often each record was let go of, found by its address. When the table is full it starts anew, and `all_lives` keeps the old ones apart.
enum { LIVES = 4096, MOST_LIVES = LIVES / 2 };
static struct { uint32_t record; uint16_t times; } lives[LIVES];
static uint32_t lives_used;
static uint16_t all_lives;
static Thing now;

static uint32_t place_of(uint32_t record) {
    uint32_t at = (record >> 4) * 0x9E3779B1u >> 20;
    while (lives[at].record && lives[at].record != record)
        at = (at + 1) % LIVES;
    return at;
}

static void let_go_of_all(void) {
    memset(lives, 0, sizeof lives);
    lives_used = 0;
    all_lives += 1 << 12;
}

static void let_go(uint32_t record) {
    if (!record)
        return;
    if (lives_used == MOST_LIVES)
        let_go_of_all();
    uint32_t at = place_of(record);
    lives_used += !lives[at].record;
    lives[at].record = record;
    lives[at].times++;
}

static uint32_t read_address(uint32_t at) {
    if (!game_memory_has(at, 4))
        stop_program("something is drawn from a note at %08X, outside the game's memory", at);
    uint32_t value;
    memcpy(&value, game_pointer(at), sizeof value);
    return value;
}

void game_function_given(const char *name, uint32_t first, uint32_t second) {
    unsigned i = 0;
    while (i < COUNT(functions) && strcmp(functions[i].function, name) != 0)
        i++;
    if (i == COUNT(functions))
        stop_program("port/things.txt names %s, which drawing/things.c does not know", name);
    Given given = (Given)functions[i].given;
    if (given == GIVEN_ALL_DRAWN) {
        renderer_step_drawn();
        now = (Thing){0};
        return;
    }
    if (given == GIVEN_POINT) {
        lamps_choose(first, second);
        return;
    }
    if (given == GIVEN_POINT_OF_ROOM) {
        flashes_choose(second);
        return;
    }
    if (given == GIVEN_LET_GO || given == GIVEN_ALL_LET_GO) {
        given == GIVEN_LET_GO ? let_go(first) : let_go_of_all();
        return;
    }
    uint32_t record = given == GIVEN_RECORD ? first : read_address(first + ENTRY_POINTS_TO);
    if (given == GIVEN_ENTRY_OF_PART)
        record = read_address(record);
    now = (Thing){record, (uint16_t)(i + 1), (uint16_t)(all_lives + lives[place_of(record)].times)};
}

Thing thing_now(void) { return now; }
bool thing_is_effect(Thing thing) { return thing.kind && functions[thing.kind - 1].effect; }
bool thing_is_room(Thing thing) { return thing.kind && strcmp(functions[thing.kind - 1].function, "draw_room_parts") == 0; }
bool things_are_same(Thing a, Thing b) { return a.record == b.record && a.kind == b.kind && a.life == b.life; }
